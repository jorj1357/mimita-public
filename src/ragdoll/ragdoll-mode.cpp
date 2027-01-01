#include "physics/collision-primitives.h"
#include "physics/physics-body-types.h"
#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "entities/actor-body.h"
#include "ragdoll/ragdoll-mode.h"
#include "ragdoll/ragdoll-mode-config.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>

#include "config.h"
#include "avatar/avatar.h"
#include "config/ragdoll-death-config.h"
#include "camera.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "entities/player.h"
#include "entities/aimbody-config.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-fire.h"
#include "npc/npc.h"
#include "render/render-player.h"
#include "input/input-state.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/ray-utils.h"
#include "renderer/renderer.h"
#include "world/texture-store.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "debug/debug-visuals.h"
#include "debug/debug-log.h"
#include "debug/gl-debug.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"

extern Renderer* gRenderer;
extern TextureStore gTextures;

static constexpr float GRAVITY = 9.81f;

static glm::vec3 quatToRotationVector(const glm::quat& q);

static int findPartByName(const std::vector<RagdollModePart>& parts, const std::string& name)
{
    for (int i = 0; i < (int)parts.size(); ++i)
        if (parts[i].name == name) return i;
    return -1;
}

static glm::mat4 rigidWorld(const RigidBody& body)
{
    return glm::translate(glm::mat4(1.0f), body.position)
         * glm::mat4_cast(body.orientation);
}

static bool sameArmRagdollConfig(const ArmRagdollConfig& a,
                                 const ArmRagdollConfig& b)
{
    return a.enabled == b.enabled &&
        a.actionScoped == b.actionScoped &&
        a.movementSteer == b.movementSteer &&
        a.downwardBias == b.downwardBias &&
        a.extendStrength == b.extendStrength &&
        a.extendMaxSpeed == b.extendMaxSpeed &&
        a.maxStretch == b.maxStretch &&
        a.stretchForce == b.stretchForce &&
        a.weakLookStrength == b.weakLookStrength &&
        a.angularDamping == b.angularDamping &&
        a.gravityScale == b.gravityScale &&
        a.worldCollision == b.worldCollision &&
        a.selfCollision == b.selfCollision &&
        a.capsuleRadius == b.capsuleRadius &&
        a.capsuleHalfHeight == b.capsuleHalfHeight &&
        a.capsuleOffset.x == b.capsuleOffset.x &&
        a.capsuleOffset.y == b.capsuleOffset.y &&
        a.capsuleOffset.z == b.capsuleOffset.z &&
        a.aimRotationDegrees.x == b.aimRotationDegrees.x &&
        a.aimRotationDegrees.y == b.aimRotationDegrees.y &&
        a.aimRotationDegrees.z == b.aimRotationDegrees.z;
}

// Build the visual skeleton-node frame from a physics body.  meshLocal carries
// the bind rotation/scale from the canonical body frame to the Blender node
// frame plus the COM-to-node bind translation, so
// position + orientation * meshLocal[3] reproduces the authored Blender node
// origin for every part, root and attached alike.  childLocalAnchor is the
// physics joint anchor and must not be used as the render origin; doing so
// shifted arms, legs, and the head away from their authored positions.
// Physics and collision continue to use body.position and childLocalAnchor.
static glm::vec3 visualPartOrigin(const RagdollModePart& part,
                                  const glm::vec3& position,
                                  const glm::quat& orientation)
{
    return position + orientation * glm::vec3(part.meshLocal[3]);
}

static glm::mat4 visualPartWorld(const RagdollModePart& part,
                                  const glm::vec3& position,
                                  const glm::quat& orientation)
{
    glm::mat4 visualLinear = part.meshLocal;
    visualLinear[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

    return glm::translate(glm::mat4(1.0f),
                          visualPartOrigin(part, position, orientation))
         * glm::mat4_cast(orientation)
         * visualLinear;
}

static nlohmann::json transformMatrixJson(const glm::mat4& m)
{
    nlohmann::json values = nlohmann::json::array();
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            values.push_back(m[c][r]);
    return values;
}

static nlohmann::json vec3Json(const glm::vec3& v)
{
    return {v.x, v.y, v.z};
}

static nlohmann::json quatJson(const glm::quat& q)
{
    return {q.w, q.x, q.y, q.z};
}

static std::string aimAvatarIdentity(const Player& player)
{
    if (!player.avatarName().empty())
        return player.avatarName();
    if (player.avatarInstance && !player.avatarInstance->name.empty())
        return player.avatarInstance->name;
    return "<avatar-name-unset>";
}

static float quatAngleDegrees(const glm::quat& q)
{
    const glm::quat n = glm::normalize(q);
    const float w = glm::clamp(std::fabs(n.w), 0.0f, 1.0f);
    return glm::degrees(2.0f * std::acos(w));
}

static void logAimTransformSnapshot(const Player& player,
                                    const RagdollBody& body,
                                    const char* stage)
{
    auto& logger = StructuredLogger::instance();
    if (!logger.shouldLog(StructuredCategory::Avatar, StructuredLevel::Important))
        return;

    const std::string avatarIdentity = aimAvatarIdentity(player);
    const auto& skeleton = player.geometry().perfectPoseSkeleton;
    int rootIndex = -1;
    for (int i = 0; i < (int)skeleton.nodes.size(); ++i) {
        const std::string& name = skeleton.nodes[i].name;
        const bool rootName = name == "plrOrigin" ||
            (name.rfind("plrOrigin.", 0) == 0 && name.size() > 10 &&
             name.find_first_not_of("0123456789", 10) == std::string::npos);
        if (rootName) {
            rootIndex = i;
            break;
        }
    }

    nlohmann::json rootFields = {
        {"stage", stage},
        {"avatar_name", avatarIdentity},
        {"root_node", rootIndex >= 0 ? skeleton.nodes[rootIndex].name : "<missing>"},
        {"root_node_index", rootIndex},
        {"root_world_matrix_column_major", rootIndex >= 0
            ? transformMatrixJson(skeleton.nodes[rootIndex].worldTransform)
            : nlohmann::json::array()},
        {"part_count", body.parts.size()}
    };
    logger.writeEvent(StructuredCategory::Avatar, StructuredLevel::Important,
        "AIMBODY_AVATAR_BIND_ROOT", "AIMBODY_" + avatarIdentity,
        "Inspecting girl/default model-frame composition in hybrid aimbody",
        (uint32_t)player.movementSimulationTick, rootFields,
        __FILE__, __LINE__, __FUNCTION__);

    for (const auto& part : body.parts) {
        if (part.nodeIndex < 0 || part.nodeIndex >= (int)skeleton.nodes.size())
            continue;
        const auto& node = skeleton.nodes[part.nodeIndex];
        const glm::mat4 bodyWorld = rigidWorld(part.body);
        const glm::quat nodeWorldRotation =
            glm::normalize(glm::quat_cast(glm::mat3(node.worldTransform)));
        const glm::quat meshLocalRotation =
            glm::normalize(glm::quat_cast(glm::mat3(part.meshLocal)));
        const glm::mat3 meshBasis(part.meshLocal);
        nlohmann::json fields = {
            {"stage", stage},
            {"avatar_name", avatarIdentity},
            {"part", part.name},
            {"node_index", part.nodeIndex},
            {"node_parent_index", node.parent},
            {"node_world_position", vec3Json(glm::vec3(node.worldTransform[3]))},
            {"node_world_quaternion_wxyz", quatJson(nodeWorldRotation)},
            {"node_world_matrix_column_major", transformMatrixJson(node.worldTransform)},
            {"physics_position", vec3Json(part.body.position)},
            {"physics_quaternion_wxyz", quatJson(part.body.orientation)},
            {"physics_world_matrix_column_major", transformMatrixJson(bodyWorld)},
            {"mesh_local_translation", vec3Json(glm::vec3(part.meshLocal[3]))},
            {"mesh_local_quaternion_wxyz", quatJson(meshLocalRotation)},
            {"mesh_local_matrix_column_major", transformMatrixJson(part.meshLocal)},
            {"mesh_local_basis_determinant", glm::determinant(meshBasis)},
            // At stage "bind" the skeleton is still at its authored rest pose,
            // so node.worldTransform[3] is the true node origin. Comparing it
            // against the visual rule is a non-circular check that the render
            // origin matches the imported bind position (arms/legs/head).
            {"expected_visual_pivot_world_position",
                vec3Json(visualPartOrigin(part, part.body.position,
                                          part.body.orientation))},
            {"bind_node_pivot_error",
                vec3Json(glm::vec3(node.worldTransform[3]) -
                         visualPartOrigin(part, part.body.position,
                                          part.body.orientation))},
            {"final_world_matrix_column_major", transformMatrixJson(node.worldTransform)}
        };
        logger.writeEvent(StructuredCategory::Avatar, StructuredLevel::Important,
            "AIMBODY_AVATAR_BIND_PART", "AIMBODY_" + avatarIdentity,
            "Comparing loaded skeleton, canonical physics body, meshLocal, and final pose",
            (uint32_t)player.movementSimulationTick, fields,
            __FILE__, __LINE__, __FUNCTION__);
    }
}

// Sample the complete live aim path after the physical body has been written
// back to the player skeleton. This is intentionally bounded: the bind trace
// explains setup, while this sample explains where a visible lean enters during
// normal hybrid simulation without flooding events.jsonl every render tick.
static void logAimLiveSnapshot(const Player& player, const RagdollBody& body,
                               const glm::vec3& camForward,
                               const glm::vec3& camPosition,
                               bool rightMouseHeld, bool hybrid)
{
    auto& logger = StructuredLogger::instance();
    if (!logger.shouldLog(StructuredCategory::Avatar, StructuredLevel::Important))
        return;

    const auto& aimConfig = AimBodyConfig::instance();
    const std::string avatarIdentity = aimAvatarIdentity(player);
    const float lookPitchDegrees = glm::degrees(glm::asin(glm::clamp(
        camForward.z, -1.0f, 1.0f)));
    const float lookYawDegrees = glm::degrees(glm::atan(camForward.y, camForward.x));
    const int torsoIndex = body.torsoIndex;
    const glm::quat rootYaw = glm::angleAxis(glm::radians(player.yaw),
                                             glm::vec3(0.0f, 0.0f, 1.0f));

    nlohmann::json parts = nlohmann::json::array();
    nlohmann::json presentationParts = nlohmann::json::array();
    for (const auto& part : body.parts) {
        if (part.nodeIndex < 0 ||
            part.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
            continue;

        const auto& node = player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex];
        const glm::mat4 finalBodyWorld = node.worldTransform *
                                          glm::inverse(part.meshLocal);
        const glm::quat finalBodyOrientation = glm::normalize(
            glm::quat_cast(glm::mat3(finalBodyWorld)));
        const glm::quat targetVsPhysics = glm::normalize(
            glm::inverse(part.body.orientation) * part.aimTargetOrientation);
        const glm::quat finalVsPhysics = glm::normalize(
            glm::inverse(part.body.orientation) * finalBodyOrientation);
        const glm::quat targetVsFinal = glm::normalize(
            glm::inverse(finalBodyOrientation) * part.aimTargetOrientation);
        const glm::quat physicsVsRoot = glm::normalize(
            glm::inverse(rootYaw) * part.body.orientation);
        const glm::quat targetVsRoot = glm::normalize(
            glm::inverse(rootYaw) * part.aimTargetOrientation);
        const glm::quat finalVsRoot = glm::normalize(
            glm::inverse(rootYaw) * finalBodyOrientation);
        const glm::vec3 physicsRootRotation =
            quatToRotationVector(physicsVsRoot);
        const glm::vec3 targetRootRotation =
            quatToRotationVector(targetVsRoot);
        const glm::vec3 finalRootRotation =
            quatToRotationVector(finalVsRoot);

        nlohmann::json limbConfig = nlohmann::json::object();
        if (const LimbAim* limb = aimConfig.limb(part.name)) {
            limbConfig = {
                {"pitch_gain", limb->pitch},
                {"yaw_gain", limb->yaw},
                {"roll_gain", limb->roll}
            };
        }

        nlohmann::json partFields = {
            {"part", part.name},
            {"node_index", part.nodeIndex},
            {"parent_part_index", part.parentIndex},
            {"parent_local_anchor", vec3Json(part.parentLocalAnchor)},
            {"child_local_anchor", vec3Json(part.childLocalAnchor)},
            {"physics_position", vec3Json(part.body.position)},
            {"expected_visual_pivot_world_position",
                vec3Json(visualPartOrigin(part, part.body.position,
                                           part.body.orientation))},
            {"final_node_world_position",
                vec3Json(glm::vec3(node.worldTransform[3]))},
            {"final_node_pivot_error",
                vec3Json(glm::vec3(node.worldTransform[3]) -
                         visualPartOrigin(part, part.body.position,
                                          part.body.orientation))},
            {"rest_length", part.restLength},
            {"physics_quaternion_wxyz", quatJson(part.body.orientation)},
            {"physics_angular_velocity", vec3Json(part.body.angularVelocity)},
            {"hybrid_target_position", vec3Json(part.aimTargetPosition)},
            {"hybrid_target_quaternion_wxyz", quatJson(part.aimTargetOrientation)},
            {"hybrid_target_vs_physics_rotation_vector_rad",
                vec3Json(quatToRotationVector(targetVsPhysics))},
            {"hybrid_target_vs_physics_angle_deg", quatAngleDegrees(targetVsPhysics)},
            {"final_body_quaternion_wxyz", quatJson(finalBodyOrientation)},
            {"final_vs_physics_rotation_vector_rad",
                vec3Json(quatToRotationVector(finalVsPhysics))},
            {"final_vs_physics_angle_deg", quatAngleDegrees(finalVsPhysics)},
            {"hybrid_target_vs_final_rotation_vector_rad",
                vec3Json(quatToRotationVector(targetVsFinal))},
            {"hybrid_target_vs_final_angle_deg", quatAngleDegrees(targetVsFinal)},
            {"physics_vs_player_yaw_rotation_vector_rad",
                vec3Json(physicsRootRotation)},
            {"physics_vs_player_yaw_rotation_deg", vec3Json(glm::degrees(physicsRootRotation))},
            {"physics_roll_vs_player_yaw_deg", glm::degrees(physicsRootRotation.z)},
            {"hybrid_target_vs_player_yaw_rotation_vector_rad",
                vec3Json(targetRootRotation)},
            {"hybrid_target_vs_player_yaw_rotation_deg", vec3Json(glm::degrees(targetRootRotation))},
            {"hybrid_target_roll_vs_player_yaw_deg", glm::degrees(targetRootRotation.z)},
            {"final_vs_player_yaw_rotation_vector_rad", vec3Json(finalRootRotation)},
            {"final_vs_player_yaw_rotation_deg", vec3Json(glm::degrees(finalRootRotation))},
            {"final_roll_vs_player_yaw_deg", glm::degrees(finalRootRotation.z)},
            {"final_mesh_node_quaternion_wxyz",
                quatJson(glm::normalize(glm::quat_cast(glm::mat3(node.worldTransform))))},
            {"mesh_local_quaternion_wxyz",
                quatJson(glm::normalize(glm::quat_cast(glm::mat3(part.meshLocal))))},
            {"mesh_local_basis_determinant", glm::determinant(glm::mat3(part.meshLocal))},
            {"limb_config", limbConfig},
            {"normal_arm_aim_target_wxyz", quatJson(part.normalArmAimTarget)},
            {"has_normal_arm_aim_target", part.hasNormalArmAimTarget},
            {"normal_arm_aim_error_deg", part.hasNormalArmAimTarget
                ? quatAngleDegrees(glm::normalize(
                    glm::inverse(part.body.orientation) * part.normalArmAimTarget))
                : 0.0f}
        };
        parts.push_back(std::move(partFields));
        if (part.name == "head" || part.name == "leftArm" ||
            part.name == "rightArm") {
            presentationParts.push_back({
                {"part", part.name},
                {"independent", part.presentationIndependent},
                {"weight", part.presentationWeight},
                {"requested_quaternion_wxyz",
                    quatJson(part.aimTargetOrientation)},
                {"applied_quaternion_wxyz", quatJson(finalBodyOrientation)},
                {"angular_error_deg", quatAngleDegrees(targetVsFinal)},
                {"node_pivot_error_m", glm::length(
                    glm::vec3(node.worldTransform[3]) -
                    visualPartOrigin(part, part.body.position,
                                     part.body.orientation))}});
        }
    }

    const glm::vec3 weaponBarrelVector = glm::vec3(
        player.weaponCollisionState().weaponModelTransform * glm::vec4(
            player.weaponCollisionState().weaponMuzzleLocal - player.weaponCollisionState().weaponGripLocal, 0.0f));
    const glm::vec3 weaponBarrelWorld = glm::length(weaponBarrelVector) > 1e-5f
        ? glm::normalize(weaponBarrelVector) : glm::vec3(0.0f);
    const glm::vec3 cameraForward = glm::length(camForward) > 1e-5f
        ? glm::normalize(camForward) : glm::vec3(0.0f);
    glm::mat4 rightArmMeshLocal(1.0f);
    if (body.rightArmIndex >= 0 && body.rightArmIndex < (int)body.parts.size())
        rightArmMeshLocal = body.parts[body.rightArmIndex].meshLocal;
    const glm::mat3 weaponLocalToPhysicsArm =
        glm::mat3(rightArmMeshLocal) * glm::mat3(player.weaponCollisionState().weaponLocalToArm);
    const glm::vec3 weaponBarrelLocalPhysicsArm =
        weaponLocalToPhysicsArm * (player.weaponCollisionState().weaponMuzzleLocal - player.weaponCollisionState().weaponGripLocal);
    nlohmann::json fields = {
        {"avatar_name", avatarIdentity},
        {"weapon", player.equippedWeaponId},
        {"mode", aimConfig.mode()},
        {"arms_mode", aimConfig.armsMode()},
        {"hybrid_enabled", hybrid},
        {"right_mouse_held", rightMouseHeld},
        {"normal_movement_arm_aim_active", rightMouseHeld &&
            aimConfig.rightArmPointingRmb()},
        {"normal_movement_arm_aim_response_multiplier",
            aimConfig.normalMovementArmAimResponseMultiplier()},
        {"camera_position", vec3Json(camPosition)},
        {"camera_forward", vec3Json(camForward)},
        {"weapon_grip_local", vec3Json(player.weaponCollisionState().weaponGripLocal)},
        {"weapon_muzzle_local", vec3Json(player.weaponCollisionState().weaponMuzzleLocal)},
        {"weapon_local_to_arm", transformMatrixJson(player.weaponCollisionState().weaponLocalToArm)},
        {"right_arm_mesh_local", transformMatrixJson(rightArmMeshLocal)},
        {"weapon_local_to_physics_arm",
            transformMatrixJson(rightArmMeshLocal * player.weaponCollisionState().weaponLocalToArm)},
        {"weapon_barrel_local_physics_arm", vec3Json(weaponBarrelLocalPhysicsArm)},
        {"weapon_model_transform", transformMatrixJson(player.weaponCollisionState().weaponModelTransform)},
        {"weapon_barrel_forward_world", vec3Json(weaponBarrelWorld)},
        {"weapon_camera_forward_dot", glm::dot(
            weaponBarrelWorld, cameraForward)},
        {"has_weapon_collision_capsule", player.collision.hasWeaponCollisionCapsule},
        {"weapon_collision_capsule_start", vec3Json(player.weaponCollisionState().weaponCollisionCapsule.a)},
        {"weapon_collision_capsule_end", vec3Json(player.weaponCollisionState().weaponCollisionCapsule.b)},
        {"camera_look_pitch_deg", lookPitchDegrees},
        {"camera_look_yaw_deg", lookYawDegrees},
        {"player_root_yaw_deg", player.yaw},
        {"camera_vs_player_yaw_deg", lookYawDegrees - player.yaw},
        {"procedural_aim_last_look_pitch_deg", aimConfig.lastLookPitch()},
        {"procedural_aim_applied_last_frame", aimConfig.appliedLastFrame()},
        {"root_yaw_quaternion_wxyz", quatJson(rootYaw)},
        {"torso_index", torsoIndex},
        {"parts", std::move(parts)}
    };
    logger.writeEvent(StructuredCategory::Avatar, StructuredLevel::Important,
        "AIMBODY_LIVE_SAMPLE", "AIMBODY_" + avatarIdentity,
        "Sampling camera, procedural target, physics, and final hybrid pose",
        (uint32_t)player.movementSimulationTick, fields,
        __FILE__, __LINE__, __FUNCTION__);

    // R-ARM-AIM-02: compact bounded evidence for the physical/hybrid applied
    // presentation pose. Kept separate so AIMBODY_LIVE_SAMPLE stays within the
    // journal record limit.
    logger.writeEvent(StructuredCategory::Avatar, StructuredLevel::Important,
        "anim.presentation.physical", player.username,
        "physical/hybrid camera-follow presentation sample",
        (uint32_t)player.movementSimulationTick,
        {{"actor", player.username}, {"avatar", avatarIdentity},
         {"mode", aimConfig.mode()}, {"arms_mode", aimConfig.armsMode()},
         {"active_animation_state", player.currentAnimName},
         {"presentation_enabled", aimConfig.presentationEnabled()},
         {"camera_forward", vec3Json(cameraForward)},
         {"camera_look_pitch_deg", lookPitchDegrees},
         {"camera_look_yaw_deg", lookYawDegrees},
         {"root_yaw_deg", player.yaw},
         {"parts", std::move(presentationParts)}},
        __FILE__, __LINE__, __FUNCTION__);
}

// The hand is the capsule endpoint farther from the shoulder joint anchor.
static glm::vec3 partHandWorld(const RagdollModePart& part)
{
    Capsule cap = capsuleOf(part.body);
    glm::vec3 shoulder = part.body.position;
    if (part.parentIndex >= 0)
        shoulder = part.body.position + part.body.orientation * part.childLocalAnchor;
    return (glm::length(cap.a - shoulder) > glm::length(cap.b - shoulder)) ? cap.a : cap.b;
}

static bool raycastWorld(const World& world, const glm::vec3& origin,
                          const glm::vec3& dir, float maxDist, float radius,
                          glm::vec3& hitPoint, glm::vec3& hitNormal)
{
    float closestDist = maxDist;
    bool hit = false;

    AABB queryBounds;
    queryBounds.min = glm::min(origin, origin + dir * maxDist) - glm::vec3(1.0f);
    queryBounds.max = glm::max(origin, origin + dir * maxDist) + glm::vec3(1.0f);
    std::vector<int> candidates;
    appendChunkTrianglesForAABB(const_cast<World&>(world), queryBounds, 0.1f, candidates, "ragdollModeGrab");

    for (int ti : candidates) {
        if (ti < 0 || ti >= (int)world.collision().collisionMesh.triangles.size())
            continue;
        const CollisionTriangle& tri = world.collision().collisionMesh.triangles[ti];
        float dist = 0.0f;
        glm::vec3 normal, point;
        if (sweptSphereTriangle(origin, dir, radius, tri, maxDist, dist, normal, point)) {
            if (dist < closestDist) {
                closestDist = dist;
                hitPoint = point;
                hitNormal = normal;
                hit = true;
            }
        }
    }
    return hit;
}

// glm::quat_cast can return q or -q for the same rotation. Near the 90-degree
// X rest pose this alternates hemispheres and flips a part (historically the
// left leg). Canonicalize the sign so every part is consistently oriented.
static glm::quat quatFromMatrixCanonical(const glm::mat4& m)
{
    glm::quat q = glm::normalize(glm::quat_cast(glm::mat3(m)));
    if (q.w < 0.0f) q = -q;
    return q;
}

// Keep the head's relative linear motion physical while reducing how much the
// actor's movement acceleration pulls it away from the camera aim.
static void dampHeadMovementInfluence(RigidBody& head,
                                      const glm::vec3& movementVelocity,
                                      float influence, float dt)
{
    const float response = 12.0f *
        (1.0f - glm::clamp(influence, 0.0f, 1.0f));
    const float retained = std::exp(-response * std::max(0.0f, dt));
    head.linearVelocity = movementVelocity +
        (head.linearVelocity - movementVelocity) * retained;
}

RagdollModeSystem& RagdollModeSystem::instance()
{
    static RagdollModeSystem sys;
    return sys;
}

void RagdollModeSystem::activate(Player& player)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    if (!cfg.enabled) return;

    mActive = true;
    mAlive = RagdollBody{};
    mCameraSmoothInit = false;

    // Bind from the model's rest pose, not the currently animated pose.
    // Otherwise a limb's current animation rotation (for example an arm swung
    // about the shoulder mid-walk) is baked into meshLocal, and the visible
    // limb stays stuck at that angle relative to its ragdoll capsule. Resetting
    // the skeleton first snaps every limb to the capsule's canonical bind
    // frame; physics then owns it.
    {
        const size_t n = std::min(player.geometry().perfectPoseSkeleton.nodes.size(),
                                  player.geometry().perfectPoseSkeleton.restLocalTransforms.size());
        for (size_t i = 0; i < n; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[i];
    }
    player.updateModelWorldTransforms();
    mAlive.torsoPosition = player.pos;
    mAlive.rootWorldPosition = player.pos;
    initParts(player, mAlive, true);
    mAppliedConfigGeneration = cfg.generation;

    Debug::warn(Debug::Category::Ragdoll,
        "[RAGDOLL MODE] Activated — %zu parts\n", mAlive.parts.size());

    if (StructuredLogger::instance().shouldLog(StructuredCategory::Ragdoll, StructuredLevel::Trace)) {
        char msg[1024];
        snprintf(msg, sizeof(msg),
            "[RAGDOLLDEBUG] RAGDOLL_ENTER player=%s pos=(%.3f,%.3f,%.3f) "
            "config=config/ragdoll.json grounded=%d yaw=%.3f tick=%u parts=%zu",
            player.username.c_str(),
            player.pos.x, player.pos.y, player.pos.z,
            (int)player.ground.onGround,
            player.yaw,
            (uint32_t)player.movementSimulationTick,
            mAlive.parts.size());
        StructuredLogger::Entry e;
        e.category = StructuredCategory::Ragdoll;
        e.level = StructuredLevel::Trace;
        e.eventId = "RAGDOLL_ENTER";
        e.correlationId = player.username;
        e.reason = "Player entered ragdoll mode";
        e.sourceFile = __FILE__;
        e.sourceLine = __LINE__;
        e.functionName = __FUNCTION__;
        e.tick = (uint32_t)player.movementSimulationTick;
        e.message = msg;
        StructuredLogger::instance().write(e);
    }
}

void RagdollModeSystem::deactivate(Player& player, bool movePlayerToBody)
{
    RagdollBody& b = mAlive;
    if (movePlayerToBody && b.torsoIndex >= 0 && b.torsoIndex < (int)b.parts.size()) {
        const RigidBody& torso = mAlive.parts[mAlive.torsoIndex].body;
        glm::mat4 torsoWorld = rigidWorld(torso);
        // Return the authoritative root to the same body-relative point it was
        // anchored at, so repeated toggles do not drift.
        player.pos = glm::vec3(torsoWorld * glm::vec4(mAlive.rootOffsetLocal, 1.0f));
        const auto& cfg = RagdollModeConfig::instance().data();
        player.vel = cfg.exitPreserveVelocity ? torso.linearVelocity : glm::vec3(0.0f);
        player.vel.z += cfg.exitHopVelocity;
    }

    // Restore any skeleton nodes the ragdoll neutralized, so the normal
    // animation root is valid again on the next frame.
    for (int anc : mAlive.rootAncestorNodes) {
        if (anc >= 0 && anc < (int)player.geometry().perfectPoseSkeleton.nodes.size())
            player.geometry().perfectPoseSkeleton.nodes[anc].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[anc];
    }

    player.modelRootRotationActive = false;
    player.modelRootRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    mActive = false;
    mAlive = RagdollBody{};
    mCameraSmoothInit = false;

    Debug::warn(Debug::Category::Ragdoll,
        "[RAGDOLL MODE] Deactivated\n");
}

// ── Normal-play physical aim body ───────────────────────────────────

void RagdollModeSystem::buildAimBody(Player& player)
{
    buildAimBody(player, mAim);
    mAimActive = !mAim.parts.empty();
    mAimAvatarName = player.avatarName();
    mAimTransformTracePending = mAimActive;
    mAimLiveTraceHasSample = false;
    mAimLiveTraceLastTick = 0;
    logAimTransformSnapshot(player, mAim, "bind");
}

void RagdollModeSystem::buildAimBody(Player& player, RagdollBody& body)
{
    // Bind from the model's rest pose so meshLocal captures the true body-to-
    // mesh offset, exactly like ragdoll activation.
    {
        const size_t n = std::min(player.geometry().perfectPoseSkeleton.nodes.size(),
                                  player.geometry().perfectPoseSkeleton.restLocalTransforms.size());
        for (size_t i = 0; i < n; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[i];
    }
    player.updateModelWorldTransforms();

    body = RagdollBody{};
    body.torsoPosition = player.pos;
    body.rootWorldPosition = player.pos;
    initParts(player, body, true);

    // Seed limb momentum from the current movement velocity so physical mode
    // does not appear to freeze on entry (RAG-003 analog). On a lifecycle
    // rebind this plants the rebuilt body at the authoritative position with
    // the authoritative velocity instead of the stale pre-teleport state.
    const float inherit =
        glm::clamp(RagdollModeConfig::instance().data().physicalAim.limbInheritance,
                   0.0f, 1.0f);
    const auto& ragdollCfg = RagdollModeConfig::instance().data();
    for (auto& part : body.parts) {
        const float partInherit = part.name == "head"
            ? inherit * ragdollCfg.headMovementInfluence : inherit;
        part.body.linearVelocity = glm::mix(
            part.body.linearVelocity, player.vel, partInherit);
    }
}

void RagdollModeSystem::activateAim(Player& player)
{
    buildAimBody(player);
    Debug::log(Debug::Category::Ragdoll,
        "[AIMBODY] activated parts=%zu stiffness=%.1f\n",
        mAim.parts.size(),
        RagdollModeConfig::instance().data().physicalAim.torsoTetherStiffness);
}

void RagdollModeSystem::rebindAimToAuthoritativePlayer(Player& player)
{
    if (!mAimActive && mAim.parts.empty())
        return;
    buildAimBody(player);
    Debug::log(Debug::Category::Ragdoll,
        "[AIMBODY] rebound to authoritative lifecycle parts=%zu pos=(%.2f,%.2f,%.2f)\n",
        mAim.parts.size(), player.pos.x, player.pos.y, player.pos.z);
}

void RagdollModeSystem::deactivateAim(Player& player)
{
    for (int anc : mAim.rootAncestorNodes) {
        if (anc >= 0 && anc < (int)player.geometry().perfectPoseSkeleton.nodes.size())
            player.geometry().perfectPoseSkeleton.nodes[anc].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[anc];
    }
    mAimActive = false;
    mAim = RagdollBody{};
    mAimAvatarName.clear();
    mAimTransformTracePending = false;
    mAimLiveTraceHasSample = false;
    mAimLiveTraceLastTick = 0;
    Debug::log(Debug::Category::Ragdoll, "[AIMBODY] deactivated\n");
}

void RagdollModeSystem::activateArmRagdollBody(Player& player,
                                               RagdollBody& body,
                                               const std::string& weaponId,
                                               const ArmRagdollConfig& config)
{
    // buildAimBody resets the skeleton to rest to derive meshLocal. Preserve
    // the current animated pose so only the right arm changes.
    std::vector<glm::mat4> saved;
    saved.reserve(player.geometry().perfectPoseSkeleton.nodes.size());
    for (const auto& node : player.geometry().perfectPoseSkeleton.nodes)
        saved.push_back(node.localTransform);

    buildAimBody(player, body);

    const size_t n = std::min(saved.size(),
                              player.geometry().perfectPoseSkeleton.nodes.size());
    for (size_t i = 0; i < n; ++i)
        player.geometry().perfectPoseSkeleton.nodes[i].localTransform = saved[i];
    player.updateModelWorldTransforms();

    body.armRagdollActive = true;
    body.armRagdollWeaponId = weaponId;
    body.armRagdollConfig = config;
    body.armRagdollConfigGeneration =
        RagdollModeConfig::instance().data().generation;
    body.armRagdollInitialized = false;

    if (body.rightArmIndex >= 0 &&
        body.rightArmIndex < (int)body.parts.size()) {
        RagdollModePart& arm = body.parts[body.rightArmIndex];
        arm.maxStretch = std::max(0.0f, config.maxStretch);
        arm.body.staticBody = false;
        arm.body.angularDamping = std::max(0.0f, config.angularDamping);
        arm.body.maxAngularSpeed = std::max(0.01f, config.extendMaxSpeed);
        if (config.capsuleRadius > 0.0f)
            arm.body.capsuleRadius = config.capsuleRadius;
        if (config.capsuleHalfHeight >= 0.0f)
            arm.body.capsuleHalfHeight = config.capsuleHalfHeight;
        arm.body.capsuleCenter += config.capsuleOffset;
        setBodyMass(arm.body, arm.body.mass);
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "armragdoll.activate", weaponId, "right-arm ragdoll activated",
        (uint32_t)player.movementSimulationTick,
        {{"weapon", weaponId}, {"parts", body.parts.size()},
         {"right_arm_index", body.rightArmIndex},
         {"extend_strength", config.extendStrength},
         {"extend_max_speed", config.extendMaxSpeed},
         {"max_stretch", config.maxStretch},
         {"stretch_force", config.stretchForce},
         {"weak_look_strength", config.weakLookStrength},
         {"angular_damping", config.angularDamping},
         {"gravity_scale", config.gravityScale},
         {"world_collision", config.worldCollision},
         {"self_collision", config.selfCollision},
         {"capsule_radius", config.capsuleRadius},
         {"capsule_half_height", config.capsuleHalfHeight},
         {"capsule_offset", vec3Json(config.capsuleOffset)},
         {"aim_rotation_degrees", vec3Json(config.aimRotationDegrees)}},
        __FILE__, __LINE__, __FUNCTION__);
}

void RagdollModeSystem::activateArmRagdoll(Player& player,
                                           const std::string& weaponId,
                                           const ArmRagdollConfig& config)
{
    activateArmRagdollBody(player, mAim, weaponId, config);
    mAimActive = !mAim.parts.empty();
    mAimAvatarName = player.avatarName();
    mAimTransformTracePending = mAimActive;
    mAimLiveTraceHasSample = false;
    mAimLiveTraceLastTick = 0;
}

void RagdollModeSystem::deactivateArmRagdoll(Player& player)
{
    (void)player;
    if (!mAim.armRagdollActive)
        return;
    mAimActive = false;
    mAim = RagdollBody{};
    mAimAvatarName.clear();
    mAimTransformTracePending = false;
    mAimLiveTraceHasSample = false;
    mAimLiveTraceLastTick = 0;
    Debug::log(Debug::Category::Ragdoll, "[AIMBODY] arm ragdoll deactivated\n");
}

void RagdollModeSystem::updateArmRagdoll(float dt, const World& world,
                                         Player& player,
                                         const glm::vec3& camForward,
                                         bool primaryHeld,
                                         const std::string& weaponId,
                                         const ArmRagdollConfig& config)
{
    if (!config.enabled)
        return;
    if (player.geometry().perfectPoseSkeleton.nodes.empty() ||
        player.geometry().physicalBody.parts.empty())
        return;
    const uint64_t generation =
        RagdollModeConfig::instance().data().generation;
    if (!mAimActive || !mAim.armRagdollActive ||
        mAim.armRagdollWeaponId != weaponId ||
        mAimAvatarName != player.avatarName() ||
        mAim.parts.empty() ||
        !sameArmRagdollConfig(mAim.armRagdollConfig, config) ||
        mAim.armRagdollConfigGeneration != generation) {
        activateArmRagdoll(player, weaponId, config);
    }
    if (!mAimActive)
        return;
    stepArmRagdoll(dt, world, player, mAim, camForward, primaryHeld);
    cacheReplicatedPose(player, mAim, RAGDOLL_NET_ARM_RAGDOLL,
                        (uint32_t)player.movementSimulationTick);
}

void RagdollModeSystem::syncArmToPlayer(Player& player, RagdollBody& b)
{
    if (b.rightArmIndex < 0 || b.rightArmIndex >= (int)b.parts.size())
        return;
    RagdollModePart& arm = b.parts[b.rightArmIndex];
    if (arm.nodeIndex < 0 ||
        arm.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
        return;

    // The parent skeleton node is owned by animation in this mode, including on
    // remote replicas. Using it keeps the shoulder attached to the visible torso
    // instead of the rest-pose bind body.
    glm::mat4 parentWorld = glm::translate(glm::mat4(1.0f), player.pos) *
        glm::mat4_cast(glm::angleAxis(glm::radians(player.yaw),
                                      glm::vec3(0.0f, 0.0f, 1.0f)));
    const int parentNode = player.geometry().perfectPoseSkeleton.nodes[arm.nodeIndex].parent;
    if (parentNode >= 0 &&
        parentNode < (int)player.geometry().perfectPoseSkeleton.nodes.size()) {
        parentWorld = player.geometry().perfectPoseSkeleton.nodes[parentNode].worldTransform;
    }
    const glm::mat4 childWorld = visualPartWorld(
        arm, arm.body.position, arm.body.orientation);
    player.geometry().perfectPoseSkeleton.nodes[arm.nodeIndex].localTransform =
        glm::inverse(parentWorld) * childWorld;
}

void RagdollModeSystem::stepArmRagdoll(float dt, const World& world,
                                       Player& player, RagdollBody& b,
                                       const glm::vec3& camForward,
                                       bool primaryHeld)
{
    if (b.rightArmIndex < 0 || b.rightArmIndex >= (int)b.parts.size())
        return;
    RagdollModePart& arm = b.parts[b.rightArmIndex];
    const ArmRagdollConfig& cfg = b.armRagdollConfig;
    b.activationTime += dt;

    // Capture the current procedural/authored pose after movement and animation.
    player.updateModelWorldTransforms();
    captureAimTargets(player, b);

    for (int i = 0; i < (int)b.parts.size(); ++i) {
        RagdollModePart& part = b.parts[i];
        if (i == b.rightArmIndex) {
            part.body.staticBody = false;
            continue;
        }
        part.body.staticBody = true;
        part.body.position = part.aimTargetPosition;
        part.body.orientation = part.aimTargetOrientation;
        part.body.linearVelocity = glm::vec3(0.0f);
        part.body.angularVelocity = glm::vec3(0.0f);
    }

    arm.maxStretch = std::max(0.0f, cfg.maxStretch);
    arm.body.angularDamping = std::max(0.0f, cfg.angularDamping);
    arm.body.maxAngularSpeed = std::max(0.01f, cfg.extendMaxSpeed);

    if (!b.armRagdollInitialized) {
        arm.body.position = arm.aimTargetPosition;
        arm.body.orientation = arm.aimTargetOrientation;
        arm.body.linearVelocity = player.vel;
        arm.body.angularVelocity = glm::vec3(0.0f);
        b.armRagdollInitialized = true;
    }

    b.armRagdollPrimaryHeld = primaryHeld;
    b.rightArmExtending = primaryHeld;

    const float baseStrength = std::max(0.0f, cfg.extendStrength);
    const float weakStrength = baseStrength * std::max(0.0f, cfg.weakLookStrength);
    const float motorStrength = primaryHeld ? baseStrength : weakStrength;
    if (motorStrength > 0.0f && cfg.extendMaxSpeed > 0.0f) {
        glm::vec3 targetDir = glm::length(camForward) > 1e-5f
            ? glm::normalize(camForward) : glm::vec3(0.0f, 1.0f, 0.0f);
        if (glm::length(cfg.aimRotationDegrees) > 1e-5f)
            targetDir = glm::normalize(glm::quat(glm::radians(
                cfg.aimRotationDegrees)) * targetDir);
        if (cfg.downwardBias > 0.0f)
            targetDir = glm::normalize(targetDir +
                glm::vec3(0.0f, 0.0f, -cfg.downwardBias));
        if (cfg.movementSteer > 0.0f &&
            glm::dot(player.inputWishMove, player.inputWishMove) > 1e-4f) {
            const glm::vec2 wish = glm::normalize(player.inputWishMove);
            const glm::vec3 steered = targetDir +
                cfg.movementSteer * glm::vec3(wish.x, wish.y, 0.0f);
            if (glm::length(steered) > 1e-5f)
                targetDir = glm::normalize(steered);
        }

        ArmExtendTuning tuning;
        tuning.strength = motorStrength;
        tuning.maxSpeed = cfg.extendMaxSpeed;
        tuning.allowStretch = primaryHeld;
        if (primaryHeld) {
            tuning.stretchForce = cfg.stretchForce;
        } else {
            tuning.speedFalloffRef = std::max(1.0f, cfg.extendMaxSpeed * 0.1f);
        }
        extendArm(b, b.rightArmIndex, targetDir, tuning, dt);
    }

    const auto& ragdollCfg = RagdollModeConfig::instance().data();
    const glm::vec3 gravity(0.0f, 0.0f,
                            -GRAVITY * std::max(0.0f, cfg.gravityScale));
    integrate(arm.body, gravity, dt);

    solveJoints(ragdollCfg.solverIterations, true, b);
    if (cfg.worldCollision)
        collideWithWorld(arm.body, world, dt);
    if (cfg.selfCollision)
        selfCollision(b);
    solveJoints(ragdollCfg.solverIterations / 2, true, b);
    if (cfg.worldCollision)
        depenetrateWorld(arm.body, world, 2);

    if (arm.body.stopLinearSpeed > 0.0f &&
        glm::length(arm.body.linearVelocity) < arm.body.stopLinearSpeed)
        arm.body.linearVelocity = glm::vec3(0.0f);
    if (arm.body.stopAngularSpeed > 0.0f &&
        glm::length(arm.body.angularVelocity) < arm.body.stopAngularSpeed)
        arm.body.angularVelocity = glm::vec3(0.0f);

    solveRotationLimits(1.0f, b);
    syncArmToPlayer(player, b);
    player.updateModelWorldTransforms();

    const uint64_t tick = player.movementSimulationTick;
    if (b.armRagdollLastLogTick == 0 ||
        tick - b.armRagdollLastLogTick >= 30) {
        b.armRagdollLastLogTick = tick;
        glm::vec3 handAxisWorld(0.0f, 1.0f, 0.0f);
        const glm::vec3 shoulder = arm.body.position +
            arm.body.orientation * arm.childLocalAnchor;
        const glm::vec3 handVector = partHandWorld(arm) - shoulder;
        if (glm::length(handVector) > 1e-5f)
            handAxisWorld = glm::normalize(handVector);
        const glm::vec3 camDir = glm::length(camForward) > 1e-5f
            ? glm::normalize(camForward) : glm::vec3(0.0f, 1.0f, 0.0f);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "armragdoll.motor", b.armRagdollWeaponId,
            "right-arm ragdoll motor sample", (uint32_t)tick,
            {{"weapon", b.armRagdollWeaponId},
             {"primary_held", primaryHeld},
             {"arm_position", vec3Json(arm.body.position)},
             {"arm_angular_velocity", vec3Json(arm.body.angularVelocity)},
             {"arm_speed", glm::length(arm.body.angularVelocity)},
             {"arm_linear_velocity", vec3Json(arm.body.linearVelocity)},
             {"arm_linear_speed", glm::length(arm.body.linearVelocity)},
             {"actor_velocity", vec3Json(player.vel)},
             {"hand_axis_world", vec3Json(handAxisWorld)},
             {"hand_axis_camera_dot", glm::dot(handAxisWorld, camDir)},
             {"extend_strength", cfg.extendStrength},
             {"movement_steer", cfg.movementSteer},
             {"downward_bias", cfg.downwardBias},
             {"movement_wish", {player.inputWishMove.x, player.inputWishMove.y}},
             {"extend_max_speed", cfg.extendMaxSpeed},
             {"weak_look_strength", cfg.weakLookStrength},
             {"angular_damping", cfg.angularDamping},
             {"max_stretch", cfg.maxStretch},
             {"world_collision", cfg.worldCollision},
             {"self_collision", cfg.selfCollision}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

bool RagdollModeSystem::aimBindingNeedsRebind(const Player& player) const
{
    return mAimActive && mAimAvatarName != player.avatarName();
}

// Pull the dynamic torso toward the authoritative movement root. The player
// root is never moved by the body; this is a one-way kinematic tether whose
// stiffness is editable in ragdoll.json (physical.torso_tether_stiffness).
void RagdollModeSystem::tetherAimRoot(const Player& player, RagdollBody& b, float dt)
{
    if (b.torsoIndex < 0 || b.torsoIndex >= (int)b.parts.size()) return;
    const auto& cfg = RagdollModeConfig::instance().data();
    RigidBody& torso = b.parts[b.torsoIndex].body;

    const glm::quat rootRot =
        glm::angleAxis(glm::radians(player.yaw), glm::vec3(0.0f, 0.0f, 1.0f));
    // rootOffsetLocal stores the authoritative root in the torso bind frame, so
    // the bind torso position is player.pos - rootRot * rootOffsetLocal.
    const glm::vec3 target = player.pos - rootRot * b.rootOffsetLocal;

    const float k = glm::clamp(cfg.physicalAim.torsoTetherStiffness * dt, 0.0f, 1.0f);
    torso.position += (target - torso.position) * k;
    // Feed the movement velocity so the joint solver sees consistent relative
    // motion instead of reacting to an artificial teleport each tick.
    torso.linearVelocity = player.vel;
}

void RagdollModeSystem::applyAimMotor(RagdollBody& b, const glm::vec3& camForward,
                                      const glm::vec3& camUp, float dt)
{
    (void)camForward;
    (void)camUp;
    const auto& cfg = RagdollModeConfig::instance().data();
    const AimBodyConfig::ModeResponseOverride* response =
        AimBodyConfig::instance().bodycamResponseOverride();
    const float settleRadians = response
        ? glm::radians(response->settleDeadbandDegrees) : 0.0f;

    auto motor = [&](int idx, float weight) {
        if (idx < 0 || idx >= (int)b.parts.size()) return;
        RagdollModePart& part = b.parts[idx];
        RigidBody& body = part.body;

        const bool head = idx == b.headIndex;
        glm::vec3 fwd = head ? b.presentation.headForward
                             : b.presentation.torsoForward;
        if (glm::length(fwd) < 1e-5f) return;
        const glm::vec3 up = head ? b.presentation.headUp
                                  : glm::vec3(0.0f, 0.0f, 1.0f);
        glm::quat target = aimLookRotation(fwd, up)
                         * part.aimOffset;

        const float orientationDot = std::fabs(glm::dot(
            glm::normalize(body.orientation), glm::normalize(target)));
        const float orientationAngle =
            2.0f * std::acos(glm::clamp(orientationDot, 0.0f, 1.0f));
        if (settleRadians > 0.0f && orientationAngle < settleRadians) {
            body.angularVelocity *= std::exp(-dt * 14.0f);
            if (glm::length(body.angularVelocity) < 0.01f)
                body.angularVelocity = glm::vec3(0.0f);
            return;
        }

        if (cfg.physicalAim.damping == PhysicalAimDamping::Physical) {
            const glm::vec3 torque = computeAimTorque(
                body.orientation, target, body.angularVelocity, cfg.physicalAim, weight);
            body.angularVelocity += torque * dt;
        } else {
            const glm::vec3 desiredVel = aimDesiredAngularVelocity(
                body.orientation, target, cfg.physicalAim, weight);
            const float blend = glm::clamp(dt * cfg.physicalAim.lookDamping, 0.0f, 1.0f);
            body.angularVelocity += (desiredVel - body.angularVelocity) * blend;
        }

        const float cap = std::min(body.maxAngularSpeed, cfg.physicalAim.maxAngularSpeed);
        const float spd = glm::length(body.angularVelocity);
        if (cap > 0.0f && spd > cap)
            body.angularVelocity *= cap / spd;
    };

    if (cfg.headMode == "mouse_aim")
        motor(b.headIndex, cfg.physicalAim.headWeight);
    motor(b.torsoIndex, cfg.physicalAim.torsoWeight);
}

void RagdollModeSystem::applyRightArmPointMotor(RagdollBody& b,
                                                const Player& player,
                                                const glm::vec3& camForward,
                                                const glm::vec3& camPosition,
                                                float dt)
{
    if (b.rightArmIndex >= 0 && b.rightArmIndex < (int)b.parts.size())
        b.parts[b.rightArmIndex].hasNormalArmAimTarget = false;
    if (b.rightArmPointingBlend <= 1e-4f || b.rightArmIndex < 0 ||
        b.rightArmIndex >= (int)b.parts.size())
        return;

    const auto& cfg = RagdollModeConfig::instance().data();
    const auto& aimConfig = AimBodyConfig::instance();
    const float pointingBlend = glm::clamp(b.rightArmPointingBlend, 0.0f, 1.0f);
    const float aimStrength = aimConfig.rightArmPointingAimStrength();
    const float followDamping = std::max(
        0.05f, aimConfig.rightArmPointingFollowDamping());
    RagdollModePart& part = b.parts[b.rightArmIndex];
    RigidBody& body = part.body;
    if (glm::length(camForward) < 1e-5f) return;

    // Move the arm's physical center toward the configured player-local
    // centerline. This is a spring/force response, not a position assignment,
    // so movement momentum and collisions remain part of the result.
    const glm::quat rootRotation = glm::angleAxis(
        glm::radians(player.yaw), glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 targetArmPosition = player.pos + rootRotation *
        aimConfig.rightArmPointingCenterOffset();
    const glm::vec3 positionError = targetArmPosition - body.position;
    const glm::vec3 relativeVelocity = body.linearVelocity - player.vel;
    const glm::vec3 acceleration =
        positionError * cfg.physicalAim.rightArmPointingPositionForce *
            pointingBlend -
        relativeVelocity * cfg.physicalAim.rightArmPointingPositionDamping *
            1.0f;
    body.linearVelocity += acceleration * dt;

    const glm::vec3 weaponForward = glm::length(b.presentation.weaponForward) > 1e-5f
        ? glm::normalize(b.presentation.weaponForward) : glm::normalize(camForward);
    glm::vec3 targetForward = weaponForward;
    glm::vec3 targetUp(0.0f, 0.0f, 1.0f);

    // The weapon's actual barrel is the authoritative aim axis. Convert its
    // grip-to-muzzle direction into the arm frame, then aim the muzzle at a
    // distant point on the camera ray. This makes a right-offset hand/gun
    // converge on the camera center instead of merely running parallel to it.
    const glm::vec3 weaponBarrelLocal =
        player.weaponCollisionState().weaponMuzzleLocal - player.weaponCollisionState().weaponGripLocal;
    // weaponLocalToArm is relative to the rendered arm node, but the motor
    // rotates the canonical physics body. Include the bind frame that maps the
    // physics body to that rendered node before solving the body target.
    const glm::mat3 weaponToArm =
        glm::mat3(part.meshLocal) * glm::mat3(player.weaponCollisionState().weaponLocalToArm);
    glm::vec3 armBarrelLocal = weaponToArm * weaponBarrelLocal;
    glm::vec3 armUpLocal = weaponToArm * glm::vec3(0.0f, 0.0f, 1.0f);
    bool hasWeaponAimAxis = glm::length(weaponBarrelLocal) > 1e-4f &&
                            glm::length(armBarrelLocal) > 1e-4f &&
                            glm::length(armUpLocal) > 1e-4f;
    if (hasWeaponAimAxis) {
        armBarrelLocal = glm::normalize(armBarrelLocal);
        armUpLocal = glm::normalize(armUpLocal);
        if (std::fabs(glm::dot(armBarrelLocal, armUpLocal)) > 0.98f)
            hasWeaponAimAxis = false;
    }

    if (hasWeaponAimAxis) {
        glm::vec3 muzzleWorld = player.weaponCollisionState().weaponModelTransform[3];
        const glm::vec3 localMuzzle = player.weaponCollisionState().weaponMuzzleLocal;
        if (glm::length(localMuzzle) > 1e-4f)
            muzzleWorld = glm::vec3(player.weaponCollisionState().weaponModelTransform *
                                    glm::vec4(localMuzzle, 1.0f));
        const float convergence = glm::clamp(
            WeaponFire::aimConvergenceDistance(), 5.0f, 100.0f);
        const glm::vec3 cameraRayPoint = camPosition + targetForward * convergence;
        const glm::vec3 toTarget = cameraRayPoint - muzzleWorld;
        if (glm::length(toTarget) > 1e-4f)
            targetForward = glm::normalize(toTarget);
    }

    if (glm::length(glm::cross(targetForward, targetUp)) < 0.05f)
        targetUp = glm::vec3(0.0f, 1.0f, 0.0f);

    glm::quat target;
    if (hasWeaponAimAxis) {
        const glm::quat desiredWorld = aimLookRotation(targetForward, targetUp);
        const glm::quat localWeaponInArm =
            aimLookRotation(armBarrelLocal, armUpLocal);
        target = glm::normalize(desiredWorld * glm::inverse(localWeaponInArm));
    } else {
        target = aimLookRotation(targetForward, targetUp) * part.aimOffset;
    }
    // This is an arm-local goal rotation, intentionally separate from the
    // weapon attachment transform. It is the hot tuning hook for correcting
    // pitch/roll/yaw if an avatar's bind orientation makes the arm point down.
    if (!hasWeaponAimAxis) {
        target = glm::normalize(target * glm::quat(glm::radians(
            aimConfig.rightArmPointingRotationDegrees())));
    }
    // Weapon recoil is an additive arm response. The base aim target remains
    // authoritative, while the transient rotation is consumed by the same
    // physical arm solver instead of being overwritten by an animation pose.
    target = glm::normalize(target * glm::quat(glm::radians(
        player.weaponRecoilArmRotation)));
    part.normalArmAimTarget = target;
    part.hasNormalArmAimTarget = true;

    // Reuse the same physical aim controller as ragdoll/head aiming. Rotation
    // and position are both physical; no transform is snapped. Aim strength
    // changes how quickly the arm follows the target, never the target itself,
    // its pitch range, or the positional spring that keeps the hand centered.
    PhysicalAimConfig pointingAim = cfg.physicalAim;
    pointingAim.maxAngularSpeed = std::min(
        pointingAim.maxAngularSpeed,
        aimConfig.rightArmPointingMaxFollowSpeed());
    if (!aimConfig.hybridMode())
        pointingAim.maxAngularSpeed /=
            aimConfig.normalMovementArmAimResponseMultiplier();
    if (cfg.physicalAim.damping == PhysicalAimDamping::Physical) {
        // Keep the PD target/caps unchanged so a larger strength cannot create
        // a different effective range of motion. It only increases the rate
        // at which the physical controller corrects its existing error.
        const float pdStrength = glm::clamp(
            aimStrength / followDamping, 0.1f, 100.0f);
        pointingAim.torqueGain *= pdStrength;
        pointingAim.angularDamping *= pdStrength;
        body.angularVelocity += computeAimTorque(
            body.orientation, target, body.angularVelocity,
            pointingAim, pointingBlend) * dt;
    } else {
        const glm::vec3 desired = aimDesiredAngularVelocity(
            body.orientation, target, pointingAim, pointingBlend);
        const float blend = glm::clamp(
            dt * cfg.physicalAim.lookDamping *
                (glm::max(0.1f, aimStrength) / followDamping),
            0.0f, 1.0f);
        body.angularVelocity += (desired - body.angularVelocity) * blend;
    }

    const float cap = std::min({
        body.maxAngularSpeed,
        cfg.physicalAim.maxAngularSpeed,
        aimConfig.rightArmPointingMaxFollowSpeed()});
    const float responseCap = aimConfig.hybridMode() ? cap : cap /
        aimConfig.normalMovementArmAimResponseMultiplier();
    const float speed = glm::length(body.angularVelocity);
    if (responseCap > 0.0f && speed > responseCap)
        body.angularVelocity *= responseCap / speed;
}

void RagdollModeSystem::applyLeftArmPointMotor(RagdollBody& b,
                                               const glm::vec3& camForward,
                                               float dt)
{
    if (b.leftArmIndex < 0 || b.leftArmIndex >= (int)b.parts.size()) return;
    RagdollModePart& part = b.parts[b.leftArmIndex];
    part.hasNormalArmAimTarget = false;
    const float blend = glm::clamp(b.rightArmPointingBlend, 0.0f, 1.0f);
    const glm::vec3 armForward = glm::length(b.presentation.armForward) > 1e-5f
        ? glm::normalize(b.presentation.armForward) : camForward;
    if (blend <= 1e-4f || glm::length(armForward) < 1e-5f) return;

    const auto& cfg = RagdollModeConfig::instance().data();
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    const glm::vec3 forward = glm::normalize(armForward);
    glm::vec3 up(0.0f, 0.0f, 1.0f);
    if (glm::length(glm::cross(forward, up)) < 0.05f)
        up = glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::quat target = glm::normalize(
        aimLookRotation(forward, up) * part.aimOffset);
    part.normalArmAimTarget = target;
    part.hasNormalArmAimTarget = true;

    PhysicalAimConfig pointingAim = cfg.physicalAim;
    const float response = aimConfig.normalMovementArmAimResponseMultiplier();
    if (!aimConfig.hybridMode()) pointingAim.maxAngularSpeed /= response;
    if (cfg.physicalAim.damping == PhysicalAimDamping::Physical) {
        part.body.angularVelocity += computeAimTorque(
            part.body.orientation, target, part.body.angularVelocity,
            pointingAim, blend) * dt;
    } else {
        const glm::vec3 desired = aimDesiredAngularVelocity(
            part.body.orientation, target, pointingAim, blend);
        const float alpha = glm::clamp(dt * cfg.physicalAim.lookDamping, 0.0f, 1.0f);
        part.body.angularVelocity += (desired - part.body.angularVelocity) * alpha;
    }
    float cap = std::min(part.body.maxAngularSpeed, cfg.physicalAim.maxAngularSpeed);
    if (!aimConfig.hybridMode()) cap /= response;
    const float speed = glm::length(part.body.angularVelocity);
    if (cap > 0.0f && speed > cap) part.body.angularVelocity *= cap / speed;
}

// Capture the procedural animation pose (world transform per part) before
// physics overwrites the skeleton. Hybrid springs pull the body toward it.
void RagdollModeSystem::captureAimTargets(const Player& player, RagdollBody& b)
{
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    for (auto& part : b.parts) {
        if (part.nodeIndex < 0
            || part.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
            continue;
        const glm::mat4& nodeWorld =
            player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].worldTransform;
        glm::mat4 bodyWorld = nodeWorld * glm::inverse(part.meshLocal);
        part.aimTargetPosition = glm::vec3(bodyWorld[3]);
        part.aimTargetOrientation = glm::normalize(glm::quat_cast(glm::mat3(bodyWorld)));
        const LimbPresentation* rule =
            aimConfig.presentationEnabled() ? aimConfig.presentation(part.name)
                                            : nullptr;
        part.presentationIndependent = rule &&
            (part.name == "leftArm" || part.name == "rightArm" ||
             part.name == "head") &&
            rule->locomotionWeight > 0.001f;
        part.presentationWeight = rule
            ? glm::clamp(rule->locomotionWeight, 0.0f, 1.0f) : 0.0f;
    }
}

// Pull the body toward the procedural animation pose with a stable exponential
// blend, so any follow force is safe (no explicit-spring blow-up). At high
// follow force the limbs look like the default animation; at low force they lag
// and carry momentum from movement, look, and impacts.
void RagdollModeSystem::applyHybridSprings(RagdollBody& b, float dt)
{
    const auto& pc = RagdollModeConfig::instance().data().physicalAim;
    const float baseRate = std::max(0.0f, pc.hybridBaseRate * pc.hybridFollowForce);
    if (baseRate <= 1e-4f) return;

    for (auto& part : b.parts) {
        const float pointingBlend = (part.name == "rightArm")
            ? glm::clamp(b.rightArmPointingBlend, 0.0f, 1.0f) : 0.0f;
        // Arm sway correction runs after physics below. Keeping this pre-physics
        // rate shared prevents the old arm multiplier from saturating here.
        float rate = baseRate;
        if (rate <= 1e-4f) continue;

        const float alpha = glm::clamp(1.0f - std::exp(-rate * dt), 0.0f, 1.0f);
        const float normalPoseAlpha = alpha * (1.0f - pointingBlend);
        if (normalPoseAlpha <= 1e-4f) continue;
        const float retain = 1.0f - normalPoseAlpha;
        RigidBody& body = part.body;

        body.orientation = glm::normalize(
            glm::slerp(body.orientation, part.aimTargetOrientation, normalPoseAlpha));
        body.angularVelocity *= retain;

        // The torso position is owned by the movement tether, not the animation.
        if (part.parentIndex >= 0) {
            const glm::vec3 delta = part.aimTargetPosition - body.position;
            body.position += delta * (normalPoseAlpha * pc.hybridPositionFollow);
            body.linearVelocity *= retain;
        }
    }
}

// Reduce movement-induced arm sway after joints and collision have finished.
// The target preserves the intended arm pose relative to the torso's current
// orientation, rather than pulling toward a stale world-space angle.
void RagdollModeSystem::stabilizeHybridArms(RagdollBody& b,
                                            const Player& player,
                                            float dt)
{
    const auto& pc = RagdollModeConfig::instance().data().physicalAim;
    if (b.torsoIndex < 0 || b.torsoIndex >= (int)b.parts.size()) return;

    const float force = std::max(0.0f, pc.hybridArmsFollowForce);
    const float cameraFollow = std::max(1.0f, pc.hybridArmsCameraFollow);
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    const bool armsDefaultMode = aimConfig.armsDefaultMode();
    const float aimStabilityMultiplier = std::clamp(
        aimConfig.rightArmPointingStabilityMultiplier(), 0.0f, 100.0f);

    const glm::quat targetTorso =
        b.parts[b.torsoIndex].aimTargetOrientation;
    const glm::quat currentTorso =
        b.parts[b.torsoIndex].body.orientation;

    for (auto& part : b.parts) {
        if (part.name != "leftArm" && part.name != "rightArm") continue;
        const float pointingBlend = (part.name == "rightArm" || part.name == "leftArm")
            ? glm::clamp(b.rightArmPointingBlend, 0.0f, 1.0f) : 0.0f;
        const bool activelyPointing = pointingBlend > 1e-4f &&
            part.hasNormalArmAimTarget;

        const glm::quat armRelativeToTargetTorso = glm::normalize(
            glm::inverse(targetTorso) * part.aimTargetOrientation);
        const glm::quat centeredTarget = glm::normalize(
            currentTorso * armRelativeToTargetTorso);

        // At 1.0 this extra branch is inert. Above 1.0, blend toward the
        // exact per-arm procedural/default target captured before physics.
        // This keeps weapon-specific attachment rotations out of the arm
        // target; the weapon renderer already applies those rotations.
        glm::quat target = centeredTarget;
        float alpha = 0.0f;
        if (activelyPointing && aimStabilityMultiplier > 1e-4f) {
            // RMB-only precision assist. Use the exact target generated by
            // the physical weapon/camera motor so extra stability cannot pull
            // the gun away from the camera-forward aim line.
            target = part.normalArmAimTarget;
            const float aimRate = std::max(1.0f, pc.hybridBaseRate) *
                                  aimStabilityMultiplier * pointingBlend /
                aimConfig.normalMovementArmAimResponseMultiplier();
            alpha = glm::clamp(
                1.0f - std::exp(-aimRate * dt), 0.0f, 1.0f);
        } else if (part.presentationIndependent) {
            // R-ARM-AIM-02: the presentation target is authoritative. Do not
            // re-center it on the torso-relative walk pose, which would
            // reintroduce the clip's downward arm stance.
            target = part.aimTargetOrientation;
            const LimbPresentation* rule =
                aimConfig.presentation(part.name);
            const float response = rule && rule->blendSeconds > 0.0001f
                ? glm::clamp(rule->blendSeconds, 0.02f, 0.5f)
                : 0.15f;
            alpha = glm::clamp(
                1.0f - std::exp(-std::max(0.0f, dt) / response),
                0.0f, 1.0f);
        } else if (armsDefaultMode || cameraFollow > 1.0f) {
            const float defaultBlend =
                armsDefaultMode ? 1.0f : glm::clamp(
                    (cameraFollow - 1.0f) / cameraFollow, 0.0f, 1.0f);
            target = glm::normalize(glm::slerp(
                part.body.orientation, centeredTarget, defaultBlend));
            const float extraRate = std::max(1.0f, pc.hybridBaseRate)
                                  * (armsDefaultMode
                                      ? std::max(1.0f, cameraFollow)
                                      : cameraFollow - 1.0f);
            alpha = glm::clamp(
                1.0f - std::exp(-extraRate * dt), 0.0f, 1.0f);
        } else if (force > 1e-4f) {
            alpha = glm::clamp(
                1.0f - std::exp(-force * dt), 0.0f, 1.0f);
        }

        // Hip-fire still has a physical arm response. ADS uses the target
        // produced by applyRightArmPointMotor above, which already includes
        // recoil; the non-ADS path layers the same transient on the normal
        // authored arm target exactly once.
        if (part.name == "rightArm" && !activelyPointing &&
            glm::length(player.weaponRecoilArmRotation) > 1e-4f) {
            target = glm::normalize(target * glm::quat(glm::radians(
                player.weaponRecoilArmRotation)));
        }

        // Normal hybrid sway remains unchanged after RMB is released. While
        // RMB is held, the aimed branch above supplies the separate editable
        // precision correction instead of multiplying stabilization by zero.
        if (!activelyPointing)
            alpha *= (1.0f - pointingBlend);
        if (alpha <= 1e-4f) continue;

        if (activelyPointing && aimStabilityMultiplier >= 30.0f) {
            // ADS presentation lock: the camera target is authoritative while
            // RMB is held, so do not let residual solver jitter move the sight.
            part.body.orientation = glm::normalize(target);
            part.body.angularVelocity = glm::vec3(0.0f);
            continue;
        }
        part.body.orientation = glm::normalize(
            glm::slerp(part.body.orientation, target, alpha));
        const float velocityRetention = cameraFollow > 1.0f
            ? (1.0f / cameraFollow) : (1.0f - alpha);
        part.body.angularVelocity *= velocityRetention;
    }
}

// Keep each limb inside its configured range of motion so the body cannot fold
// or throw limbs far from their attachments. The torso is clamped relative to
// the movement yaw frame; child limbs are clamped by swing magnitude.
// R-ARM-AIM-02: final post-physics presentation correction. Physical/hybrid
// bodies keep collisions and joints, then arms/head settle smoothly onto the
// composed camera-follow target. The visual pivot is held fixed while the
// orientation changes so the shoulder/neck socket stays attached.
void RagdollModeSystem::stabilizeIndependentPresentation(RagdollBody& b,
                                                         const Player& player,
                                                         float dt)
{
    (void)player;
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    if (!aimConfig.presentationEnabled()) return;
    for (auto& part : b.parts) {
        if (!part.presentationIndependent) continue;
        if (part.name == "rightArm" && b.rightArmPointingBlend > 1e-3f)
            continue;
        const LimbPresentation* rule = aimConfig.presentation(part.name);
        if (!rule || rule->locomotionWeight <= 0.001f) continue;
        const glm::quat target = glm::normalize(part.aimTargetOrientation);
        const float response = rule->blendSeconds > 0.0001f
            ? glm::clamp(rule->blendSeconds, 0.02f, 0.5f) : 0.15f;
        const float alpha = glm::clamp(
            1.0f - std::exp(-std::max(0.0f, dt) / response), 0.0f, 1.0f);
        if (alpha <= 1e-4f) continue;
        const glm::vec3 originBefore = visualPartOrigin(
            part, part.body.position, part.body.orientation);
        const glm::quat newOrientation = glm::normalize(glm::slerp(
            part.body.orientation, target, alpha));
        part.body.position += originBefore - visualPartOrigin(
            part, part.body.position, newOrientation);
        part.body.orientation = newOrientation;
        part.body.angularVelocity *= (1.0f - alpha);
    }
}

void RagdollModeSystem::clampAimRanges(const Player& player, RagdollBody& b, float beta)
{
    const auto& pc = RagdollModeConfig::instance().data().physicalAim;
    beta = glm::clamp(beta, 0.0f, 1.0f);

    if (b.torsoIndex >= 0 && b.torsoIndex < (int)b.parts.size()) {
        RigidBody& torso = b.parts[b.torsoIndex].body;
        const glm::quat rootRot =
            glm::angleAxis(glm::radians(player.yaw), glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::quat rel = glm::normalize(glm::inverse(rootRot) * torso.orientation);
        const glm::vec3 rv = quatToRotationVector(rel);
        const float pitch = glm::radians(pc.torsoMaxPitchDeg);
        const float roll = glm::radians(pc.torsoMaxRollDeg);
        glm::vec3 clamped(
            glm::clamp(rv.x, -pitch, pitch),
            rv.y,
            glm::clamp(rv.z, -roll, roll));
        glm::vec3 rejected = rv - clamped;
        if (glm::length(rejected) > 1e-6f)
            rotateBody(torso, rootRot * (-rejected * beta));
    }

    for (int pi = 0; pi < (int)b.parts.size(); ++pi) {
        RagdollModePart& part = b.parts[pi];
        if (pi == b.rightArmIndex && b.rightArmPointingBlend > 1e-3f) continue;
        // R-ARM-AIM-02: an independent head presentation target is already
        // limited by its configured look limits; do not clamp it back to the
        // downward walk torso pose.
        if (part.presentationIndependent && part.name == "head") continue;
        if (part.parentIndex < 0 || part.parentIndex >= (int)b.parts.size()) continue;

        float maxDeg = pc.headMaxSwingDeg;
        if (part.name == "leftArm" || part.name == "rightArm")
            maxDeg = pc.armMaxSwingDeg;
        else if (part.name == "leftLeg" || part.name == "rightLeg")
            maxDeg = pc.legMaxSwingDeg;
        const float maxRad = glm::radians(maxDeg);
        if (maxRad <= 0.0f) continue;

        RigidBody& child = part.body;
        RigidBody& parent = b.parts[part.parentIndex].body;
        const glm::quat rel = glm::normalize(
            glm::inverse(parent.orientation) * child.orientation);
        const glm::quat delta = glm::normalize(
            rel * glm::inverse(part.bindRelativeRotation));
        const glm::vec3 rv = quatToRotationVector(delta);
        const float ang = glm::length(rv);
        if (ang <= maxRad + 1e-6f) continue;

        const glm::vec3 rejected = rv - rv * (maxRad / ang);
        const float invA = child.invInertia;
        const float invB = parent.invInertia;
        const float total = invA + invB;
        if (total < 1e-8f) continue;
        const glm::vec3 worldCorrection = parent.orientation * (-rejected);
        rotateBody(child, worldCorrection * (beta * invA / total));
        rotateBody(parent, -worldCorrection * (beta * invB / total));
    }
}

void RagdollModeSystem::syncAimToPlayer(Player& player, RagdollBody& b)
{
    if (b.torsoIndex < 0 || b.torsoIndex >= (int)b.parts.size()) return;
    b.torsoPosition = b.parts[b.torsoIndex].body.position;

    // R-ANIM-LUA-02: legs are owned by the procedural planted-foot IK.
    // Ragdoll physics drives torso/head/arms; writing leg physics back would
    // break planted contacts. Because leg nodes can be descendants of torso in
    // avatar rigs, capture their animation-driven world transforms first and
    // re-compensate their local transforms after the torso write so physical
    // torso motion cannot drag planted feet with it.
    struct PreservedLeg {
        int nodeIndex = -1;
        glm::mat4 world{1.0f};
    };
    PreservedLeg preservedLegs[2];
    int preservedCount = 0;
    if (mProceduralRagdoll && !player.dead) {
        const int legIndices[2] = {b.leftLegIndex, b.rightLegIndex};
        for (int legIndex : legIndices) {
            if (legIndex < 0 || legIndex >= (int)b.parts.size()) continue;
            const int nodeIndex = b.parts[legIndex].nodeIndex;
            if (nodeIndex < 0 ||
                nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
                continue;
            preservedLegs[preservedCount].nodeIndex = nodeIndex;
            preservedLegs[preservedCount].world =
                player.geometry().perfectPoseSkeleton.nodes[nodeIndex].worldTransform;
            ++preservedCount;
        }
    }

    // Authoritative movement root. Unlike ragdoll sync, player.pos/vel are owned
    // by the movement controller and are never written here.
    glm::mat4 baseRoot = glm::translate(glm::mat4(1.0f), player.pos)
                        * glm::mat4_cast(glm::angleAxis(
                              glm::radians(player.yaw), glm::vec3(0.0f, 0.0f, 1.0f)));

    // Restore authored ancestors (e.g. plrOrigin) instead of leaving them at
    // identity: procedural animation samples the skeleton on the next tick and
    // needs the authored ancestor frame. Include that frame in the ragdoll
    // parent basis so physical part world transforms stay unchanged.
    for (int anc : b.rootAncestorNodes) {
        if (anc >= 0 && anc < (int)player.geometry().perfectPoseSkeleton.nodes.size())
            player.geometry().perfectPoseSkeleton.nodes[anc].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[anc];
    }
    glm::mat4 ancestorWorld(1.0f);
    if (b.torsoIndex >= 0 && b.torsoIndex < (int)b.parts.size()) {
        auto& nodes = player.geometry().perfectPoseSkeleton.nodes;
        int anc = nodes[b.parts[b.torsoIndex].nodeIndex].parent;
        int guard = 0;
        while (anc >= 0 && anc < (int)nodes.size() && guard++ < 64) {
            ancestorWorld = nodes[anc].localTransform * ancestorWorld;
            anc = nodes[anc].parent;
        }
    }
    glm::mat4 rootWorld = baseRoot * ancestorWorld;

    // No render smoothing: the visible transform must equal the physics
    // transform so damage hitboxes line up with what is drawn.
    for (int i = 0; i < (int)b.parts.size(); ++i) {
        RagdollModePart& part = b.parts[i];
        // R-ANIM-LUA-02: legs are owned by the procedural planted-foot IK.
        // Ragdoll physics drives torso/head/arms; writing leg physics back
        // would break planted contacts under the Luau policy.
        if (mProceduralRagdoll &&
            (part.name == "leftLeg" || part.name == "rightLeg"))
            continue;
        if (part.nodeIndex < 0
            || part.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
            continue;

        glm::mat4 childWorld = visualPartWorld(
            part, part.body.position, part.body.orientation);
        glm::mat4 parentWorld = rootWorld;
        if (part.skeletonParentPart >= 0
            && part.skeletonParentPart < (int)b.parts.size()) {
            const RagdollModePart& parent = b.parts[part.skeletonParentPart];
            parentWorld = visualPartWorld(
                parent, parent.body.position, parent.body.orientation);
        }

        player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform =
            glm::inverse(parentWorld) * childWorld;
    }

    if (preservedCount > 0) {
        // Refresh parent world transforms after the torso/limb writeback, then
        // counter-rotate each leg's local transform to keep its animation
        // world transform (and therefore its planted foot) fixed.
        player.updateModelWorldTransforms();
        auto& nodes = player.geometry().perfectPoseSkeleton.nodes;
        for (int i = 0; i < preservedCount; ++i) {
            const int nodeIndex = preservedLegs[i].nodeIndex;
            const int parent = nodes[nodeIndex].parent;
            const glm::mat4 parentWorld =
                (parent >= 0 && parent < (int)nodes.size())
                    ? nodes[parent].worldTransform : rootWorld;
            const glm::mat4 local =
                glm::inverse(parentWorld) * preservedLegs[i].world;
            nodes[nodeIndex].localTransform = local;
        }
    }

    // R-ARM-AIM-02: make the independent presentation part's visible node
    // orientation equal its physics body orientation after the skeleton parent
    // frame is resolved. This removes the parent-frame residual that otherwise
    // left the arm/head visibly offset from the requested camera-follow target,
    // while keeping the shoulder/neck pivot at its physics visual origin.
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    if (aimConfig.presentationEnabled()) {
        player.updateModelWorldTransforms();
        auto& nodes = player.geometry().perfectPoseSkeleton.nodes;
        for (const RagdollModePart& part : b.parts) {
            if (!part.presentationIndependent) continue;
            if (part.nodeIndex < 0 || part.nodeIndex >= (int)nodes.size())
                continue;
            const int parent = nodes[part.nodeIndex].parent;
            const glm::mat4 parentWorld =
                (parent >= 0 && parent < (int)nodes.size())
                    ? nodes[parent].worldTransform : rootWorld;
            glm::mat4 meshLinear = part.meshLocal;
            meshLinear[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
            const glm::mat4 desiredWorld =
                glm::translate(glm::mat4(1.0f), visualPartOrigin(
                    part, part.body.position, part.body.orientation)) *
                glm::mat4_cast(part.body.orientation) * meshLinear;
            nodes[part.nodeIndex].localTransform =
                glm::inverse(parentWorld) * desiredWorld;
        }
        player.updateModelWorldTransforms();
    }
}

void RagdollModeSystem::updateAim(float dt, const World& world, Player& player,
                                  const glm::vec3& camForward,
                                  const glm::vec3& camPosition,
                                  bool rightMouseHeld,
                                  const glm::vec3& camUp)
{
    if (!mAimActive) return;
    RagdollBody& b = mAim;
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    const bool pointingWanted = aimConfig.rightArmPointingRmb()
                             && rightMouseHeld && b.rightArmIndex >= 0;
    stepAimBody(dt, world, player, b, camForward, camPosition,
                pointingWanted, camUp, true);

    if (mAimTransformTracePending) {
        logAimTransformSnapshot(player, b, "post_sync");
        mAimTransformTracePending = false;
    }

    constexpr uint64_t kLiveTraceIntervalTicks = 30;
    const uint64_t tick = player.movementSimulationTick;
    if (!mAimLiveTraceHasSample ||
        tick - mAimLiveTraceLastTick >= kLiveTraceIntervalTicks) {
        logAimLiveSnapshot(player, b, camForward, camPosition,
                           rightMouseHeld, AimBodyConfig::instance().hybridMode());
        mAimLiveTraceLastTick = tick;
        mAimLiveTraceHasSample = true;
    }

    cacheReplicatedPose(player, b,
        (AimBodyConfig::instance().hybridMode() || mProceduralRagdoll)
            ? RAGDOLL_NET_HYBRID : RAGDOLL_NET_PHYSICAL,
        (uint32_t)player.movementSimulationTick);
    if (mProceduralRagdoll)
        emitProceduralRagdollSample(player, b, false, player.username.c_str());
}

void RagdollModeSystem::emitProceduralRagdollSample(
    const Player& player, const RagdollBody& b, bool isNpc,
    const char* actorLabel)
{
    static std::unordered_map<const Player*, uint64_t> lastSampleTick;
    if (lastSampleTick.size() > 512) lastSampleTick.clear();
    const uint64_t tick = player.movementSimulationTick;
    uint64_t& last = lastSampleTick[&player];
    if (last != 0 && tick >= last && tick - last < 15) return;
    last = tick;

    auto angleDeg = [](const glm::quat& a, const glm::quat& c) {
        const float d = std::fabs(glm::dot(glm::normalize(a), glm::normalize(c)));
        return glm::degrees(2.0f * std::acos(glm::clamp(d, 0.0f, 1.0f)));
    };
    float maxAngular = 0.0f;
    bool finite = true;
    for (const auto& part : b.parts) {
        maxAngular = std::max(maxAngular, glm::length(part.body.angularVelocity));
        const auto& p = part.body.position;
        const auto& q = part.body.orientation;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
            !std::isfinite(q.w) || !std::isfinite(q.x) ||
            !std::isfinite(q.y) || !std::isfinite(q.z))
            finite = false;
    }
    float torsoErr = 0.0f, headErr = 0.0f;
    float torsoAngular = 0.0f, headAngular = 0.0f;
    float tetherError = 0.0f;
    if (b.torsoIndex >= 0 && b.torsoIndex < (int)b.parts.size()) {
        const auto& torso = b.parts[b.torsoIndex];
        torsoAngular = glm::length(torso.body.angularVelocity);
        if (torso.hasNormalArmAimTarget || torso.aimTargetOrientation.w != 0.0f)
            torsoErr = angleDeg(torso.body.orientation,
                                torso.aimTargetOrientation);
        const glm::quat rootRot = glm::angleAxis(
            glm::radians(player.yaw), glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::vec3 target = player.pos - rootRot * b.rootOffsetLocal;
        tetherError = glm::length(torso.body.position - target);
    }
    if (b.headIndex >= 0 && b.headIndex < (int)b.parts.size()) {
        const auto& head = b.parts[b.headIndex];
        headAngular = glm::length(head.body.angularVelocity);
        if (head.aimTargetOrientation.w != 0.0f)
            headErr = angleDeg(head.body.orientation, head.aimTargetOrientation);
    }
    const std::string actor = (actorLabel && *actorLabel)
        ? std::string(actorLabel) : (isNpc ? "npc" : "player");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "anim.procedural.ragdoll", actor,
        "look-driven procedural ragdoll stability sample",
        static_cast<std::uint32_t>(tick),
        nlohmann::json{
            {"actor", actor},
            {"actor_kind", isNpc ? "npc" : "player"},
            {"avatar", player.avatarName()},
            {"tick", tick},
            {"mode", "hybrid"},
            {"parts", b.parts.size()},
            {"max_angular_speed", maxAngular},
            {"torso_angular_speed", torsoAngular},
            {"head_angular_speed", headAngular},
            {"torso_target_error_deg", torsoErr},
            {"head_target_error_deg", headErr},
            {"root_tether_error_m", tetherError},
            {"finite", finite}},
        __FILE__, __LINE__, __FUNCTION__);
}

void RagdollModeSystem::stepAimBody(float dt, const World& world, Player& player,
                                    RagdollBody& b, const glm::vec3& aimForward,
                                    const glm::vec3& aimPosition,
                                    bool pointingWanted, const glm::vec3& aimUp,
                                    bool applyPresentationResponse)
{
    const float armRecovery = std::max(0.0f, player.weaponRecoilArmRecoveryRate);
    const float armStep = std::max(0.0f, dt) * armRecovery;
    auto decayArm = [armStep](float& value) {
        if (value > 0.0f) value = std::max(0.0f, value - armStep);
        else if (value < 0.0f) value = std::min(0.0f, value + armStep);
    };
    decayArm(player.weaponRecoilArmRotation.x);
    decayArm(player.weaponRecoilArmRotation.y);
    decayArm(player.weaponRecoilArmRotation.z);
    const auto& cfg = RagdollModeConfig::instance().data();
    const AimBodyConfig& aimConfig = AimBodyConfig::instance();
    const bool hybrid = aimConfig.hybridMode() || mProceduralRagdoll;
    b.activationTime += dt;

    const glm::vec3 rawForward = glm::length(aimForward) > 1e-5f
        ? glm::normalize(aimForward) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 rawUp = glm::length(aimUp) > 1e-5f
        ? glm::normalize(aimUp) : glm::vec3(0.0f, 0.0f, 1.0f);
    const AimBodyConfig::ModeResponseOverride* response =
        applyPresentationResponse ? aimConfig.bodycamResponseOverride() : nullptr;
    if (!response) {
        b.presentation.headForward = rawForward;
        b.presentation.headUp = rawUp;
        b.presentation.torsoForward = rawForward;
        b.presentation.armForward = rawForward;
        b.presentation.weaponForward = rawForward;
        b.presentation.initialized = false;
    } else {
        if (!b.presentation.initialized) {
            b.presentation.headForward = rawForward;
            b.presentation.headUp = rawUp;
            b.presentation.torsoForward = rawForward;
            b.presentation.armForward = rawForward;
            b.presentation.weaponForward = rawForward;
            b.presentation.initialized = true;
        } else {
            const float safeDt = std::max(0.0f, dt);
            auto stepForward = [safeDt](glm::vec3& current, const glm::vec3& target,
                                        float tau) {
                const float alpha = 1.0f - std::exp(-safeDt /
                    std::clamp(tau, 0.01f, 2.0f));
                current = glm::normalize(current + (target - current) * alpha);
            };
            stepForward(b.presentation.torsoForward, rawForward,
                        response->torsoResponseSeconds);
            stepForward(b.presentation.headForward,
                        response->headFollowsBody ? b.presentation.torsoForward
                                                  : rawForward,
                        response->headResponseSeconds);
            stepForward(b.presentation.armForward,
                        response->headFollowsBody ? b.presentation.headForward
                                                  : rawForward,
                        response->armResponseSeconds);
            stepForward(b.presentation.weaponForward, rawForward,
                        response->weaponStabilitySeconds);
            const glm::vec3 headUpTarget = response->headFollowsBody
                ? glm::vec3(0.0f, 0.0f, 1.0f) : rawUp;
            const float upAlpha = 1.0f - std::exp(-safeDt /
                std::clamp(response->headResponseSeconds, 0.01f, 2.0f));
            b.presentation.headUp = glm::normalize(
                b.presentation.headUp + (headUpTarget - b.presentation.headUp) * upAlpha);
            glm::vec3 right = glm::cross(b.presentation.headForward,
                                         b.presentation.headUp);
            if (glm::length(right) > 1e-4f) {
                right = glm::normalize(right);
                b.presentation.headUp = glm::normalize(
                    glm::cross(right, b.presentation.headForward));
            } else {
                b.presentation.headUp = glm::vec3(0.0f, 0.0f, 1.0f);
            }
        }
    }

    // Restore authored ancestors before capturing this tick's procedural pose;
    // the physical writeback owns the final body-part frame below.
    const size_t nodeCount = std::min(player.geometry().perfectPoseSkeleton.nodes.size(),
                                      player.geometry().perfectPoseSkeleton.restLocalTransforms.size());
    const bool presentationActive = aimConfig.presentationEnabled() &&
                                    !aimConfig.presentations().empty();
    if (hybrid || presentationActive) {
        for (int anc : b.rootAncestorNodes) {
            if (anc >= 0 && anc < (int)nodeCount)
                player.geometry().perfectPoseSkeleton.nodes[anc].localTransform =
                    player.geometry().perfectPoseSkeleton.restLocalTransforms[anc];
        }
        player.updateModelWorldTransforms();
        captureAimTargets(player, b);
        if (presentationActive) {
            // R-ARM-AIM-02: for an independent presentation part the physical
            // target is the camera look direction composed from the configured
            // pitch/yaw weights, not the clip-relative correction. This keeps
            // the walking clip from pulling the visible arm/head back down.
            const float camPitchDeg = glm::degrees(std::asin(glm::clamp(
                rawForward.z, -1.0f, 1.0f)));
            const glm::vec2 flatForward(rawForward.x, rawForward.y);
            const float camYawDeg = glm::length(flatForward) > 1e-5f
                ? glm::degrees(std::atan2(flatForward.y, flatForward.x))
                : player.yaw;
            const float yawRelDeg = std::fmod(
                camYawDeg - player.yaw + 540.0f, 360.0f) - 180.0f;
            for (RagdollModePart& part : b.parts) {
                if (!part.presentationIndependent) continue;
                const LimbPresentation* rule =
                    aimConfig.presentation(part.name);
                if (!rule) continue;
                const float targetYaw = player.yaw + glm::clamp(
                    yawRelDeg * rule->yawWeight,
                    -rule->yawLimitDeg, rule->yawLimitDeg);
                const float targetPitch = glm::clamp(
                    camPitchDeg * rule->pitchWeight,
                    -rule->pitchLimitDeg, rule->pitchLimitDeg);
                const float yawRad = glm::radians(targetYaw);
                const float pitchRad = glm::radians(targetPitch);
                const glm::vec3 lookDir(
                    std::cos(pitchRad) * std::cos(yawRad),
                    std::cos(pitchRad) * std::sin(yawRad),
                    std::sin(pitchRad));
                glm::vec3 up(0.0f, 0.0f, 1.0f);
                if (glm::length(glm::cross(lookDir, up)) < 0.05f)
                    up = glm::length(rawUp) > 1e-5f ? rawUp : glm::vec3(0.0f, 1.0f, 0.0f);
                part.aimTargetOrientation = glm::normalize(
                    aimLookRotation(lookDir, up) * part.aimOffset);
            }
        }
    }

    const float blendTarget = pointingWanted ? 1.0f : 0.0f;
    const float blendAlpha = glm::clamp(
        1.0f - std::exp(-aimConfig.rightArmPointingBlendRate() * dt), 0.0f, 1.0f);
    b.rightArmPointingBlend += (blendTarget - b.rightArmPointingBlend) * blendAlpha;
    b.rightArmPointing = pointingWanted || b.rightArmPointingBlend > 1e-3f;

    tetherAimRoot(player, b, dt);
    if (cfg.headMode == "mouse_aim" &&
        b.headIndex >= 0 && b.headIndex < (int)b.parts.size()) {
        dampHeadMovementInfluence(b.parts[b.headIndex].body, player.vel,
                                  cfg.headMovementInfluence, dt);
    }
    applyAimMotor(b, aimForward, aimUp, dt);
    if (hybrid) applyHybridSprings(b, dt);
    const glm::vec3 armAimForward = glm::length(b.presentation.headForward) > 1e-5f
        ? glm::normalize(b.presentation.headForward) : aimForward;
    applyRightArmPointMotor(b, player, armAimForward, aimPosition, dt);
    applyLeftArmPointMotor(b, armAimForward, dt);

    glm::vec3 gravity(0.0f, 0.0f, -GRAVITY * cfg.gravityScale);
    for (auto& part : b.parts) integrate(part.body, gravity, dt);
    solveJoints(cfg.solverIterations, true, b);
    if (cfg.worldCollision)
        for (auto& part : b.parts) collideWithWorld(part.body, world, dt);
    if (cfg.selfCollision) selfCollision(b);
    solveJoints(cfg.solverIterations / 2, true, b);
    if (cfg.selfCollision)
        for (int i = 0; i < cfg.selfCollisionIterations; ++i) selfCollision(b);
    if (cfg.worldCollision)
        for (auto& part : b.parts) depenetrateWorld(part.body, world, 2);
    if (hybrid) stabilizeHybridArms(b, player, dt);
    clampAimRanges(player, b, 1.0f);
    solveRotationLimits(1.0f, b);
    stabilizeIndependentPresentation(b, player, dt);
    tetherAimRoot(player, b, dt);
    syncAimToPlayer(player, b);
    player.updateModelWorldTransforms();
}

void RagdollModeSystem::updateNpcAim(float dt, const World& world, Npc& npc,
                                     const glm::vec3& aimForward,
                                     const glm::vec3& aimPoint,
                                     bool primaryHeld,
                                     const ArmRagdollConfig* armRagdoll)
{
    if (npc.body.dead || npc.body.currentHp <= 0) {
        clearNpcAim(npc.id);
        return;
    }
    if (npc.body.geometry().perfectPoseSkeleton.nodes.empty() ||
        npc.body.geometry().physicalBody.parts.empty()) {
        clearNpcAim(npc.id);
        return;
    }

    auto& body = mNpcAimBodies[npc.id];
    const std::string avatar = npc.body.avatarName();
    const auto knownAvatar = mNpcAimAvatarNames.find(npc.id);
    const bool avatarChanged = knownAvatar == mNpcAimAvatarNames.end() ||
                               knownAvatar->second != avatar;
    const bool armNow = armRagdoll && armRagdoll->enabled;
    const bool armConfigChanged = armNow &&
        (!sameArmRagdollConfig(body.armRagdollConfig, *armRagdoll) ||
         body.armRagdollConfigGeneration !=
             RagdollModeConfig::instance().data().generation);
    if (body.parts.empty() || avatarChanged ||
        (armNow && body.armRagdollWeaponId != npc.body.equippedWeaponId) ||
        armConfigChanged ||
        (!armNow && body.armRagdollActive)) {
        if (armNow)
            activateArmRagdollBody(npc.body, body, npc.body.equippedWeaponId,
                                   *armRagdoll);
        else
            buildAimBody(npc.body, body);
        if (avatarChanged) {
            mNpcAimAvatarNames[npc.id] = avatar;
            mNpcAimLogTicks[npc.id] = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "actor-hybrid.pose-input", "npc-" + std::to_string(npc.id),
                "npc hybrid body initialized", (uint32_t)npc.body.movementSimulationTick,
                {{"actor_id", npc.id}, {"actor_kind", "npc"}, {"pose_source", "server_npc_aim"},
                 {"aimbody_mode", AimBodyConfig::instance().mode()},
                 {"hybrid", AimBodyConfig::instance().hybridMode()}, {"parts", body.parts.size()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    glm::vec3 forward = aimForward;
    if (glm::length(forward) < 1e-5f) forward = npc.currentFacing;
    if (glm::length(forward) < 1e-5f) forward = glm::vec3(0, 1, 0);
    forward = glm::normalize(forward);
    // The existing motor aims at camPosition + forward * 100.  Supplying this
    // synthetic origin preserves the exact player weapon/arm motor while the
    // NPC remains driven by target/facing state rather than camera input.
    if (armNow) {
        stepArmRagdoll(dt, world, npc.body, body, forward, primaryHeld);
        return;
    }
    const glm::vec3 motorOrigin = aimPoint - forward * 100.0f;
    stepAimBody(dt, world, npc.body, body, forward, motorOrigin,
                AimBodyConfig::instance().rightArmPointingRmb());
    if (mProceduralRagdoll) {
        const std::string label = "npc-" + std::to_string(npc.id);
        emitProceduralRagdollSample(npc.body, body, true, label.c_str());
    }

    const uint64_t tick = npc.body.movementSimulationTick;
    uint64_t& last = mNpcAimLogTicks[npc.id];
    if (last == 0 || tick - last >= 30) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Verbose,
            "actor-hybrid.pose-final", "npc-" + std::to_string(npc.id),
            "npc hybrid pose solved", (uint32_t)tick,
            {{"actor_id", npc.id}, {"actor_kind", "npc"}, {"pose_source", "server_npc_aim"},
             {"backend", "aimbody_hybrid"}, {"hybrid", AimBodyConfig::instance().hybridMode()},
             {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
             {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
             {"aim", {forward.x, forward.y, forward.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        last = tick;
    }
}

void RagdollModeSystem::clearNpcAim(uint32_t npcId)
{
    mNpcAimBodies.erase(npcId);
    mNpcAimAvatarNames.erase(npcId);
    mNpcAimLogTicks.erase(npcId);
}

void RagdollModeSystem::clearRemoteAim(const Player* player)
{
    if (!player) return;
    mRemoteAimBodies.erase(player);
    mRemoteAimAvatars.erase(player);
}

void RagdollModeSystem::updateRemoteAim(float dt, const World& world,
                                        Player& player,
                                        const glm::vec3& aimForward,
                                        const glm::vec3& aimPoint)
{
    if (!mProceduralRagdoll) {
        if (!mRemoteAimBodies.empty()) {
            mRemoteAimBodies.clear();
            mRemoteAimAvatars.clear();
        }
        return;
    }
    if (player.dead || player.geometry().perfectPoseSkeleton.nodes.empty() ||
        player.geometry().physicalBody.parts.empty()) {
        clearRemoteAim(&player);
        return;
    }
    if (mRemoteAimBodies.size() > 512) {
        mRemoteAimBodies.clear();
        mRemoteAimAvatars.clear();
    }
    auto& body = mRemoteAimBodies[&player];
    const std::string avatar = player.avatarName();
    auto known = mRemoteAimAvatars.find(&player);
    const bool avatarChanged = known == mRemoteAimAvatars.end() ||
                               known->second != avatar;
    if (body.parts.empty() || avatarChanged) {
        std::vector<glm::mat4> saved;
        saved.reserve(player.geometry().perfectPoseSkeleton.nodes.size());
        for (const auto& node : player.geometry().perfectPoseSkeleton.nodes)
            saved.push_back(node.localTransform);
        buildAimBody(player, body);
        const size_t n = std::min(saved.size(),
                                  player.geometry().perfectPoseSkeleton.nodes.size());
        for (size_t i = 0; i < n; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform = saved[i];
        player.updateModelWorldTransforms();
        mRemoteAimAvatars[&player] = avatar;
    }
    glm::vec3 forward = aimForward;
    if (glm::length(forward) < 1e-5f) forward = player.aimDirection;
    if (glm::length(forward) < 1e-5f)
        forward = glm::vec3(std::cos(glm::radians(player.yaw)),
                            std::sin(glm::radians(player.yaw)), 0.0f);
    if (glm::length(forward) < 1e-5f) forward = glm::vec3(1.0f, 0.0f, 0.0f);
    forward = glm::normalize(forward);
    const glm::vec3 motorOrigin = aimPoint - forward * 100.0f;
    stepAimBody(dt, world, player, body, forward, motorOrigin, false);
    emitProceduralRagdollSample(player, body, true,
                                player.username.c_str());
}

void RagdollModeSystem::cacheReplicatedPose(const Player& player,
                                            const RagdollBody& b, uint8_t mode,
                                            uint32_t sourceTick)
{
    mReplicated.active = true;
    mReplicated.mode = mode;
    mReplicated.sourceTick = sourceTick;
    mReplicated.count = 0;
    // The owning client's root is authoritative while the body is physical.
    mReplicated.rootPosition = player.pos;
    mReplicated.rootYaw = player.yaw;
    for (int i = 0; i < kRagdollLimbCount; ++i) {
        const char* name = ragdollReplicatedPartName(i);
        const int pi = findPartByName(b.parts, name);
        if (pi < 0) continue;
        RagdollLimbState& s = mReplicated.limbs[mReplicated.count];
        s.position = b.parts[pi].body.position;
        s.orientation = b.parts[pi].body.orientation;

        // Damage hitbox using the exact formula the client's hit detection uses
        // for a rendered part: world center of the collider box, node-local
        // half extents (clamped), from the refreshed world transforms.
        for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
            if (part.name != name) continue;
            if (part.collider.triangles.empty()) break;
            const glm::vec3 localCenter =
                (part.collider.localMin + part.collider.localMax) * 0.5f;
            s.hitCenter = glm::vec3(part.worldTransform * glm::vec4(localCenter, 1.0f));
            s.hitHalf = glm::max(
                (part.collider.localMax - part.collider.localMin) * 0.5f,
                glm::vec3(0.12f));
            break;
        }
        ++mReplicated.count;
    }
    if (mReplicated.count == 0)
        mReplicated.active = false;
}

void RagdollModeSystem::clearReplicatedPose()
{
    mReplicated.active = false;
    mReplicated.mode = RAGDOLL_NET_OFF;
    mReplicated.count = 0;
}

void RagdollModeSystem::clearReplicatedBody(uint32_t ownerId)
{
    mReplicatedBodies.erase(ownerId);
}

void RagdollModeSystem::applyReplicatedPose(Player& player, uint32_t ownerId,
                                            const RagdollReplicationPose& pose)
{
    if (!pose.active || pose.count == 0) {
        clearReplicatedBody(ownerId);
        return;
    }

    auto it = mReplicatedBodies.find(ownerId);
    if (it == mReplicatedBodies.end())
        it = mReplicatedBodies.emplace(ownerId, RagdollBody{}).first;
    RagdollBody& b = it->second;

    if (b.parts.empty()) {
        // Bind from the model rest pose so meshLocal is the true body-to-mesh
        // offset, exactly like local activation. Preserve the current animated
        // pose for arm-only replication so only the right arm changes.
        std::vector<glm::mat4> saved;
        saved.reserve(player.geometry().perfectPoseSkeleton.nodes.size());
        for (const auto& node : player.geometry().perfectPoseSkeleton.nodes)
            saved.push_back(node.localTransform);
        const size_t n = std::min(player.geometry().perfectPoseSkeleton.nodes.size(),
                                  player.geometry().perfectPoseSkeleton.restLocalTransforms.size());
        for (size_t i = 0; i < n; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[i];
        player.updateModelWorldTransforms();
        initParts(player, b, true);
        if (b.parts.empty()) {
            mReplicatedBodies.erase(it);
            return;
        }
        const size_t restore = std::min(saved.size(),
                                        player.geometry().perfectPoseSkeleton.nodes.size());
        for (size_t i = 0; i < restore; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform = saved[i];
        player.updateModelWorldTransforms();
    }

    const bool armOnly = pose.mode == RAGDOLL_NET_ARM_RAGDOLL;
    for (int i = 0; i < pose.count && i < kRagdollLimbCount; ++i) {
        if (armOnly && i != 3) continue;
        const int pi = findPartByName(b.parts, ragdollReplicatedPartName(i));
        if (pi < 0) continue;
        RagdollModePart& part = b.parts[pi];
        part.body.position = pose.limbs[i].position;
        part.body.orientation = glm::normalize(pose.limbs[i].orientation);
    }

    // Authoritative movement root stays the replica's interpolated root; only
    // the limb transforms come from the wire.
    player.updateModelWorldTransforms();
    if (armOnly)
        syncArmToPlayer(player, b);
    else
        syncAimToPlayer(player, b);
    player.updateModelWorldTransforms();
}

void RagdollModeSystem::initParts(const Player& player, RagdollBody& b,
                                  bool deriveAttachmentAnchorsFromBind)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    b.parts.clear();
    b.rootAncestorNodes.clear();
    b.torsoIndex = b.headIndex = b.leftArmIndex = b.rightArmIndex = -1;
    b.leftLegIndex = b.rightLegIndex = -1;

    struct PartDef { const char* name; float defaultMass; };
    const PartDef defs[] = {
        {"torso", 8.0f}, {"head", 2.0f},
        {"leftArm", 1.5f}, {"rightArm", 1.5f},
        {"leftLeg", 2.5f}, {"rightLeg", 2.5f},
    };

    auto findBodyPart = [&](const std::string& name) -> const PhysicalBodyPart* {
        for (const auto& bp : player.geometry().physicalBody.parts)
            if (bp.name == name) return &bp;
        return nullptr;
    };

    // Canonical physics frame: the character frame (yaw only), shared by all
    // parts. The model's baked Z-up rotation stays in meshLocal, so the body
    // frame has no surprise 90-degree rotation.
    const glm::quat bindCanonical = glm::angleAxis(glm::radians(player.yaw), glm::vec3(0, 0, 1));

    for (const auto& d : defs) {
        const PhysicalBodyPart* bp = findBodyPart(d.name);
        if (!bp || bp->nodeIndex < 0
            || bp->nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
            continue;

        RagdollModePart part;
        part.name = d.name;
        part.nodeIndex = bp->nodeIndex;

        const glm::mat4& nodeWorld = player.geometry().perfectPoseSkeleton.nodes[bp->nodeIndex].worldTransform;
        const glm::vec3 nodePos = glm::vec3(nodeWorld[3]);
        const glm::quat canonicalRot = bindCanonical;

        // Mesh rotation relative to the canonical body frame.
        glm::quat meshRot = glm::normalize(
            glm::inverse(canonicalRot) * quatFromMatrixCanonical(nodeWorld));

        // Derive the capsule from the mesh collider bounds (mesh space), then
        // express it in the canonical body frame.
        glm::vec3 capsuleCenter(0.0f);
        glm::vec3 axis(0.0f, 0.0f, 1.0f);
        float radius = 0.1f;
        float halfHeight = 0.2f;
        const Collider& col = bp->collider;
        if (col.localMax.x >= col.localMin.x || col.localMax.y >= col.localMin.y ||
            col.localMax.z >= col.localMin.z) {
            glm::vec3 e = (col.localMax - col.localMin) * 0.5f;
            capsuleCenter = (col.localMax + col.localMin) * 0.5f;
            int ai = 0;
            if (e.y > e[ai]) ai = 1;
            if (e.z > e[ai]) ai = 2;
            axis = glm::vec3(0.0f);
            axis[ai] = 1.0f;
            float other0 = e[(ai + 1) % 3];
            float other1 = e[(ai + 2) % 3];
            radius = std::max(0.02f, std::min(other0, other1));
            halfHeight = std::max(0.0f, e[ai] - radius);
        }
        capsuleCenter = meshRot * capsuleCenter;
        axis = meshRot * axis;

        glm::vec3 comOffset(0.0f);
        auto capIt = cfg.capsules.find(d.name);
        if (capIt != cfg.capsules.end()) {
            if (capIt->second.radius > 0.0f) radius = capIt->second.radius;
            if (capIt->second.halfHeight >= 0.0f) halfHeight = capIt->second.halfHeight;
            capsuleCenter += capIt->second.offset;
            if (capIt->second.hasAxis) axis = capIt->second.axis;
            comOffset = capIt->second.centerOfMass;
        }

        // The physics center of mass sits at the capsule center plus the
        // editable per-part COM offset. This makes a limb hang from its
        // attachment instead of behaving like an inverted pendulum.
        glm::vec3 comLocal = capsuleCenter + comOffset;
        part.body.position = nodePos + canonicalRot * comLocal;
        part.body.orientation = canonicalRot;
        part.body.capsuleRadius = radius;
        part.body.capsuleHalfHeight = halfHeight;
        part.body.localAxis = axis;
        // Capsule center relative to the body COM frame.
        part.body.capsuleCenter = -comOffset;

        glm::mat4 bodyBindWorld = glm::translate(glm::mat4(1.0f), part.body.position)
                                * glm::mat4_cast(canonicalRot);
        part.meshLocal = glm::inverse(bodyBindWorld) * nodeWorld;

        float massKg = d.defaultMass;
        auto massIt = cfg.massKg.find(d.name);
        if (massIt != cfg.massKg.end()) massKg = massIt->second;
        massKg *= cfg.massGlobalMultiplier;
        part.body.staticBody = false;
        setBodyMass(part.body, massKg);

        part.body.linearDamping = cfg.bodyLinearDamping;
        part.body.angularDamping = cfg.bodyAngularDamping;
        part.body.stopLinearSpeed = cfg.stopLinearSpeed;
        part.body.stopAngularSpeed = cfg.stopAngularSpeed;
        part.body.restitution = cfg.restitution;
        part.body.friction = cfg.friction;
        part.body.maxLinearSpeed = cfg.maxFallSpeed;
        part.body.maxAngularSpeed = cfg.maxAngularSpeed;

        // Aim offset: map the configured local front/up axes onto the look
        // convention (local +Y forward, +Z up).
        {
            glm::quat aimOffset(1.0f, 0.0f, 0.0f, 0.0f);
            auto aimIt = cfg.aim.find(d.name);
            if (aimIt != cfg.aim.end()) {
                glm::vec3 f = aimIt->second.frontAxis;
                glm::vec3 u = aimIt->second.upAxis;
                if (glm::length(f) > 1e-5f) {
                    f = glm::normalize(f);
                    if (glm::length(u) < 1e-5f) u = glm::vec3(0.0f, 0.0f, 1.0f);
                    u = glm::normalize(u);
                    glm::vec3 r = glm::cross(f, u);
                    if (glm::length(r) < 1e-5f) r = glm::cross(f, glm::vec3(0.0f, 0.0f, 1.0f));
                    if (glm::length(r) < 1e-5f) r = glm::cross(f, glm::vec3(1.0f, 0.0f, 0.0f));
                    r = glm::normalize(r);
                    u = glm::normalize(glm::cross(r, f));
                    glm::mat3 basis(r, f, u);
                    aimOffset = glm::inverse(glm::normalize(glm::quat_cast(basis)));
                }
            }
            part.aimOffset = aimOffset;
        }

        part.renderPosition = part.body.position;
        part.renderOrientation = part.body.orientation;
        part.renderSmoothed = false;

        // RAG-003: entering ragdoll preserves current velocity.
        part.body.linearVelocity = player.vel;

        int idx = (int)b.parts.size();
        b.parts.push_back(std::move(part));

        const std::string& n = b.parts[idx].name;
        if (n == "torso") b.torsoIndex = idx;
        else if (n == "head") b.headIndex = idx;
        else if (n == "leftArm") b.leftArmIndex = idx;
        else if (n == "rightArm") b.rightArmIndex = idx;
        else if (n == "leftLeg") b.leftLegIndex = idx;
        else if (n == "rightLeg") b.rightLegIndex = idx;
    }

    // Map skeleton node -> part index so each part can find its nearest
    // skeleton-ancestor part (flat export = root; nested export = parent part).
    std::unordered_map<int, int> nodeToPart;
    for (int i = 0; i < (int)b.parts.size(); ++i)
        nodeToPart[b.parts[i].nodeIndex] = i;

    for (int i = 0; i < (int)b.parts.size(); ++i) {
        RagdollModePart& part = b.parts[i];
        int anc = player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].parent;
        int guard = 0;
        while (anc >= 0 && anc < (int)player.geometry().perfectPoseSkeleton.nodes.size() && guard++ < 64) {
            auto it = nodeToPart.find(anc);
            if (it != nodeToPart.end()) {
                part.skeletonParentPart = it->second;
                break;
            }
            anc = player.geometry().perfectPoseSkeleton.nodes[anc].parent;
        }
    }

    // Attachments: connect the child's authored Blender node origin to a point
    // on the parent. meshLocal[3] is the COM-to-node bind translation, so this
    // pins the joint at the shoulder/hip node origin rather than the capsule end
    // near the middle of the limb. With the visual origin using the same
    // meshLocal[3], a limb then rotates about its shoulder/hip, not its center.
    const char* attachNames[] = {"head", "leftArm", "rightArm", "leftLeg", "rightLeg"};
    for (const char* name : attachNames) {
        int childIdx = findPartByName(b.parts, name);
        if (childIdx < 0) continue;
        auto attIt = cfg.attachments.find(name);
        if (attIt == cfg.attachments.end()) continue;
        int parentIdx = findPartByName(b.parts, attIt->second.parent);
        if (parentIdx < 0) continue;

        RagdollModePart& child = b.parts[childIdx];
        RagdollModePart& parent = b.parts[parentIdx];

        child.parentIndex = parentIdx;
        // Arms may stretch a little away from the shoulder while extending.
        {
            const std::string partName(name);
            if (partName == "leftArm" || partName == "rightArm")
                child.maxStretch = cfg.armMaxStretch;
        }
        child.hasRotationLimits = attIt->second.hasRotationLimits;
        child.rotMinDeg = attIt->second.rotMinDeg;
        child.rotMaxDeg = attIt->second.rotMaxDeg;

        // Default anchor: the child's authored node origin from the bind pose
        // (shoulder/hip). Can be overridden independently on the parent side
        // and the child side from config.
        glm::vec3 anchor = child.body.position
            + child.body.orientation * glm::vec3(child.meshLocal[3]);

        if (attIt->second.hasChildOffset && !deriveAttachmentAnchorsFromBind)
            child.childLocalAnchor = attIt->second.childOffset;
        else
            child.childLocalAnchor = glm::inverse(child.body.orientation)
                * (anchor - child.body.position);

        if (attIt->second.hasParentOffset && !deriveAttachmentAnchorsFromBind)
            child.parentLocalAnchor = attIt->second.offset;
        else
            child.parentLocalAnchor = glm::inverse(parent.body.orientation)
                * (anchor - parent.body.position);

        glm::vec3 parentAnchorWorld = parent.body.position
            + parent.body.orientation * child.parentLocalAnchor;
        child.restLength = glm::length(child.body.position - parentAnchorWorld);

        glm::quat bindRel = glm::normalize(
            glm::inverse(parent.body.orientation) * child.body.orientation);
        if (bindRel.w < 0.0f) bindRel = -bindRel;
        child.bindRelativeRotation = bindRel;
    }

    // Collect non-part skeleton ancestors above the torso (e.g. plrOrigin) so
    // they can be neutralized while ragdoll owns the model root.
    if (b.torsoIndex >= 0) {
        int anc = player.geometry().perfectPoseSkeleton.nodes[b.parts[b.torsoIndex].nodeIndex].parent;
        int guard = 0;
        while (anc >= 0 && anc < (int)player.geometry().perfectPoseSkeleton.nodes.size() && guard++ < 64) {
            if (nodeToPart.find(anc) != nodeToPart.end()) break;
            b.rootAncestorNodes.push_back(anc);
            anc = player.geometry().perfectPoseSkeleton.nodes[anc].parent;
        }
    }

    // Anchor the authoritative root in the torso bind frame.
    if (b.torsoIndex >= 0) {
        glm::mat4 torsoWorld = rigidWorld(b.parts[b.torsoIndex].body);
        b.rootOffsetLocal = glm::vec3(glm::inverse(torsoWorld) * glm::vec4(player.pos, 1.0f));
    }
}

// Re-derives capsule and attachment geometry from config while keeping the
// current body poses and velocities. Used for live ragdoll.json tuning.
void RagdollModeSystem::reinitPreservingState(Player& player, RagdollBody& b)
{
    struct Saved {
        glm::vec3 position;
        glm::quat orientation;
        glm::vec3 linearVelocity;
        glm::vec3 angularVelocity;
    };
    std::vector<std::pair<std::string, Saved>> saved;
    saved.reserve(b.parts.size());
    for (const auto& part : b.parts) {
        saved.push_back({part.name,
            {part.body.position, part.body.orientation,
             part.body.linearVelocity, part.body.angularVelocity}});
    }

    // Re-bind from the rest pose (not the live ragdoll pose) so meshLocal stays
    // the true body-to-mesh bind offset; the saved body poses below restore the
    // current ragdoll configuration on top of it.
    {
        const size_t n = std::min(player.geometry().perfectPoseSkeleton.nodes.size(),
                                  player.geometry().perfectPoseSkeleton.restLocalTransforms.size());
        for (size_t i = 0; i < n; ++i)
            player.geometry().perfectPoseSkeleton.nodes[i].localTransform =
                player.geometry().perfectPoseSkeleton.restLocalTransforms[i];
    }
    player.updateModelWorldTransforms();
    initParts(player, b, true);

    for (auto& part : b.parts) {
        for (const auto& s : saved) {
            if (s.first != part.name) continue;
            part.body.position = s.second.position;
            part.body.orientation = s.second.orientation;
            part.body.linearVelocity = s.second.linearVelocity;
            part.body.angularVelocity = s.second.angularVelocity;
            break;
        }
    }

    if (b.torsoIndex >= 0) {
        glm::mat4 torsoWorld = rigidWorld(b.parts[b.torsoIndex].body);
        b.rootOffsetLocal = glm::vec3(glm::inverse(torsoWorld) * glm::vec4(b.rootWorldPosition, 1.0f));
    }

    Debug::log(Debug::Category::Ragdoll,
        "[RAGDOLL MODE] Geometry re-initialized (config generation %llu, parts=%zu)\n",
        (unsigned long long)mAppliedConfigGeneration, b.parts.size());
}

void RagdollModeSystem::update(float dt, const World& world, Player& player,
                                const InputState& input, const Camera& camera)
{
    if (!mActive) return;
    RagdollBody& b = mAlive;

    // A live ragdoll is simulated outside the movement kernel, so advance the
    // player's movement tick here. Player::updateModelWorldTransforms() captures
    // previousWorldTransform only when this tick changes; without the increment
    // render interpolation keeps blending from a stale pre-ragdoll pose and the
    // local body visibly steps/jitters between fixed ticks.
    ++player.movementSimulationTick;

    const auto& cfg = RagdollModeConfig::instance().data();

    // Live tuning: apply capsule/attachment geometry changes immediately while
    // preserving the current pose and momentum.
    if (cfg.generation != mAppliedConfigGeneration) {
        mAppliedConfigGeneration = cfg.generation;
        if (!b.parts.empty())
            reinitPreservingState(player, b);
    }

    b.activationTime += dt;

    if (cfg.headMode == "mouse_aim" && b.headIndex >= 0 &&
        b.headIndex < (int)b.parts.size() && b.torsoIndex >= 0 &&
        b.torsoIndex < (int)b.parts.size()) {
        dampHeadMovementInfluence(
            b.parts[b.headIndex].body,
            b.parts[b.torsoIndex].body.linearVelocity,
            cfg.headMovementInfluence, dt);
    }

    // Step 1: Inputs and physical controls (head aim, arm extension, grabs).
    applyControls(dt, input, camera, b);
    processGrab(input, camera, world, b);
    processExtend(input, camera, dt, b);

    // Step 2: Integrate gravity and motion for every body part.
    glm::vec3 gravity(0.0f, 0.0f, -GRAVITY * cfg.gravityScale);
    for (auto& part : b.parts)
        integrate(part.body, gravity, dt);

    // Step 3: Joints (velocity + position), angular limits, and cone limits.
    solveJoints(cfg.solverIterations, true, b);

    // Step 4: Grab constraints (velocity + position).
    solveGrabs(cfg.solverIterations, b);

    // Step 5: World collision (swept, substepped).
    if (cfg.worldCollision) {
        for (auto& part : b.parts)
            collideWithWorld(part.body, world, dt);
    }

    // Step 6: One self-collision pre-pass before the joints.
    if (cfg.selfCollision)
        selfCollision(b);

    // Step 7: Re-converge constraints after collision so links stay rigid.
    solveJoints(cfg.solverIterations / 2, true, b);
    solveGrabs(cfg.solverIterations / 2, b);

    // Step 7b: Self collision again so the joint pass cannot re-penetrate parts.
    if (cfg.selfCollision) {
        for (int i = 0; i < cfg.selfCollisionIterations; ++i) selfCollision(b);
    }

    // Step 8: Final overlap cleanup so constraints cannot leave a part buried.
    if (cfg.worldCollision) {
        for (auto& part : b.parts)
            depenetrateWorld(part.body, world, 2);
    }

    // Step 8b: Natural stop. A part below the configured speed is treated as
    // at rest for this tick so limbs settle instead of jittering.
    for (auto& part : b.parts) {
        if (part.body.stopLinearSpeed > 0.0f &&
            glm::length(part.body.linearVelocity) < part.body.stopLinearSpeed)
            part.body.linearVelocity = glm::vec3(0.0f);
        if (part.body.stopAngularSpeed > 0.0f &&
            glm::length(part.body.angularVelocity) < part.body.stopAngularSpeed)
            part.body.angularVelocity = glm::vec3(0.0f);
    }

    // Step 8c: Final strict angular limits so no later pass overrides them.
    solveRotationLimits(1.0f, b);

    // Step 9: Write the authoritative root and skeleton transforms.
    syncToPlayer(player, b);
    player.updateModelWorldTransforms();

    cacheReplicatedPose(player, b, RAGDOLL_NET_RAGDOLL,
                        (uint32_t)player.movementSimulationTick);

    if (StructuredLogger::instance().shouldLog(StructuredCategory::Ragdoll, StructuredLevel::Trace)) {
        float totalKE = 0.0f;
        for (const auto& part : b.parts) {
            float spd = glm::length(part.body.linearVelocity);
            totalKE += 0.5f * part.body.mass * spd * spd;
        }
        char msg[1024];
        snprintf(msg, sizeof(msg),
            "[RAGDOLLDEBUG] RAGDOLL_TICK player=%s time=%.3f grounded=%d "
            "yaw=%.3f tick=%u grab_left=%d grab_right=%d kinetic_energy=%.3f parts=%zu",
            player.username.c_str(), b.activationTime,
            (int)player.ground.onGround, player.yaw,
            (uint32_t)player.movementSimulationTick,
            (int)b.leftGrab.active, (int)b.rightGrab.active, totalKE, b.parts.size());
        StructuredLogger::Entry e;
        e.category = StructuredCategory::Ragdoll;
        e.level = StructuredLevel::Trace;
        e.eventId = "RAGDOLL_TICK";
        e.correlationId = player.username;
        e.reason = "Ragdoll mode tick";
        e.sourceFile = __FILE__;
        e.sourceLine = __LINE__;
        e.functionName = __FUNCTION__;
        e.tick = (uint32_t)player.movementSimulationTick;
        e.message = msg;
        StructuredLogger::instance().write(e);
    }
}

void RagdollModeSystem::applyControls(float dt, const InputState& input, const Camera& camera, RagdollBody& b)
{
    (void)input;
    const auto& cfg = RagdollModeConfig::instance().data();

    // Physically rotate a body toward the camera look direction. No orientation
    // is assigned directly; the controller sets angular velocity only. The
    // damping model is selected in config: "look" is the historical velocity
    // blend, "physical" is the PD torque model.
    auto aimAtCamera = [&](RagdollModePart& part, float strength, float maxSpeed,
                           float weight) {
        RigidBody& body = part.body;

        const bool headAim = part.name == "head";
        const glm::vec3 aimForward = part.name == "head"
            ? camera.lookWishFront : camera.front;
        const glm::vec3 upHint = headAim ? camera.lookWishUp
                                         : glm::vec3(0.0f, 0.0f, 1.0f);
        glm::quat target = aimLookRotation(aimForward, upHint) * part.aimOffset;

        if (cfg.physicalAim.damping == PhysicalAimDamping::Physical) {
            const glm::vec3 torque = computeAimTorque(
                body.orientation, target, body.angularVelocity, cfg.physicalAim, weight);
            body.angularVelocity += torque * dt;
            const float spd = glm::length(body.angularVelocity);
            if (spd > maxSpeed && spd > 0.0f)
                body.angularVelocity *= maxSpeed / spd;
            return;
        }

        glm::quat diff = glm::normalize(target * glm::inverse(body.orientation));
        float w = glm::clamp(diff.w, -1.0f, 1.0f);
        float angle = 2.0f * std::acos(std::fabs(w));
        float s = std::sqrt(std::max(0.0f, 1.0f - w * w));
        glm::vec3 axis = (s > 1e-4f) ? glm::vec3(diff.x, diff.y, diff.z) / s
                                     : glm::vec3(0.0f, 0.0f, 1.0f);
        if (w < 0.0f) axis = -axis;

        float desiredSpeed = glm::clamp(angle * strength, -maxSpeed, maxSpeed);
        glm::vec3 desiredVel = axis * desiredSpeed;
        float blend = glm::clamp(dt * cfg.lookDamping, 0.0f, 1.0f);
        body.angularVelocity += (desiredVel - body.angularVelocity) * blend;

        float spd = glm::length(body.angularVelocity);
        if (spd > maxSpeed)
            body.angularVelocity *= maxSpeed / spd;
    };

    if (cfg.headMode == "mouse_aim" &&
        b.headIndex >= 0 && b.headIndex < (int)b.parts.size())
        aimAtCamera(b.parts[b.headIndex], cfg.headRotationStrength,
                    cfg.headRotationSpeed, cfg.physicalAim.headWeight);

    // The torso strongly wishes to face where the camera looks, so the body
    // reads clearly in third person. Strength and max speed are tunable.
    if (b.torsoIndex >= 0 && b.torsoIndex < (int)b.parts.size())
        aimAtCamera(b.parts[b.torsoIndex], cfg.torsoLookSpring,
                    cfg.torsoMaxAngularStep, cfg.physicalAim.torsoWeight);
}

static glm::vec3 quatToRotationVector(const glm::quat& q)
{
    glm::quat n = glm::normalize(q);
    float w = glm::clamp(n.w, -1.0f, 1.0f);
    float angle = 2.0f * std::acos(w);
    float s = std::sqrt(std::max(0.0f, 1.0f - w * w));
    if (s < 1e-5f) return glm::vec3(0.0f);
    glm::vec3 axis(n.x, n.y, n.z);
    axis /= s;
    if (angle > 3.14159265f) angle -= 2.0f * 3.14159265f;
    return axis * angle;
}

void RagdollModeSystem::solveJoints(int iterations, bool positionPass, RagdollBody& b)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    for (int iter = 0; iter < iterations; ++iter) {
        for (int pi = 0; pi < (int)b.parts.size(); ++pi) {
            RagdollModePart& part = b.parts[pi];
            if (part.parentIndex < 0) continue;
            if (part.parentIndex >= (int)b.parts.size()) continue;

            RigidBody& child = part.body;
            RigidBody& parent = b.parts[part.parentIndex].body;

            glm::vec3 parentAnchor = parent.position
                + parent.orientation * part.parentLocalAnchor;
            glm::vec3 childAnchor = child.position
                + child.orientation * part.childLocalAnchor;

            const float beta = glm::clamp(cfg.jointPositionBeta, 0.0f, 1.0f);

            // Arms may stretch only while reaching (extending) and not holding a
            // grab. While grabbing the shoulder stays rigid so the pinned hand
            // pivots the arm at the shoulder instead of letting it float/spin
            // about its center. Otherwise the joint is rigid too.
            float stretch = 0.0f;
            if (b.armRagdollActive && pi == b.rightArmIndex) {
                stretch = b.rightArmExtending ? part.maxStretch : 0.0f;
            } else if (part.maxStretch > 0.0f) {
                const bool isLeft = (pi == b.leftArmIndex);
                const bool isRight = (pi == b.rightArmIndex);
                const bool grabbing = (isLeft && b.leftGrab.active) || (isRight && b.rightGrab.active);
                const bool extending = (isLeft && b.leftArmExtending) ||
                    (isRight && (b.rightArmExtending ||
                                 b.rightArmPointingBlend > 1e-3f));
                if (extending && !grabbing)
                    stretch = (isRight && b.rightArmPointingBlend > 1e-3f)
                        ? glm::mix(part.maxStretch,
                                   std::max(part.maxStretch,
                                            cfg.physicalAim.rightArmPointingMaxStretch),
                                   glm::clamp(b.rightArmPointingBlend, 0.0f, 1.0f))
                        : part.maxStretch;
            }

            if (stretch > 0.0f) {
                // Anchors coincide at bind, so the allowed separation is the
                // stretch amount itself (base 0), not restLength.
                solvePointJointMaxDistanceVelocity(parent, parentAnchor, child, childAnchor, stretch);
                if (positionPass)
                    solvePointJointMaxDistance(parent, parentAnchor, child, childAnchor, stretch, beta);
            } else {
                solvePointJointVelocity(parent, parentAnchor, child, childAnchor);
                if (positionPass)
                    solvePointJointPosition(parent, parentAnchor, child, childAnchor, beta);
            }
        }

        if (positionPass)
            solveRotationLimits(-1.0f, b);
    }
}

void RagdollModeSystem::solveRotationLimits(float betaOverride, RagdollBody& b)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    const float kBeta = (betaOverride >= 0.0f)
        ? glm::clamp(betaOverride, 0.0f, 1.0f)
        : glm::clamp(cfg.limitPositionBeta, 0.0f, 1.0f);

    for (int pi = 0; pi < (int)b.parts.size(); ++pi) {
        RagdollModePart& part = b.parts[pi];
        if (!part.hasRotationLimits) continue;
        if (part.parentIndex < 0 || part.parentIndex >= (int)b.parts.size()) continue;

        // An actively extending arm must be free to point along camera-forward.
        if ((pi == b.leftArmIndex && b.leftArmExtending) ||
            (pi == b.rightArmIndex && (b.rightArmExtending ||
                                       b.rightArmPointingBlend > 1e-3f)))
            continue;

        RigidBody& child = part.body;
        RigidBody& parent = b.parts[part.parentIndex].body;

        glm::quat currentRelative = glm::normalize(
            glm::inverse(parent.orientation) * child.orientation);
        glm::quat delta = glm::normalize(
            currentRelative * glm::inverse(part.bindRelativeRotation));

        glm::vec3 rv = quatToRotationVector(delta);
        glm::vec3 clamped(
            glm::clamp(rv.x, part.rotMinDeg.x, part.rotMaxDeg.x),
            glm::clamp(rv.y, part.rotMinDeg.y, part.rotMaxDeg.y),
            glm::clamp(rv.z, part.rotMinDeg.z, part.rotMaxDeg.z));

        glm::vec3 rejected = rv - clamped;
        if (glm::length(rejected) < 1e-6f) continue;

        float invA = child.staticBody ? 0.0f : child.invInertia;
        float invB = parent.staticBody ? 0.0f : parent.invInertia;
        float total = invA + invB;
        if (total < 1e-8f) continue;

        glm::vec3 worldCorrection = parent.orientation * (-rejected);
        if (!child.staticBody)
            rotateBody(child,  worldCorrection * (kBeta * invA / total));
        if (!parent.staticBody)
            rotateBody(parent, -worldCorrection * (kBeta * invB / total));
    }
}

void RagdollModeSystem::solveGrabs(int iterations, RagdollBody& b)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    float beta = glm::clamp(0.9f - cfg.grabCompliance * 20.0f, 0.1f, 0.95f);

    auto solve = [&](RagdollGrabState& grab) {
        if (!grab.active || grab.partIndex < 0
            || grab.partIndex >= (int)b.parts.size()) return;
        RigidBody& body = b.parts[grab.partIndex].body;
        for (int i = 0; i < iterations; ++i) {
            glm::vec3 hand = body.position + body.orientation * grab.handLocalAnchor;
            // Cancel the anchor velocity first so gravity cannot accumulate,
            // then project the position so the grip stays effectively rigid.
            solvePointToWorldVelocity(body, hand);
            solvePointToWorld(body, hand, grab.grabPoint, beta);
        }
    };

    solve(b.leftGrab);
    solve(b.rightGrab);
}

void RagdollModeSystem::processGrab(const InputState& input, const Camera& camera, const World& world, RagdollBody& b)
{
    const auto& cfg = RagdollModeConfig::instance().data();

    auto tryGrab = [&](RagdollGrabState& grab, int armIndex) {
        if (armIndex < 0 || armIndex >= (int)b.parts.size()) return;
        RagdollModePart& arm = b.parts[armIndex];
        glm::vec3 handWorld = partHandWorld(arm);
        glm::vec3 rayDir = glm::normalize(camera.front);
        glm::vec3 hitPoint, hitNormal;
        if (!raycastWorld(world, handWorld, rayDir, cfg.grabReach, cfg.grabRadius,
                          hitPoint, hitNormal))
            return;

        // Only grab within the grace radius of the hand, otherwise the hand
        // would teleport to a distant point and yank the body into geometry.
        float dist = glm::length(hitPoint - handWorld);
        if (dist > cfg.grabGraceDistance + arm.body.capsuleRadius)
            return;

        grab.active = true;
        grab.grabPoint = hitPoint;
        grab.grabNormal = hitNormal;
        grab.handPosition = handWorld;
        grab.handLocalAnchor = glm::inverse(arm.body.orientation)
            * (handWorld - arm.body.position);
        grab.partIndex = armIndex;
    };

    bool leftHeld = input.grabLeftHeld;
    if (leftHeld && !b.leftGrab.active)
        tryGrab(b.leftGrab, b.leftArmIndex);
    else if (!leftHeld)
        b.leftGrab.active = false;
    b.leftGrab.wasActive = b.leftGrab.active;

    bool rightHeld = input.grabRightHeld;
    if (rightHeld && !b.rightGrab.active)
        tryGrab(b.rightGrab, b.rightArmIndex);
    else if (!rightHeld)
        b.rightGrab.active = false;
    b.rightGrab.wasActive = b.rightGrab.active;
}

void RagdollModeSystem::processExtend(const InputState& input, const Camera& camera, float dt, RagdollBody& b)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    glm::vec3 targetDir = glm::normalize(camera.front);

    b.leftArmExtending = input.extendLeftMouse && b.leftArmIndex >= 0;
    b.rightArmExtending = input.extendRightMouse && b.rightArmIndex >= 0;

    ArmExtendTuning tuning;
    tuning.strength = cfg.armExtendStrength;
    tuning.maxSpeed = cfg.armExtendMaxSpeed;
    tuning.stretchForce = cfg.armStretchForce;
    tuning.bodyPull = cfg.armBodyPull;
    tuning.blendRate = 12.0f;

    if (b.leftArmExtending) extendArm(b, b.leftArmIndex, targetDir, tuning, dt);
    if (b.rightArmExtending) extendArm(b, b.rightArmIndex, targetDir, tuning, dt);
}

void RagdollModeSystem::extendArm(RagdollBody& b, int armIndex,
                                  const glm::vec3& targetDir,
                                  const ArmExtendTuning& tuning, float dt)
{
    if (armIndex < 0 || armIndex >= (int)b.parts.size()) return;
    if (glm::length(targetDir) < 1e-5f) return;
    if (tuning.strength <= 0.0f || tuning.maxSpeed <= 0.0f) return;

    RagdollModePart& part = b.parts[armIndex];
    RigidBody& arm = part.body;

    const glm::vec3 dir = glm::normalize(targetDir);
    glm::vec3 shoulder = arm.position + arm.orientation * part.childLocalAnchor;
    glm::vec3 hand = partHandWorld(part);
    glm::vec3 current = hand - shoulder;
    float currentLen = glm::length(current);
    if (currentLen < 1e-5f) return;
    current /= currentLen;

    float dotp = glm::clamp(glm::dot(current, dir), -1.0f, 1.0f);
    glm::vec3 axis = glm::cross(current, dir);
    float axisLen = glm::length(axis);
    if (axisLen < 1e-5f) return;
    axis /= axisLen;

    float angle = std::acos(dotp);
    float desiredSpeed = glm::clamp(angle * tuning.strength,
                                    -tuning.maxSpeed, tuning.maxSpeed);
    float currentSpeed = glm::dot(arm.angularVelocity, axis);
    float blend = glm::clamp(dt * tuning.blendRate, 0.0f, 1.0f);
    if (tuning.speedFalloffRef > 0.0f) {
        const float speed = glm::length(arm.angularVelocity);
        blend /= 1.0f + speed / tuning.speedFalloffRef;
    }
    arm.angularVelocity += axis * ((desiredSpeed - currentSpeed) * blend);

    // Reach: push the arm away from the shoulder until it hits max stretch.
    // The one-sided shoulder joint lets it telescope, so this does not drag
    // the body until the arm is fully extended (and only then, if body_pull
    // is enabled, or when the hand is grabbing the world).
    if (!tuning.allowStretch) return;
    if (part.parentIndex >= 0 && part.parentIndex < (int)b.parts.size()) {
        const RigidBody& parent = b.parts[part.parentIndex].body;
        glm::vec3 parentAnchor = parent.position
            + parent.orientation * part.parentLocalAnchor;
        float sep = glm::length(shoulder - parentAnchor);
        float maxSep = part.restLength + part.maxStretch;
        if (sep < maxSep) {
            arm.linearVelocity += dir * (tuning.stretchForce * dt
                                         / std::max(arm.mass, 0.001f));
        } else if (tuning.bodyPull > 0.0f && b.torsoIndex >= 0) {
            RigidBody& torso = b.parts[b.torsoIndex].body;
            torso.linearVelocity += dir * (tuning.bodyPull * dt
                                           / std::max(torso.mass, 0.001f));
        }
    }
}

void RagdollModeSystem::selfCollision(RagdollBody& b)
{
    for (int i = 0; i < (int)b.parts.size(); ++i) {
        for (int j = i + 1; j < (int)b.parts.size(); ++j) {
            // Directly-jointed parts overlap at their shared joint by design, so
            // they collide everywhere except a small sphere around that joint.
            const bool connected = (b.parts[i].parentIndex == j || b.parts[j].parentIndex == i);
            glm::vec3 excludePoint(0.0f);
            float excludeRadius = 0.0f;
            if (connected) {
                int childIdx = (b.parts[i].parentIndex == j) ? i : j;
                int parentIdx = b.parts[childIdx].parentIndex;
                if (parentIdx < 0 || parentIdx >= (int)b.parts.size()) continue;
                const RagdollModePart& c = b.parts[childIdx];
                const RigidBody& p = b.parts[parentIdx].body;
                excludePoint = p.position + p.orientation * c.parentLocalAnchor;
                excludeRadius = c.body.capsuleRadius + p.capsuleRadius;
            }
            const auto& cfg = RagdollModeConfig::instance().data();
            collideBodies(b.parts[i].body, b.parts[j].body, excludePoint, excludeRadius,
                          cfg.selfCollisionBeta, cfg.selfCollisionSkin,
                          cfg.selfCollisionMaxCorrection);
        }
    }
}

void RagdollModeSystem::syncToPlayer(Player& player, RagdollBody& b)
{
    if (b.torsoIndex < 0 || b.torsoIndex >= (int)b.parts.size()) return;

    const RigidBody& torso = b.parts[b.torsoIndex].body;
    glm::mat4 torsoWorld = rigidWorld(torso);

    // The authoritative player root stays anchored to a fixed point in the
    // torso frame, so it rotates with the body and does not drift on toggles.
    b.torsoPosition = torso.position;
    player.pos = glm::vec3(torsoWorld * glm::vec4(b.rootOffsetLocal, 1.0f));
    b.rootWorldPosition = player.pos;
    player.vel = torso.linearVelocity;
    player.modelRootRotationActive = true;
    player.modelRootRotation = torso.orientation;

    glm::mat4 rootWorld = glm::translate(glm::mat4(1.0f), player.pos)
                        * glm::mat4_cast(torso.orientation);

    // Neutralize non-part ancestors so the torso frame is the model root.
    for (int anc : b.rootAncestorNodes)
        player.geometry().perfectPoseSkeleton.nodes[anc].localTransform = glm::mat4(1.0f);

    const float smoothing = RagdollModeConfig::instance().data().bodySmoothing;
    const float smoothAlpha = (smoothing <= 0.0f)
        ? 1.0f
        : glm::clamp(1.0f - smoothing, 0.02f, 1.0f);

    for (int i = 0; i < (int)b.parts.size(); ++i) {
        RagdollModePart& part = b.parts[i];
        if (part.nodeIndex < 0
            || part.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size())
            continue;

        // Render-only smoothing: blend the transform used for the mesh toward
        // the physics transform. Physics and gameplay keep the raw body state.
        if (!part.renderSmoothed) {
            part.renderPosition = part.body.position;
            part.renderOrientation = part.body.orientation;
            part.renderSmoothed = true;
        } else {
            part.renderPosition += (part.body.position - part.renderPosition) * smoothAlpha;
            part.renderOrientation = glm::normalize(
                glm::slerp(part.renderOrientation, part.body.orientation, smoothAlpha));
        }

        glm::mat4 childWorld = visualPartWorld(
            part, part.renderPosition, part.renderOrientation);
        glm::mat4 parentWorld = rootWorld;
        if (part.skeletonParentPart >= 0 && part.skeletonParentPart < (int)b.parts.size()) {
            const RagdollModePart& parent = b.parts[part.skeletonParentPart];
            parentWorld = visualPartWorld(
                parent, parent.renderPosition, parent.renderOrientation);
        }

        player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform =
            glm::inverse(parentWorld) * childWorld;
    }

    // Symmetry check: the model's left/right legs are identical, so any
    // left-only axis problem shows up here as a body-vs-node mismatch or a
    // non-mirrored frame. Low volume, one line per second.
    if (b.leftLegIndex >= 0 && b.rightLegIndex >= 0) {
        const RagdollModePart& L = b.parts[b.leftLegIndex];
        const RagdollModePart& R = b.parts[b.rightLegIndex];
        glm::vec3 nodeL(0.0f), nodeR(0.0f);
        if (L.nodeIndex >= 0 && L.nodeIndex < (int)player.geometry().perfectPoseSkeleton.nodes.size())
            nodeL = glm::vec3(player.geometry().perfectPoseSkeleton.nodes[L.nodeIndex].worldTransform[3]);
        if (R.nodeIndex >= 0 && R.nodeIndex < (int)player.geometry().perfectPoseSkeleton.nodes.size())
            nodeR = glm::vec3(player.geometry().perfectPoseSkeleton.nodes[R.nodeIndex].worldTransform[3]);
        Debug::logThrottled(Debug::Category::Ragdoll, "ragdoll_leg_sym", 1.0f,
            "[RAGDOLL SYM] L body=(%.3f %.3f %.3f) node=(%.3f %.3f %.3f) q=(%.3f %.3f %.3f %.3f) | "
            "R body=(%.3f %.3f %.3f) node=(%.3f %.3f %.3f) q=(%.3f %.3f %.3f %.3f)\n",
            L.body.position.x, L.body.position.y, L.body.position.z,
            nodeL.x, nodeL.y, nodeL.z,
            L.body.orientation.w, L.body.orientation.x, L.body.orientation.y, L.body.orientation.z,
            R.body.position.x, R.body.position.y, R.body.position.z,
            nodeR.x, nodeR.y, nodeR.z,
            R.body.orientation.w, R.body.orientation.x, R.body.orientation.y, R.body.orientation.z);
    }
}

glm::vec3 RagdollModeSystem::getHeadPosition() const
{
    const RagdollBody& b = mAlive;
    if (b.headIndex >= 0 && b.headIndex < (int)b.parts.size())
        return b.parts[b.headIndex].body.position;
    return b.torsoPosition + glm::vec3(0, 0, 1.15f);
}

glm::mat4 RagdollModeSystem::getHeadTransform() const
{
    const RagdollBody& b = mActive ? mAlive : mAim;
    if (b.headIndex >= 0 && b.headIndex < (int)b.parts.size()) {
        const RigidBody& head = b.parts[b.headIndex].body;
        return glm::translate(glm::mat4(1.0f), head.position)
             * glm::mat4_cast(head.orientation);
    }
    return glm::translate(glm::mat4(1.0f), b.torsoPosition + glm::vec3(0, 0, 1.15f));
}

glm::vec3 RagdollModeSystem::computeCameraPosition(float dt)
{
    RagdollBody& b = mAlive;
    const auto& cfg = RagdollModeConfig::instance().data();
    glm::vec3 headPos = getHeadPosition();

    if (!mCameraSmoothInit) {
        mCameraSmoothPos = headPos;
        mCameraSmoothInit = true;
        return mCameraSmoothPos;
    }

    if (cfg.cameraSmoothFactor <= 0.001f) {
        mCameraSmoothPos = headPos;
    } else {
        float smoothTime = cfg.cameraSmoothFactor * 0.08f;
        float alpha = dt / (dt + smoothTime);
        alpha = glm::clamp(alpha, 0.0f, 1.0f);
        mCameraSmoothPos += (headPos - mCameraSmoothPos) * alpha;
    }
    return mCameraSmoothPos;
}

void RagdollModeSystem::render(const Camera& camera) const
{
    if (!mActive) return;
    const RagdollBody& b = mAlive;

    const auto& rcfg = RagdollModeConfig::instance().data();
    if (!rcfg.debugHitboxesVisible) return;

    const bool showAttach = rcfg.attachmentsVisible || DebugConfig::DEBUG_RAGDOLL;

    if (showAttach) {
        DebugVis::drawWeaponWireSphere(camera, b.rootWorldPosition, 0.07f, glm::vec4(1, 1, 1, 1));
        DebugVis::drawWorldLabel(b.rootWorldPosition + glm::vec3(0, 0, 0.12f), "plrOrigin", glm::vec4(1, 1, 1, 1));
        DebugVis::drawWeaponLine(camera, b.torsoPosition, b.rootWorldPosition, glm::vec4(1, 1, 1, 0.5f));
    }

    for (size_t i = 0; i < b.parts.size(); ++i) {
        const auto& part = b.parts[i];

        float alpha = 0.9f;
        const auto& capsules = RagdollModeConfig::instance().data().capsules;
        auto capCfg = capsules.find(part.name);
        if (capCfg != capsules.end()) alpha = glm::clamp(capCfg->second.alpha, 0.0f, 1.0f);

        glm::vec4 color(0.2f, 0.8f, 1.0f, alpha);
        if (part.name == "head") color = glm::vec4(1.0f, 0.3f, 0.3f, alpha);
        else if (part.name == "torso") color = glm::vec4(0.2f, 0.8f, 1.0f, alpha);
        else if (part.name == "leftArm") color = glm::vec4(0.3f, 1.0f, 0.3f, alpha);
        else if (part.name == "rightArm") color = glm::vec4(0.3f, 0.3f, 1.0f, alpha);
        else if (part.name == "leftLeg") color = glm::vec4(1.0f, 1.0f, 0.3f, alpha);
        else if (part.name == "rightLeg") color = glm::vec4(1.0f, 0.3f, 1.0f, alpha);

        Capsule cap = capsuleOf(part.body);
        DebugVis::drawWeaponCapsuleWire(camera, cap, color);

        if (part.parentIndex >= 0) {
            const RigidBody& parent = b.parts[part.parentIndex].body;
            glm::vec3 parentAttach = parent.position
                + parent.orientation * part.parentLocalAnchor;
            glm::vec3 childAttach = part.body.position
                + part.body.orientation * part.childLocalAnchor;

            DebugVis::drawWeaponLine(camera, parentAttach, childAttach,
                glm::vec4(1.0f, 1.0f, 0.0f, 0.85f));

            if (showAttach) {
                DebugVis::drawWeaponWireSphere(camera, parentAttach, 0.05f, glm::vec4(0, 1, 1, 1));
                DebugVis::drawWeaponWireSphere(camera, childAttach, 0.05f, glm::vec4(1, 0, 1, 1));
                DebugVis::drawWeaponLine(camera, parentAttach, b.rootWorldPosition,
                    glm::vec4(1.0f, 0.5f, 0.0f, 0.55f));
                DebugVis::drawWeaponLine(camera, childAttach, part.body.position,
                    glm::vec4(0.6f, 0.6f, 0.6f, 0.6f));

                // Body frame axes (X red, Y green, Z blue).
                glm::mat4 bodyM = rigidWorld(part.body);
                const float ax = 0.18f;
                DebugVis::drawWeaponLine(camera, part.body.position,
                    part.body.position + glm::vec3(bodyM[0]) * ax, glm::vec4(1, 0.1f, 0.1f, 0.9f));
                DebugVis::drawWeaponLine(camera, part.body.position,
                    part.body.position + glm::vec3(bodyM[1]) * ax, glm::vec4(0.1f, 1, 0.1f, 0.9f));
                DebugVis::drawWeaponLine(camera, part.body.position,
                    part.body.position + glm::vec3(bodyM[2]) * ax, glm::vec4(0.1f, 0.4f, 1, 0.9f));

                char lbl[96];
                snprintf(lbl, sizeof(lbl), "%s attach", part.name.c_str());
                DebugVis::drawWorldLabel(childAttach + glm::vec3(0, 0, 0.08f), lbl,
                    glm::vec4(1, 0, 1, 1));
            }
        }

        if (b.leftGrab.active && b.leftGrab.partIndex == (int)i) {
            DebugVis::drawWeaponWireSphere(camera, b.leftGrab.grabPoint, 0.1f,
                glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
            DebugVis::drawWeaponLine(camera, part.body.position, b.leftGrab.grabPoint,
                glm::vec4(0.0f, 1.0f, 0.0f, 0.9f));
        }
        if (b.rightGrab.active && b.rightGrab.partIndex == (int)i) {
            DebugVis::drawWeaponWireSphere(camera, b.rightGrab.grabPoint, 0.1f,
                glm::vec4(0.0f, 0.0f, 1.0f, 1.0f));
            DebugVis::drawWeaponLine(camera, part.body.position, b.rightGrab.grabPoint,
                glm::vec4(0.0f, 0.0f, 1.0f, 0.9f));
        }

        if (DebugConfig::DEBUG_RAGDOLL) {
            char label[128];
            snprintf(label, sizeof(label), "%s", part.name.c_str());
            DebugVis::drawWorldLabel(part.body.position + glm::vec3(0, 0, 0.3f),
                label, color);
        }
    }
}

// ============================================================================
// Corpse ragdolls
//
// A corpse is a cloned Player body driven by the same RigidBody solver as the
// alive ragdoll, but with no input, grabs, or look motors. This is the death
// presentation for players and NPCs (they share the Player body type). It is
// simulated client-side now; the spawn parameters are shaped so the server can
// own and broadcast the same event later.
// ============================================================================

void RagdollModeSystem::spawnCorpse(const Player& victim,
                                    const glm::vec3& deathImpulse,
                                    const std::string& actorId,
                                    uint32_t ownerId)
{
    const auto& cfg = RagdollModeConfig::instance().data();
    const uint32_t tick = static_cast<uint32_t>(victim.movementSimulationTick);
    const std::string corpseId = actorId.empty() ? victim.username : actorId;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Ragdoll, StructuredLevel::Important,
        "ragdoll.corpse.spawn.attempt", corpseId, "corpse spawn attempted", tick,
        { {"actor_id", corpseId}, {"owner_id", ownerId},
          {"username", victim.username}, {"match_team", victim.matchTeam},
          {"position", {victim.pos.x, victim.pos.y, victim.pos.z}},
          {"health", victim.currentHp}, {"ragdoll_enabled", cfg.enabled},
          {"death_enabled", RagdollDeathConfig::instance().enabled()},
          {"physical_part_count", victim.geometry().physicalBody.parts.size()},
          {"physical_mesh_count", victim.geometry().physicalBody.partMeshes.size()} },
        __FILE__, __LINE__, __FUNCTION__);

    auto reject = [&](const char* reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "ragdoll.corpse.spawn.rejected", corpseId, reason, tick,
            { {"actor_id", corpseId}, {"reason", reason},
              {"username", victim.username}, {"match_team", victim.matchTeam},
              {"ragdoll_enabled", cfg.enabled},
              {"death_enabled", RagdollDeathConfig::instance().enabled()},
              {"physical_part_count", victim.geometry().physicalBody.parts.size()},
              {"physical_mesh_count", victim.geometry().physicalBody.partMeshes.size()} },
            __FILE__, __LINE__, __FUNCTION__);
    };
    if (!cfg.enabled) { reject("ragdoll_config_disabled"); return; }
    if (!RagdollDeathConfig::instance().enabled()) { reject("death_config_disabled"); return; }
    if (victim.geometry().physicalBody.parts.empty()) { reject("missing_physical_parts"); return; }
    if (victim.geometry().physicalBody.partMeshes.empty()) { reject("missing_part_meshes"); return; }

    RagdollCorpse corpse;
    corpse.actorId = corpseId;
    corpse.ownerId = ownerId;
    corpse.actor = victim;
    corpse.actor.dead = true;
    corpse.actor.netPredictedDead = false;
    corpse.actor.currentHp = 0;
    // Mark the clone as ragdoll-driven so the render path keeps the physics
    // pose instead of hiding the dead body or re-running procedural animation.
    corpse.actor.ragdollModeActive = true;
    corpse.actor.deathAnim = Player::DeathAnimState{};
    corpse.lifetime = std::max(1.0f, cfg.corpseLifetimeSeconds);
    corpse.age = 0.0f;
    corpse.fade = 0.0f;
    corpse.bloodTimer = 0.0f;
    corpse.bloodInit = false;

    // Build the physical parts from the victim's current (frozen) pose.
    initParts(victim, corpse.body, true);

    // Inherit the dying actor's momentum and add the killing-blow impulse.
    const glm::vec3 playerVel = victim.vel + victim.externalImpulse;
    const glm::vec3 impulse = deathImpulse * cfg.corpseDeathImpulseMultiplier;
    for (auto& part : corpse.body.parts) {
        part.body.linearVelocity =
            playerVel * cfg.corpseSpawnVelocityMultiplier +
            impulse / std::max(part.body.mass, 0.001f);
        part.body.angularVelocity += glm::vec3(
            ((float)(std::rand() % 2001) / 1000.0f - 1.0f) * 2.0f,
            ((float)(std::rand() % 2001) / 1000.0f - 1.0f) * 2.0f,
            ((float)(std::rand() % 2001) / 1000.0f - 1.0f) * 2.0f);
    }

    // Write the initial skeleton so the clone renders at its physics pose.
    syncToPlayer(corpse.actor, corpse.body);

    // Death mist at the point of death (was the DeathGhost ellipsoid).
    const auto& deCfg = HitEffects::config().deathEllipsoid;
    if (deCfg.enabled) {
        glm::vec3 dir = glm::length(deathImpulse) > 0.001f
            ? glm::normalize(deathImpulse) : glm::vec3(0.0f, 0.0f, -1.0f);
        EffectPartSystem::instance().spawnDeathEllipsoid(
            victim.pos, dir, deCfg.length, deCfg.radius, deCfg.lifetime,
            victim.sizeScale);
    }

    // Juggernaut has up to 18 actors (16 fighters + 2 Juggernauts). Keep a
    // larger bounded pool so one full round can remain visible without
    // immediately evicting a fresh corpse while the owner is spectating.
    constexpr size_t kMaxCorpses = 64;
    while (mCorpses.size() >= kMaxCorpses) {
        const RagdollCorpse& evicted = mCorpses.front();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "ragdoll.corpse.evicted", evicted.actorId,
            "oldest corpse evicted at active corpse limit", 
            static_cast<uint32_t>(evicted.actor.movementSimulationTick),
            { {"actor_id", evicted.actorId},
              {"active_corpses_before", mCorpses.size()},
              {"max_corpses", kMaxCorpses},
              {"age_seconds", evicted.age},
              {"position", {evicted.actor.pos.x, evicted.actor.pos.y, evicted.actor.pos.z}} },
            __FILE__, __LINE__, __FUNCTION__);
        mCorpses.erase(mCorpses.begin());
    }

    mCorpses.push_back(std::move(corpse));

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Ragdoll, StructuredLevel::Important,
        "ragdoll.corpse.spawned", corpseId, "corpse inserted into active list", tick,
        { {"actor_id", corpseId}, {"owner_id", ownerId},
          {"username", victim.username}, {"match_team", victim.matchTeam},
          {"parts", mCorpses.back().body.parts.size()},
          {"active_corpses", mCorpses.size()},
          {"lifetime_seconds", cfg.corpseLifetimeSeconds},
          {"position", {victim.pos.x, victim.pos.y, victim.pos.z}} },
        __FILE__, __LINE__, __FUNCTION__);

    Debug::log(Debug::Category::Ragdoll,
        "[RAGDOLL CORPSE] spawned actor=%s id=%u parts=%zu lifetime=%.1fs\n",
        corpse.actorId.c_str(), corpse.ownerId,
        mCorpses.back().body.parts.size(), cfg.corpseLifetimeSeconds);
}

void RagdollModeSystem::stepBody(RagdollBody& b, const World& world, float dt)
{
    MIMITA_PERF_SCOPE("Ragdoll::StepBody");
    const auto& cfg = RagdollModeConfig::instance().data();

    glm::vec3 gravity(0.0f, 0.0f, -GRAVITY * cfg.gravityScale);
    for (auto& part : b.parts)
        integrate(part.body, gravity, dt);

    solveJoints(cfg.corpseSolverIterations, true, b);

    if (cfg.worldCollision) {
        MIMITA_PERF_SCOPE("Ragdoll::WorldCollision");
        for (auto& part : b.parts)
            collideWithWorld(part.body, world, dt);
    }

    if (cfg.selfCollision) {
        MIMITA_PERF_SCOPE("Ragdoll::SelfCollision");
        selfCollision(b);
    }

    solveJoints(cfg.corpseSolverIterations / 2, true, b);

    if (cfg.selfCollision) {
        MIMITA_PERF_SCOPE("Ragdoll::SelfCollision");
        for (int i = 0; i < cfg.corpseSelfCollisionIterations; ++i) selfCollision(b);
    }

    if (cfg.worldCollision && cfg.corpseWorldDepenetrationIterations > 0) {
        MIMITA_PERF_SCOPE("Ragdoll::WorldDepenetration");
        for (auto& part : b.parts)
            depenetrateWorld(part.body, world, cfg.corpseWorldDepenetrationIterations);
    }

    for (auto& part : b.parts) {
        if (part.body.stopLinearSpeed > 0.0f &&
            glm::length(part.body.linearVelocity) < part.body.stopLinearSpeed)
            part.body.linearVelocity = glm::vec3(0.0f);
        if (part.body.stopAngularSpeed > 0.0f &&
            glm::length(part.body.angularVelocity) < part.body.stopAngularSpeed)
            part.body.angularVelocity = glm::vec3(0.0f);
    }

    solveRotationLimits(1.0f, b);
}

void RagdollModeSystem::sprayCorpseBlood(RagdollCorpse& corpse, float dt)
{
    RagdollBody& b = corpse.body;
    if (b.parts.empty()) return;

    corpse.bloodTimer -= dt;
    if (corpse.bloodTimer > 0.0f) return;
    corpse.bloodTimer = std::max(0.02f,
        RagdollModeConfig::instance().data().corpseBloodIntervalSeconds);

    // Spray from the fastest-moving part (the body pouring blood as it flies
    // and tumbles). If everything has settled, bleed from the torso root once.
    int fastest = b.torsoIndex >= 0 ? b.torsoIndex : 0;
    float bestSpeed = 0.0f;
    for (int i = 0; i < (int)b.parts.size(); ++i) {
        const float s = glm::length(b.parts[i].body.linearVelocity);
        if (s > bestSpeed) { bestSpeed = s; fastest = i; }
    }

    const RagdollModePart& part = b.parts[fastest];
    const glm::vec3 pos = part.body.position;
    glm::vec3 dir = glm::length(part.body.linearVelocity) > 0.05f
        ? glm::normalize(part.body.linearVelocity)
        : glm::vec3(0.0f, 0.0f, -1.0f);

    const float damage = glm::clamp(bestSpeed * 6.0f, 5.0f, 80.0f);
    EffectPartSystem::instance().spawnBloodEffect(
        pos, dir, damage, corpse.actorId, corpse.actorId, 0.8f, -1.0f);
    ++corpse.bloodEffectCount;
}

void RagdollModeSystem::updateCorpses(float dt, const World& world,
                                      bool spectatorMode)
{
    if (mCorpses.empty()) return;
    const auto& cfg = RagdollModeConfig::instance().data();

    // Corpse physics is cosmetic and client-side. Bound how many corpses run
    // the full solver per tick so a busy match cannot turn render-frame
    // catch-up into a multi-tick corpse cost. Older corpses keep aging,
    // fading, and rendering from their last simulated pose.
    const size_t maxCorpseStepsPerTick =
        (size_t)std::max(cfg.corpseMaxStepsPerTick, 1);
    // Rotate the simulation window instead of always simulating the newest
    // corpses. With the old "newest N" window, a corpse older than the window
    // never ran the solver again and froze in mid-air until its lifetime
    // expired; measured live on 2026-12-14: 26 corpses, 0 settled, 24 removed by
    // lifetime_expired. A rotating window keeps the per-tick cost bounded while
    // giving every corpse solver time in turn.
    static size_t sCorpseStepCursor = 0;
    const size_t corpseCount = mCorpses.size();
    const size_t corpseStepCount =
        std::min(maxCorpseStepsPerTick, corpseCount);
    const size_t windowStart = corpseCount > 0
        ? (sCorpseStepCursor % corpseCount) : 0;
    size_t corpseIndex = 0;
    const bool ragdollTrace = StructuredLogger::instance().shouldLog(
        StructuredCategory::Ragdoll, StructuredLevel::Trace);

    sCorpseStepCursor = corpseCount > 0
        ? (windowStart + corpseStepCount) % corpseCount : 0;
    static std::unordered_map<std::string, std::uint64_t> sCorpseLastSimTick;
    if (sCorpseLastSimTick.size() > 256)
        sCorpseLastSimTick.clear();
    for (auto it = mCorpses.begin(); it != mCorpses.end();) {
        RagdollCorpse& corpse = *it;
        const bool simulateThisCorpse = corpseStepCount >= corpseCount ||
            ((corpseIndex + corpseCount - windowStart) % corpseCount) <
                corpseStepCount;
        corpse.age += dt;
        ++corpse.lifeTicks;
        ++corpse.updateCount;
        if (corpse.age >= corpse.lifetime) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Important,
                "ragdoll.corpse.removed", corpse.actorId,
                "corpse lifetime expired", static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId}, {"reason", "lifetime_expired"},
                  {"age_seconds", corpse.age}, {"active_corpses_before", mCorpses.size()} },
                __FILE__, __LINE__, __FUNCTION__);
            sCorpseLastSimTick.erase(corpse.actorId);
            it = mCorpses.erase(it);
            continue;
        }

        if (!corpse.firstUpdateLogged) {
            corpse.firstUpdateLogged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Important,
                "ragdoll.corpse.first_update", corpse.actorId,
                "corpse entered simulation", static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId}, {"age_seconds", corpse.age},
                  {"position", {corpse.actor.pos.x, corpse.actor.pos.y, corpse.actor.pos.z}} },
                __FILE__, __LINE__, __FUNCTION__);
        }

        // Once a corpse has genuinely settled, keep its final pose for rendering
        // and stop running the full joint/self-collision/world solver every tick.
        // A falling or sliding corpse stays above these thresholds and continues
        // to simulate normally.
        float maxLinear2 = 0.0f;
        float maxAngular2 = 0.0f;
        for (const RagdollModePart& part : corpse.body.parts) {
            maxLinear2 = std::max(maxLinear2,
                glm::dot(part.body.linearVelocity, part.body.linearVelocity));
            maxAngular2 = std::max(maxAngular2,
                glm::dot(part.body.angularVelocity, part.body.angularVelocity));
        }
        if (corpse.age > 0.75f && maxLinear2 < 0.0025f && maxAngular2 < 0.0025f) {
            if (++corpse.restTicks >= 30)
                corpse.sleeping = true;
        } else {
            corpse.restTicks = 0;
            corpse.sleeping = false;
        }
        if (corpse.sleeping) {
            if (!corpse.sleepLogged) {
                corpse.sleepLogged = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Ragdoll, StructuredLevel::Important,
                    "ragdoll.corpse.settled", corpse.actorId,
                    "corpse at rest; fixed-tick solver skipped until lifetime ends",
                    static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                    { {"actor_id", corpse.actorId}, {"age_seconds", corpse.age},
                      {"life_ticks", corpse.lifeTicks},
                      {"max_linear_speed", std::sqrt(maxLinear2)},
                      {"max_angular_speed", std::sqrt(maxAngular2)},
                      {"active_corpses", mCorpses.size()} },
                    __FILE__, __LINE__, __FUNCTION__);
            }
            ++corpseIndex;
            ++it;
            continue;
        }

        // A corpse that never runs the solver is the reported "ragdoll freeze".
        // Report starvation instead of letting it expire silently.
        {
            auto& lastSim = sCorpseLastSimTick[corpse.actorId];
            if (simulateThisCorpse) {
                lastSim = corpse.lifeTicks;
            } else if (lastSim != 0 && corpse.lifeTicks > lastSim + 120 &&
                       corpse.lifeTicks % 60 == 0) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Ragdoll, StructuredLevel::Important,
                    "ragdoll.corpse.starved", corpse.actorId,
                    "corpse has not run the solver for two seconds",
                    static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                    { {"actor_id", corpse.actorId},
                      {"ticks_since_sim", corpse.lifeTicks - lastSim},
                      {"active_corpses", mCorpses.size()},
                      {"max_steps_per_tick", cfg.corpseMaxStepsPerTick},
                      {"age_seconds", corpse.age} },
                    __FILE__, __LINE__, __FUNCTION__);
                lastSim = corpse.lifeTicks;
            }
        }
        if (!simulateThisCorpse) {
            ++corpseIndex;
            ++it;
            continue;
        }

        if (ragdollTrace && corpse.lifeTicks % 60 == 0) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Trace,
                "ragdoll.corpse.position_sample", corpse.actorId,
                "corpse position sampled during lifetime", 
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"life_ticks", corpse.lifeTicks},
                  {"age_seconds", corpse.age},
                  {"position", {corpse.actor.pos.x, corpse.actor.pos.y, corpse.actor.pos.z}},
                  {"velocity", {corpse.actor.vel.x, corpse.actor.vel.y, corpse.actor.vel.z}},
                  {"fade", corpse.fade},
                  {"active_corpses", mCorpses.size()} },
                __FILE__, __LINE__, __FUNCTION__);
        }

        const float fadeStart = std::max(0.0f, corpse.lifetime - cfg.corpseFadeSeconds);
        if (corpse.age > fadeStart && cfg.corpseFadeSeconds > 0.0f) {
            corpse.fade = glm::clamp(
                (corpse.age - fadeStart) / cfg.corpseFadeSeconds, 0.0f, 1.0f);
        }

        std::vector<glm::vec3> poseBeforePositions;
        std::vector<glm::quat> poseBeforeOrientations;
        if (ragdollTrace && !corpse.poseStepTraceLogged) {
            poseBeforePositions.reserve(corpse.body.parts.size());
            poseBeforeOrientations.reserve(corpse.body.parts.size());
            for (const RagdollModePart& part : corpse.body.parts) {
                poseBeforePositions.push_back(part.body.position);
                poseBeforeOrientations.push_back(part.body.orientation);
            }
        }

        stepBody(corpse.body, world, dt);
        { MIMITA_PERF_SCOPE("Ragdoll::CorpseSync");
          syncToPlayer(corpse.actor, corpse.body);
          // Corpse rendering must not interpolate from the alive pose. Refresh
          // world transforms and collapse previous onto current each update.
          corpse.actor.updateModelWorldTransforms();
          for (PhysicalBodyPart& part : corpse.actor.geometry().physicalBody.parts) {
              part.previousWorldTransform = part.worldTransform;
              part.hasPreviousWorldTransform = true;
          }
          for (PhysicalBodyPart& part : corpse.actor.geometry().physicalBody.extraParts) {
              part.previousWorldTransform = part.worldTransform;
              part.hasPreviousWorldTransform = true;
          }
        }

        if (ragdollTrace && !corpse.poseStepTraceLogged) {
            corpse.poseStepTraceLogged = true;
            nlohmann::json beforeParts = nlohmann::json::array();
            nlohmann::json afterParts = nlohmann::json::array();
            int movedPartCount = 0;
            float maxTranslation = 0.0f;
            float maxRotationDegrees = 0.0f;
            for (std::size_t i = 0; i < corpse.body.parts.size(); ++i) {
                const RagdollModePart& part = corpse.body.parts[i];
                beforeParts.push_back({
                    {"part", part.name},
                    {"position", vec3Json(poseBeforePositions[i])},
                    {"orientation", quatJson(poseBeforeOrientations[i])}});
                afterParts.push_back({
                    {"part", part.name},
                    {"position", vec3Json(part.body.position)},
                    {"orientation", quatJson(part.body.orientation)}});
                const float translation = glm::length(part.body.position - poseBeforePositions[i]);
                const float rotation = quatAngleDegrees(
                    glm::normalize(part.body.orientation * glm::inverse(poseBeforeOrientations[i])));
                if (translation > 0.0001f || rotation > 0.01f)
                    ++movedPartCount;
                maxTranslation = std::max(maxTranslation, translation);
                maxRotationDegrees = std::max(maxRotationDegrees, rotation);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Trace,
                "ragdoll.corpse.pose_step_trace", corpse.actorId,
                "first corpse pose before and after physics step",
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"age_seconds", corpse.age},
                  {"life_ticks", corpse.lifeTicks},
                  {"dt", dt},
                  {"active_corpses", mCorpses.size()},
                  {"physical_part_count", corpse.body.parts.size()},
                  {"moved_part_count", movedPartCount},
                  {"max_translation", maxTranslation},
                  {"max_rotation_degrees", maxRotationDegrees},
                  {"before_parts", beforeParts},
                  {"after_parts", afterParts},
                  {"actor_position", vec3Json(corpse.actor.pos)},
                  {"actor_velocity", vec3Json(corpse.actor.vel)} },
                __FILE__, __LINE__, __FUNCTION__);
        }

        // Diagnostic only: existing position samples show that some corpses
        // fall through the world while others settle. Record the first severe
        // escape with the collision-mesh state, without changing simulation.
        if (!corpse.worldCollisionEscapeLogged && corpse.actor.pos.z < -500.0f)
        {
            corpse.worldCollisionEscapeLogged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Important,
                "ragdoll.corpse.world_collision_escape", corpse.actorId,
                "corpse crossed severe negative-Z threshold during simulation",
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"position", {corpse.actor.pos.x, corpse.actor.pos.y,
                                 corpse.actor.pos.z}},
                  {"velocity", {corpse.actor.vel.x, corpse.actor.vel.y,
                                 corpse.actor.vel.z}},
                  {"world_collision_enabled", cfg.worldCollision},
                  {"collision_triangle_count", world.collision().collisionMesh.triangles.size()},
                  {"age_seconds", corpse.age} },
                __FILE__, __LINE__, __FUNCTION__);
        }

        if (cfg.corpseBloodEnabled) {
            MIMITA_PERF_SCOPE("Ragdoll::CorpseBlood");
            sprayCorpseBlood(corpse, dt);
        }

        if (ragdollTrace && corpse.lifeTicks % 60 == 0) {
            float fastestSpeed = 0.0f;
            for (const RagdollModePart& part : corpse.body.parts)
                fastestSpeed = std::max(fastestSpeed,
                    glm::length(part.body.linearVelocity));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Trace,
                "ragdoll.corpse.heartbeat", corpse.actorId,
                "corpse fixed-tick update heartbeat",
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"spectator_mode", spectatorMode},
                  {"age_seconds", corpse.age},
                  {"life_ticks", corpse.lifeTicks},
                  {"update_count", corpse.updateCount},
                  {"render_submission_count", corpse.renderSubmissionCount},
                  {"blood_effect_count", corpse.bloodEffectCount},
                  {"fastest_part_speed", fastestSpeed},
                  {"position", vec3Json(corpse.actor.pos)},
                  {"velocity", vec3Json(corpse.actor.vel)},
                  {"active_corpses", mCorpses.size()} },
                __FILE__, __LINE__, __FUNCTION__);
        }

        ++corpseIndex;
        ++it;
    }
}

bool RagdollModeSystem::queryCorpseHit(const glm::vec3& point, float radius,
                                       std::string& outActorId) const
{
    for (const RagdollCorpse& corpse : mCorpses) {
        if (corpse.fade >= 1.0f)
            continue;
        for (const RagdollModePart& part : corpse.body.parts) {
            const Capsule capsule = capsuleOf(part.body);
            const glm::vec3 ab = capsule.b - capsule.a;
            const float lengthSq = glm::dot(ab, ab);
            const float t = lengthSq > 0.000001f
                ? glm::clamp(glm::dot(point - capsule.a, ab) / lengthSq, 0.0f, 1.0f)
                : 0.0f;
            const glm::vec3 closest = capsule.a + ab * t;
            if (glm::length(point - closest) <= radius + capsule.r) {
                outActorId = corpse.actorId;
                return true;
            }
        }
    }
    return false;
}

bool RagdollModeSystem::queryCorpseHitPart(const glm::vec3& point, float radius,
                                           std::string& outActorId,
                                           int& outPartIndex,
                                           glm::vec3& outPoint) const
{
    outPartIndex = -1;
    for (const RagdollCorpse& corpse : mCorpses) {
        if (corpse.fade >= 1.0f)
            continue;
        for (int i = 0; i < (int)corpse.body.parts.size(); ++i) {
            const RagdollModePart& part = corpse.body.parts[i];
            const Capsule capsule = capsuleOf(part.body);
            const glm::vec3 ab = capsule.b - capsule.a;
            const float lengthSq = glm::dot(ab, ab);
            const float t = lengthSq > 0.000001f
                ? glm::clamp(glm::dot(point - capsule.a, ab) / lengthSq, 0.0f, 1.0f)
                : 0.0f;
            const glm::vec3 closest = capsule.a + ab * t;
            if (glm::length(point - closest) <= radius + capsule.r) {
                outActorId = corpse.actorId;
                outPartIndex = i;
                outPoint = closest;
                return true;
            }
        }
    }
    return false;
}

void RagdollModeSystem::applyCorpseHit(const std::string& corpseId,
                                       int partIndex, int damage,
                                       const glm::vec3& point,
                                       const glm::vec3& direction,
                                       float force,
                                       const std::string& attacker)
{
    for (RagdollCorpse& corpse : mCorpses) {
        if (corpse.actorId != corpseId)
            continue;
        if (partIndex < 0 || partIndex >= (int)corpse.body.parts.size())
            return;
        const ActorBodyPart bodyPart =
            actorBodyPartFromRagdollIndex(partIndex);
        if (bodyPart == ActorBodyPart::Unknown)
            return;
        corpse.actor.body->applyDamage(bodyPart, std::max(1, damage));
        const int healthAfter = (int)corpse.actor.body->health(bodyPart);
        const bool destroyed = corpse.actor.body->destroyed(bodyPart);

        HitEvent event;
        event.position = point;
        event.normal = glm::length(direction) > 0.001f
            ? -glm::normalize(direction) : glm::vec3(0.0f, 0.0f, 1.0f);
        event.direction = glm::length(direction) > 0.001f
            ? glm::normalize(direction) : glm::vec3(0.0f, 0.0f, 1.0f);
        event.hitEntity = true;
        event.damage = std::max(1, damage);
        event.attacker = attacker;
        event.victim = corpseId;
        event.weaponSource = "projectile";
        event.bodyPart = actorBodyPartName(bodyPart);
        event.partHealthAfter = healthAfter;
        event.partDestroyed = destroyed;
        event.contactForce = force;
        event.spawnDamageNumber = false;
        event.bloodAmountScale = destroyed
            ? ActorBodyConfig::instance().destroyedBloodScale : 1.4f;
        HitEffects::onHit(event);

        if (destroyed && partIndex < (int)corpse.body.parts.size()) {
            corpse.body.parts[partIndex].body.linearVelocity +=
                event.direction * std::max(1.0f, force);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "corpse.gore.stage", corpseId,
            destroyed ? "corpse part destroyed by accumulated gore"
                      : "corpse part gore advanced",
            0,
            nlohmann::json{
                {"actor_id", corpseId},
                {"part", actorBodyPartName(bodyPart)},
                {"part_index", partIndex},
                {"damage", damage},
                {"part_health_after", healthAfter},
                {"layer_after", (int)corpse.actor.body->layer(bodyPart)},
                {"gore_damage", corpse.actor.body->goreDamage(bodyPart)},
                {"destroyed", destroyed},
                {"position", {point.x, point.y, point.z}},
                {"direction", {event.direction.x, event.direction.y, event.direction.z}}});
        return;
    }
}

void RagdollModeSystem::renderCorpses(const Camera& camera)
{
    const bool ragdollTrace = StructuredLogger::instance().shouldLog(
        StructuredCategory::Ragdoll, StructuredLevel::Trace);
    for (RagdollCorpse& corpse : mCorpses) {
        if (corpse.fade >= 1.0f) continue;
        ++corpse.renderSubmissionCount;
        if (!corpse.firstRenderLogged) {
            corpse.firstRenderLogged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Important,
                "ragdoll.corpse.render_submitted", corpse.actorId,
                "corpse submitted to network-player renderer", 
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"username", corpse.actor.username},
                  {"match_team", corpse.actor.matchTeam},
                  {"age_seconds", corpse.age},
                  {"life_ticks", corpse.lifeTicks},
                  {"position", {corpse.actor.pos.x, corpse.actor.pos.y, corpse.actor.pos.z}},
                  {"fade", corpse.fade},
                  {"active_corpses", mCorpses.size()} },
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (ragdollTrace && !corpse.poseRenderTraceLogged) {
            corpse.poseRenderTraceLogged = true;
            nlohmann::json renderParts = nlohmann::json::array();
            for (const RagdollModePart& part : corpse.body.parts) {
                renderParts.push_back({
                    {"part", part.name},
                    {"position", vec3Json(part.body.position)},
                    {"orientation", quatJson(part.body.orientation)}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Ragdoll, StructuredLevel::Trace,
                "ragdoll.corpse.pose_render_trace", corpse.actorId,
                "first corpse pose submitted to renderer",
                static_cast<uint32_t>(corpse.actor.movementSimulationTick),
                { {"actor_id", corpse.actorId},
                  {"age_seconds", corpse.age},
                  {"life_ticks", corpse.lifeTicks},
                  {"ragdoll_mode_active", corpse.actor.ragdollModeActive},
                  {"dead", corpse.actor.dead},
                  {"physical_part_count", corpse.body.parts.size()},
                  {"actor_position", vec3Json(corpse.actor.pos)},
                  {"render_parts", renderParts} },
                __FILE__, __LINE__, __FUNCTION__);
        }
        renderNetworkPlayer(corpse.actor, camera, 0, false);
    }
}

void RagdollModeSystem::removeCorpsesForOwner(uint32_t ownerId)
{
    if (ownerId == 0) return;
    mCorpses.erase(
        std::remove_if(mCorpses.begin(), mCorpses.end(),
            [ownerId](const RagdollCorpse& corpse) {
                return corpse.ownerId == ownerId;
            }),
        mCorpses.end());
}

void RagdollModeSystem::clearCorpses()
{
    mCorpses.clear();
}
