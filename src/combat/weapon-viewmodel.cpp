#include "combat/weapon-runtime-types.h"
#include <nlohmann/json.hpp>
#include "combat/player-weapon-runtime.h"
#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "combat/weapon-definition.h"
#include "network/schema/packet-common.h"
#include "weapon-viewmodel.h"
#include "combat/weapon-attachment.h"
#include "weapon-config.h"
#include "combat/weapon-model-cache.h"
#include "combat/weapon-collision-config.h"
#include "combat/weapon-melee-config.h"
#include "combat/weapon-pose.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "camera.h"
#include "config.h"
#include "config/collision-config.h"
#include "config/size-scaling-config.h"
#include "physics/movement/actor-collision-mesh.h"
#include "debug/debug-visuals.h"
#include "debug/debug-diag.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "entities/player.h"
#include "map/map_loader.h"
#include "renderer/renderer.h"
#include "world/texture-store.h"
#include "world/world.h"
#include "render/render-command.h"
#include "render/world-shader.h"

namespace r = mimita::game::render;

static float customParamOr(const WeaponDefinition* def, const char* key, float fallback)
{
    if (!def)
        return fallback;
    auto it = def->customParams.find(key);
    return it != def->customParams.end() ? it->second : fallback;
}

static void fallbackWeaponShape(
    const WeaponDefinition* def,
    glm::vec3& grip,
    glm::vec3& muzzle,
    float& radius)
{
    float length = 0.45f;
    radius = 0.08f;

    if (def) {
        if (def->id == "shotgun") {
            length = 1.0f;
            radius = 0.10f;
        } else if (def->id == "revolver") {
            length = 0.45f;
            radius = 0.08f;
        } else if (def->id == "swordsword") {
            length = customParamOr(def, "range", 4.0f) * 0.35f;
            radius = 0.08f;
        } else if (def->id == "godball") {
            radius = def->projectileRadius > 0.0f
                ? def->projectileRadius
                : customParamOr(def, "ballRadius", 0.5f);
            length = radius * 2.0f;
        } else if (def->id == "rocket_launcher") {
            radius = 0.25f;
            length = 0.6f;
        } else if (def->id == "grenade_launcher") {
            radius = 0.25f;
            length = 0.65f;
        }
    }

    length = std::max(length, 0.08f);
    radius = std::clamp(radius, 0.12f, 0.50f);
    grip = glm::vec3(0.0f);
    muzzle = glm::vec3(0.0f, 0.0f, length);
}

static Capsule weaponCapsuleFromTransform(
    const glm::mat4& transform,
    const glm::vec3& grip,
    const glm::vec3& muzzle,
    float radius)
{
    Capsule cap;
    cap.a = glm::vec3(transform * glm::vec4(grip, 1.0f));
    cap.b = glm::vec3(transform * glm::vec4(muzzle, 1.0f));
    cap.r = radius;
    return cap;
}

extern Renderer* gRenderer;
extern TextureStore gTextures;

void WeaponViewModel::loadModel(const std::string& modelPath) {
    if (modelPath.empty()) {
        if (mModelAsset || modelLoadAttempted || !heldMesh.verts.empty())
            unload();
        modelLoadAttempted = true;
        return;
    }

    if (modelLoadAttempted && modelPath == loadedModelPath && mModelAsset) {
        syncFromAsset();
        return;
    }

    if (modelLoadAttempted || mModelAsset || !heldMesh.verts.empty())
        unload();

    modelLoadAttempted = true;
    loadedModelPath = modelPath;
    mModelAsset = WeaponModelCache::instance().request(modelPath);
    printf("[Weapon] Loading model (async): %s\n", modelPath.c_str());
    syncFromAsset();
}

void WeaponViewModel::syncFromAsset() {
    if (!mModelAsset || !mModelAsset->loadOk || !mModelAsset->gpuUploaded) {
        hasModelBounds = false;
        vao = 0;
        vbo = 0;
        heldMesh = Mesh{};
        return;
    }

    if (mSyncedVao == mModelAsset->vao && !heldMesh.verts.empty())
        return;

    heldMesh = mModelAsset->mesh;
    vao = mModelAsset->vao;
    vbo = mModelAsset->vbo;
    mSyncedVao = vao;

    glm::vec3 boundsMin = heldMesh.verts.front().pos;
    glm::vec3 boundsMax = boundsMin;
    for (const Vertex& vertex : heldMesh.verts) {
        boundsMin = glm::min(boundsMin, vertex.pos);
        boundsMax = glm::max(boundsMax, vertex.pos);
    }
    glm::vec3 size = boundsMax - boundsMin;
    int axis = size.y > size.x ? 1 : 0;
    if (size.z > size[axis])
        axis = 2;
    glm::vec3 center = (boundsMin + boundsMax) * 0.5f;
    modelGrip = center;
    modelMuzzle = center;
    modelGrip[axis] = boundsMin[axis];
    modelMuzzle[axis] = boundsMax[axis];
    int crossA = axis == 0 ? 1 : 0;
    int crossB = axis == 2 ? 1 : 2;
    // Full weapon width: the capsule radius is half the WIDEST cross-section so
    // the capsule fully encloses the weapon's 8 bounding corners and the weapon
    // body can never sink into a surface. Per-weapon overrides live in
    // config/weaponcollisions.json.
    float widerAxis = std::max(size[crossA], size[crossB]);
    modelCollisionRadius = std::max(widerAxis * 0.5f, 0.05f);
    hasModelBounds = true;

    Debug::log(Debug::Category::Weapons,
        "[VIEWMODEL] model=%s bounds=[%.3f,%.3f,%.3f]→[%.3f,%.3f,%.3f] size=[%.3f,%.3f,%.3f] axis=%d grip=[%.3f,%.3f,%.3f] muzzle=[%.3f,%.3f,%.3f] radius=%.3f",
        loadedModelPath.c_str(),
        boundsMin.x, boundsMin.y, boundsMin.z,
        boundsMax.x, boundsMax.y, boundsMax.z,
        size.x, size.y, size.z,
        axis,
        modelGrip.x, modelGrip.y, modelGrip.z,
        modelMuzzle.x, modelMuzzle.y, modelMuzzle.z,
        modelCollisionRadius);
}

void WeaponViewModel::unload() {
    // GPU buffers are owned by the shared PendingWeaponModel; never delete them here.
    mModelAsset.reset();
    vao = 0;
    vbo = 0;
    mSyncedVao = 0;
    heldMesh = Mesh{};
    modelGrip = glm::vec3(0.0f);
    modelMuzzle = glm::vec3(0.0f, 0.0f, 0.7f);
    modelCollisionRadius = 0.12f;
    hasModelBounds = false;
    modelLoadAttempted = false;
    loadedModelPath.clear();
}

void WeaponViewModel::update(const Camera& camera, Player& player, float dt,
                             const WeaponDefinition* def, bool updatePlayerPose,
                             const World* world,
                             bool useDefinitionModelPath) {
    // WeaponSystem owns the shared definition scan and reloads this config.
    WeaponConfig& wc = WeaponConfig::instance();
    bool hasConfig = false;
    const WeaponViewModelConfig* vmcfg = nullptr;
    if (def && !def->id.empty()) {
        vmcfg = wc.get(def->id);
        hasConfig = (vmcfg != nullptr);
    }

    // Authored held-weapon pose (config/weapons/pose/<weapon>.json) is the
    // single owner when present: one pose feeds the viewmodel, the third-person
    // weapon transform, the muzzle, and the projectile origin.
    const WeaponPoseDef* poseDef = (def && !def->id.empty())
        ? WeaponPoseCatalog::instance().forWeapon(def->id) : nullptr;
    glm::vec3 poseBaseOffset = vmcfg ? vmcfg->positionOffset : glm::vec3(0.0f);
    glm::vec3 poseBaseRotation =
        vmcfg ? vmcfg->rotationDegrees : glm::vec3(0.0f);
    glm::vec3 poseBaseScale = vmcfg ? vmcfg->scale : glm::vec3(1.0f);
    bool poseFireEnabled = vmcfg && vmcfg->hasFireAnim;
    float poseFireDuration = vmcfg ? vmcfg->fireAnim.duration : 0.12f;
    glm::vec3 poseFireOffset =
        vmcfg ? vmcfg->fireAnim.positionOffset : glm::vec3(0.0f);
    glm::vec3 poseFireRotation =
        vmcfg ? vmcfg->fireAnim.rotationOffset : glm::vec3(0.0f);
    bool poseReloadEnabled = vmcfg && vmcfg->hasReloadPose;
    glm::vec3 poseReloadOffset =
        vmcfg ? vmcfg->reloadPose.position : glm::vec3(0.0f);
    glm::vec3 poseReloadRotation =
        vmcfg ? vmcfg->reloadPose.rotation : glm::vec3(0.0f);
    bool poseAdsEnabled = vmcfg && vmcfg->ads.enabled;
    glm::vec3 poseAdsOffset =
        vmcfg ? vmcfg->ads.positionOffset : glm::vec3(0.0f);
    glm::vec3 poseAdsRotation =
        vmcfg ? vmcfg->ads.rotationDegrees : glm::vec3(0.0f);
    if (poseDef != nullptr) {
        poseBaseOffset = poseDef->offset;
        poseBaseRotation = poseDef->rotationDegrees;
        poseBaseScale = poseDef->scale;
        poseFireEnabled = poseDef->fire.enabled;
        poseFireDuration = poseDef->fire.durationSeconds;
        poseFireOffset = poseDef->fire.offset;
        poseFireRotation = poseDef->fire.rotationDegrees;
        poseReloadEnabled = poseDef->reload.enabled;
        poseReloadOffset = poseDef->reload.offset;
        poseReloadRotation = poseDef->reload.rotationDegrees;
        poseAdsEnabled = poseDef->ads.enabled;
        poseAdsOffset = poseDef->ads.offset;
        poseAdsRotation = poseDef->ads.rotationDegrees;
        // Authored action-phase attachment: applied only while the replicated
        // pose state is in that phase, on top of the base pose.
        const std::string& poseState = player.weaponPoseActionState;
        auto phaseSuffix = [&](const char* suffix) {
            const size_t len = std::strlen(suffix);
            return poseState.size() >= len &&
                poseState.compare(poseState.size() - len, len, suffix) == 0;
        };
        const WeaponPoseTrack* phaseTrack = nullptr;
        if (phaseSuffix("_windup")) phaseTrack = &poseDef->windup;
        else if (phaseSuffix("_active")) phaseTrack = &poseDef->active;
        else if (phaseSuffix("_recovery")) phaseTrack = &poseDef->recovery;
        else if (phaseSuffix("_return")) phaseTrack = &poseDef->returnPose;
        if (phaseTrack != nullptr && phaseTrack->enabled) {
            poseBaseOffset += phaseTrack->offset;
            poseBaseRotation += phaseTrack->rotationDegrees;
            poseBaseScale *= phaseTrack->scale;
        }
    }

    // Camera/ADS presentation blend. This is a sight-alignment offset relative
    // to the physical hand; it never changes authoritative damage or hit logic.
    const bool adsWanted = hasConfig && vmcfg && poseAdsEnabled &&
        player.weaponAimDownSights;
    const float adsRate = (hasConfig && vmcfg && vmcfg->ads.blendSeconds > 0.0f)
        ? 3.0f / vmcfg->ads.blendSeconds
        : ((hasConfig && vmcfg) ? vmcfg->ads.blendRate : 16.0f);
    const float adsAlpha = 1.0f - std::exp(-adsRate * std::max(0.0f, dt));
    mAdsBlend += ((adsWanted ? 1.0f : 0.0f) - mAdsBlend) * adsAlpha;
    mAdsBlend = std::clamp(mAdsBlend, 0.0f, 1.0f);
    if (hasConfig && vmcfg && vmcfg->ads.enabled) {
        static std::string lastAdsStateKey;
        const std::string adsStateKey = (def ? def->id : std::string("?")) +
            (adsWanted ? ":ads" : ":hip");
        if (adsStateKey != lastAdsStateKey) {
            lastAdsStateKey = adsStateKey;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.ads.state", def ? def->id : "unknown",
                "camera-aligned ADS presentation state", 0,
                nlohmann::json{
                    {"weapon", def ? def->id : ""},
                    {"ads_requested", adsWanted},
                    {"blend", mAdsBlend},
                    {"position_offset", {vmcfg->ads.positionOffset.x,
                        vmcfg->ads.positionOffset.y, vmcfg->ads.positionOffset.z}},
                    {"rotation_degrees", {vmcfg->ads.rotationDegrees.x,
                        vmcfg->ads.rotationDegrees.y, vmcfg->ads.rotationDegrees.z}},
                    {"blend_rate", adsRate},
                    {"configured_blend_rate", vmcfg->ads.blendRate},
                    {"blend_seconds", vmcfg->ads.blendSeconds}});
        }
    }

    // Use config modelPath if available, otherwise fall back to definition
    std::string modelPath;
    if (!useDefinitionModelPath && hasConfig && vmcfg && !vmcfg->modelPath.empty())
        modelPath = vmcfg->modelPath;
    else if (def)
        modelPath = def->modelPath;

    loadModel(modelPath);

    // Held-viewmodel evidence: one event per state change and a one-second
    // heartbeat. This distinguishes "config ignored", "model not loaded", and
    // "model loaded but not drawn" without a special per-weapon path.
    {
        struct VmState {
            std::string key;
            uint64_t lastMs = 0;
        };
        static std::unordered_map<const WeaponViewModel*, VmState> states;
        if (states.size() > 128)
            states.clear();
        VmState& state = states[this];
        const uint64_t nowMsState = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        const bool loaded = mModelAsset && mModelAsset->loadOk &&
            mModelAsset->gpuUploaded;
        const bool equipped = def && player.equippedSlot == def->slot;
        const bool visible = equipped && vao != 0 && !heldMesh.verts.empty();
        const std::string stateKey = (def ? def->id : std::string("?")) +
            "|" + std::to_string((int)loaded) +
            "|" + std::to_string((int)equipped) +
            "|" + std::to_string((int)visible) +
            "|" + std::to_string(heldMesh.verts.size());
        if (stateKey != state.key || nowMsState - state.lastMs >= 1000) {
            state.key = stateKey;
            state.lastMs = nowMsState;
            const char* reason = !loaded ? "model-not-loaded"
                : (!equipped ? "not-equipped"
                   : (visible ? "held-visible" : "mesh-not-drawable"));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.viewmodel.state", def ? def->id : "unknown",
                reason, 0,
                nlohmann::json{
                    {"weapon", def ? def->id : ""},
                    {"slot", def ? def->slot : -1},
                    {"requested_path", modelPath},
                    {"loaded_path", loadedModelPath},
                    {"loaded", loaded},
                    {"verts", heldMesh.verts.size()},
                    {"vao", vao},
                    {"has_bounds", hasModelBounds},
                    {"equipped", equipped},
                    {"equipped_slot", player.equippedSlot},
                    {"visible", visible}});
        }
    }

    if (def && def->recoilDefinition.enabled) {
        const float recovery = std::max(0.0f, def->recoilDefinition.viewmodelRecoveryRate);
        const float step = std::max(0.0f, dt) * recovery;
        auto decay = [step](float& value) {
            if (value > 0.0f) value = std::max(0.0f, value - step);
            else if (value < 0.0f) value = std::min(0.0f, value + step);
        };
        decay(mRecoilPosition.x); decay(mRecoilPosition.y); decay(mRecoilPosition.z);
        decay(mRecoilRotation.x); decay(mRecoilRotation.y); decay(mRecoilRotation.z);
    }

    // Expose the weapon render-mesh triangles through the one shared CPU-only
    // actor loader, so the actor-triangle collision owner can consume the same
    // geometry the renderer draws. Gated by the existing mesh-collision switch
    // and idempotent per path; the legacy sphere/capsule path is unchanged.
    if (!modelPath.empty() && CollisionConfig::instance().bodyMeshCollision())
        ensureActorWeaponColliderMesh(player, modelPath.c_str());

    // Resolve tint: viewmodel config overrides weapon definition
    mTint = glm::vec3(1.0f);
    if (def)
        mTint = def->tint;
    if (hasConfig && vmcfg)
        mTint = vmcfg->color;

    // Mace active pose is a clear per-tick visual cue; use the ordinary tint
    // outside that phase so the configured weapon color returns immediately.
    if (def && def->id == "mace" &&
        player.weaponPoseActionState.size() >= 7 &&
        player.weaponPoseActionState.compare(
            player.weaponPoseActionState.size() - 7, 7, "_active") == 0)
        mTint = glm::vec3(1.0f);

    // State-based tint override for rocket launcher and grenade launcher:
    //   - Reloading → grey (0.2, 0.2, 0.2)
    //   - Empty magazine → flash purple/yellow every ~60 ticks
    //   - Fire delay active → full red
    if (def && (def->id == "rocket_launcher" || def->id == "grenade_launcher") &&
        (player.weaponRuntimeState().runtimes.count(def->id) || player.networkWeaponState != 0))
    {
        const bool hasRuntime = player.weaponRuntimeState().runtimes.count(def->id) != 0;
        const WeaponRuntime* rt = hasRuntime ? &player.weaponRuntimeState().runtimes.at(def->id) : nullptr;
        const bool isReloading = rt
            ? rt->isReloading
            : (player.networkWeaponState & MimitaNet::NET_WEAPON_STATE_RELOADING) != 0;
        const bool isEmpty = rt
            ? rt->currentAmmo <= 0
            : (player.networkWeaponState & MimitaNet::NET_WEAPON_STATE_EMPTY) != 0;
        const bool isCoolingDown = rt
            ? rt->fireCooldown > 0.0f
            : (player.networkWeaponState & MimitaNet::NET_WEAPON_STATE_COOLDOWN) != 0;

        // Reloading overrides everything — weapon is fully disabled
        if (isReloading) {
            mTint = glm::vec3(0.2f, 0.2f, 0.2f);
        }
        // Empty magazine — flash between purple and yellow
        else if (isEmpty) {
            mEmptyFlashTimer += dt;
            // Alternate every ~60 ticks (1 second at 60 FPS)
            int phase = (int)(mEmptyFlashTimer * 60.0f) % 120;
            mTint = (phase < 60) ? glm::vec3(0.8f, 0.2f, 0.8f)   // purple
                                 : glm::vec3(1.0f, 1.0f, 0.2f);   // yellow
        }
        // Fire delay active — weapon is on cooldown
        else if (isCoolingDown) {
            mTint = glm::vec3(1.0f, 0.0f, 0.0f);  // full red
        }
        else {
            mEmptyFlashTimer = 0.0f;
        }
    }
    else {
        mEmptyFlashTimer = 0.0f;
    }

    if (def && def->id == "chainsaw") {
        auto rtIt = player.weaponRuntimeState().runtimes.find(def->id);
        if (rtIt != player.weaponRuntimeState().runtimes.end()) {
            auto revIt = rtIt->second.customFloats.find("chainsawRevMultiplier");
            if (revIt != rtIt->second.customFloats.end()) {
                const float maxRev = std::max(1.0f,
                    def->customParams.count("revDamageMultiplier")
                        ? def->customParams.at("revDamageMultiplier") : 2.0f);
                const float t = glm::clamp((revIt->second - 1.0f) /
                    std::max(0.001f, maxRev - 1.0f), 0.0f, 1.0f);
                const glm::vec3 base(
                    def->customParams.count("revColorBaseR")
                        ? def->customParams.at("revColorBaseR") : 0.15f,
                    def->customParams.count("revColorBaseG")
                        ? def->customParams.at("revColorBaseG") : 0.02f,
                    def->customParams.count("revColorBaseB")
                        ? def->customParams.at("revColorBaseB") : 0.02f);
                const glm::vec3 full(
                    def->customParams.count("revColorFullR")
                        ? def->customParams.at("revColorFullR") : 1.0f,
                    def->customParams.count("revColorFullG")
                        ? def->customParams.at("revColorFullG") : 0.05f,
                    def->customParams.count("revColorFullB")
                        ? def->customParams.at("revColorFullB") : 0.05f);
                mTint = glm::mix(base, full, t);
            }
        }
    }

    // Weapon collision capsule (grip→tip→radius). Computed from model bounds below.

    if (world)
        player.collision.hasWeaponCollisionCapsule = false;
    if (world)
        player.weaponCollisionState().weaponModelTransform = glm::mat4(1.0f);
    if (updatePlayerPose)
        player.updateModelWorldTransforms();

    glm::vec3 collisionGrip = modelGrip;
    glm::vec3 collisionMuzzle = modelMuzzle;
    float collisionRadius = modelCollisionRadius;
    if (!hasModelBounds || glm::length(collisionMuzzle - collisionGrip) < 0.001f)
        fallbackWeaponShape(def, collisionGrip, collisionMuzzle, collisionRadius);

    // Collision capsule local shape: model-derived by default, overridden by a
    // hot-reloaded per-weapon capsule in config/weaponcollisions.json. Kept
    // separate from collisionGrip/collisionMuzzle so weapon placement and the
    // muzzle position never change — only the hitbox.
    glm::vec3 colGrip = collisionGrip;
    glm::vec3 colMuzzle = collisionMuzzle;
    float colRadius = collisionRadius;
    if (def) {
        const WeaponCollisionEntry* wcEntry = WeaponCollisionJsonConfig::instance().get(def->id);
        if (wcEntry && wcEntry->enabled && wcEntry->source == "capsule") {
            const WeaponCollisionCapsuleConfig* override = nullptr;
            if (wcEntry->capsule.enabled) override = &wcEntry->capsule;
            else for (const auto& cc : wcEntry->capsules) if (cc.enabled) { override = &cc; break; }
            if (override) {
                glm::mat4 rot(1.0f);
                rot = glm::rotate(rot, glm::radians(override->rotationDegrees.x), glm::vec3(1,0,0));
                rot = glm::rotate(rot, glm::radians(override->rotationDegrees.y), glm::vec3(0,1,0));
                rot = glm::rotate(rot, glm::radians(override->rotationDegrees.z), glm::vec3(0,0,1));
                glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), override->scale);
                colGrip = glm::vec3(rot * scaleMat * glm::vec4(override->start, 1.0f));
                colMuzzle = glm::vec3(rot * scaleMat * glm::vec4(override->end, 1.0f));
                float s = std::max({override->scale.x, override->scale.y, override->scale.z});
                colRadius = override->radius * std::max(s, 0.001f);
            }
        }
    }

    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
        if (part.name != "rightArm")
            continue;

        glm::vec3 boundsSize = part.collider.localMax - part.collider.localMin;
        int axis = boundsSize.y > boundsSize.x ? 1 : 0;
        if (boundsSize.z > boundsSize[axis])
            axis = 2;
        glm::vec3 handPoint = (part.collider.localMin + part.collider.localMax) * 0.5f;
        float minDistance = std::fabs(part.collider.localMin[axis]);
        float maxDistance = std::fabs(part.collider.localMax[axis]);
        handPoint[axis] = maxDistance >= minDistance ? part.collider.localMax[axis] : part.collider.localMin[axis];
        glm::vec3 handDirection(0.0f);
        handDirection[axis] = handPoint[axis] >= 0.0f ? 1.0f : -1.0f;

        glm::vec3 modelDirection = glm::normalize(collisionMuzzle - collisionGrip);
        glm::quat gripRotation = glm::rotation(modelDirection, handDirection);
        glm::vec3 offset(0.0f);
        glm::vec3 rotEuler(0.0f);
        if (def) {
            offset = def->attachmentOffset;
            rotEuler = def->attachmentRotation;
        }
        glm::mat4 customRot(1.0f);
        if (glm::length(rotEuler) > 0.001f) {
            customRot = glm::rotate(customRot, glm::radians(rotEuler.x), glm::vec3(1,0,0));
            customRot = glm::rotate(customRot, glm::radians(rotEuler.y), glm::vec3(0,1,0));
            customRot = glm::rotate(customRot, glm::radians(rotEuler.z), glm::vec3(0,0,1));
        }

        // Build the base weapon transform from the same interpolated arm pose
        // the body uses, so the grip cannot trail the visible arm.
        const glm::mat4 armRenderTransform = playerRenderPartTransform(player, part);
        weaponTransform = armRenderTransform *
                           glm::translate(glm::mat4(1.0f), handPoint) *
                           glm::mat4_cast(gripRotation) *
                           customRot *
                           glm::translate(glm::mat4(1.0f), offset) *
                           glm::translate(glm::mat4(1.0f), -collisionGrip);

        // Apply the authored pose transforms (local space: +Y = forward/barrel, +X = right, +Z = up)
        if (hasConfig && vmcfg && vmcfg->enabled) {
            glm::mat4 confTransform(1.0f);
            confTransform = glm::translate(confTransform, poseBaseOffset);
            confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.x), glm::vec3(1,0,0));
            confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.y), glm::vec3(0,1,0));
            confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.z), glm::vec3(0,0,1));
            float s = std::max(player.sizeScale, 0.001f);
            const auto& sc = SizeScalingConfig::instance().data();
            confTransform = glm::scale(confTransform, poseBaseScale * sc.scale(1.0f, sc.weaponSizeExponent, s));
            weaponTransform = weaponTransform * confTransform;

            // ── Per-weapon animation blending ──────────────────────────
            // Priority: Reload pose > Fire animation > Idle

            // Check if weapon is reloading
            bool isReloading = false;
            if (def && player.weaponRuntimeState().runtimes.count(def->id))
                isReloading = player.weaponRuntimeState().runtimes.at(def->id).isReloading;
            else if (def)
                isReloading = (player.networkWeaponState & MimitaNet::NET_WEAPON_STATE_RELOADING) != 0;

            mFireTimer = std::max(0.0f, mFireTimer - dt);

            // Reload pose blend target
            mReloadBlend = isReloading && poseReloadEnabled ? 1.0f : 0.0f;

            // Spring-smooth reload blend
            float springK = 12.0f;
            float springDamp = 6.0f;
            float force = springK * (mReloadBlend - mReloadBlendCurrent) - springDamp * mReloadBlendVelocity;
            mReloadBlendVelocity += force * dt;
            mReloadBlendCurrent += mReloadBlendVelocity * dt;
            mReloadBlendCurrent = glm::clamp(mReloadBlendCurrent, 0.0f, 1.0f);

            // Apply fire animation offset (local space)
            if (mFireTimer > 0.0f && poseFireEnabled) {
                float progress = 1.0f - (mFireTimer / std::max(0.01f, poseFireDuration));
                float easeOut = 1.0f - (1.0f - progress) * (1.0f - progress);
                glm::vec3 firePos = poseFireOffset * (1.0f - easeOut);
                glm::vec3 fireRot = poseFireRotation * (1.0f - easeOut);
                weaponTransform = glm::translate(weaponTransform, firePos);
                weaponTransform = glm::rotate(weaponTransform, glm::radians(fireRot.x), glm::vec3(1,0,0));
                weaponTransform = glm::rotate(weaponTransform, glm::radians(fireRot.y), glm::vec3(0,1,0));
                weaponTransform = glm::rotate(weaponTransform, glm::radians(fireRot.z), glm::vec3(0,0,1));

                if (DebugConfig::DEBUG_WEAPON_VIEWMODEL) {
                    printf("[WeaponAnim] %s State: Fire Animation: fire Progress: %.2f\n",
                           def ? def->id.c_str() : "?", easeOut);
                }
            }

            // Apply reload pose blend (overrides idle, fire anim stops if reload started)
            if (poseReloadEnabled && mReloadBlendCurrent > 0.001f) {
                float b = mReloadBlendCurrent;
                glm::vec3 rpPos = poseReloadOffset * b;
                glm::vec3 rpRot = poseReloadRotation * b;
                weaponTransform = glm::translate(weaponTransform, rpPos);
                weaponTransform = glm::rotate(weaponTransform, glm::radians(rpRot.x), glm::vec3(1,0,0));
                weaponTransform = glm::rotate(weaponTransform, glm::radians(rpRot.y), glm::vec3(0,1,0));
                weaponTransform = glm::rotate(weaponTransform, glm::radians(rpRot.z), glm::vec3(0,0,1));

                if (DebugConfig::DEBUG_WEAPON_VIEWMODEL) {
                    printf("[WeaponAnim] %s State: Reload Pose: reload_pose Blend: %.2f\n",
                           def ? def->id.c_str() : "?", b);
                }
            }

            weaponTransform = glm::translate(weaponTransform, mRecoilPosition);
            weaponTransform = glm::rotate(weaponTransform, glm::radians(mRecoilRotation.x), glm::vec3(1,0,0));
            weaponTransform = glm::rotate(weaponTransform, glm::radians(mRecoilRotation.y), glm::vec3(0,1,0));
            weaponTransform = glm::rotate(weaponTransform, glm::radians(mRecoilRotation.z), glm::vec3(0,0,1));

            glm::mat4 adsLocal(1.0f);
            if (hasConfig && vmcfg && poseAdsEnabled && mAdsBlend > 0.0001f) {
                const glm::vec3 adsPos = poseAdsOffset * mAdsBlend;
                const glm::vec3 adsRot = poseAdsRotation * mAdsBlend;
                adsLocal = glm::translate(adsLocal, adsPos);
                adsLocal = glm::rotate(adsLocal, glm::radians(adsRot.x), glm::vec3(1,0,0));
                adsLocal = glm::rotate(adsLocal, glm::radians(adsRot.y), glm::vec3(0,1,0));
                adsLocal = glm::rotate(adsLocal, glm::radians(adsRot.z), glm::vec3(0,0,1));
                weaponTransform = weaponTransform * adsLocal;
            }
        }

        muzzle = glm::vec3(weaponTransform * glm::vec4(collisionMuzzle, 1.0f));
        forward = glm::normalize(glm::vec3(weaponTransform * glm::vec4(modelDirection, 0.0f)));

        if (world)
            player.weaponCollisionState().weaponModelTransform = weaponTransform;

        if (world && !(def && def->grenadeEffect.enabled)) {
            muzzle = glm::vec3(weaponTransform * glm::vec4(collisionMuzzle, 1.0f));
            forward = glm::normalize(glm::vec3(weaponTransform * glm::vec4(modelDirection, 0.0f)));
            Capsule weaponCap = weaponCapsuleFromTransform(
                weaponTransform, colGrip, colMuzzle, colRadius);
            player.collision.hasWeaponCollisionCapsule = true;
            player.weaponCollisionState().weaponCollisionCapsule = weaponCap;
            player.weaponCollisionState().weaponModelTransform = weaponTransform;

            // Base transform from arm to weapon model space (no viewmodel config)
            glm::mat4 armToWeapon = glm::translate(glm::mat4(1.0f), handPoint) *
                glm::mat4_cast(gripRotation) * customRot *
                glm::translate(glm::mat4(1.0f), offset) *
                glm::translate(glm::mat4(1.0f), -collisionGrip);

            // Include viewmodel config and animation transforms so physics
            // recompute matches the rendered weapon position exactly.
            glm::mat4 extraTransform(1.0f);
            if (hasConfig && vmcfg && vmcfg->enabled) {
                glm::mat4 confTransform(1.0f);
                confTransform = glm::translate(confTransform, poseBaseOffset);
                confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.x), glm::vec3(1,0,0));
                confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.y), glm::vec3(0,1,0));
                confTransform = glm::rotate(confTransform, glm::radians(poseBaseRotation.z), glm::vec3(0,0,1));
                float s2 = std::max(player.sizeScale, 0.001f);
                const auto& sc2 = SizeScalingConfig::instance().data();
                confTransform = glm::scale(confTransform, poseBaseScale * sc2.scale(1.0f, sc2.weaponSizeExponent, s2));
                extraTransform = confTransform;

                if (mFireTimer > 0.0f && poseFireEnabled) {
                    float progress = 1.0f - (mFireTimer / std::max(0.01f, poseFireDuration));
                    float easeOut = 1.0f - (1.0f - progress) * (1.0f - progress);
                    glm::vec3 firePos = poseFireOffset * (1.0f - easeOut);
                    glm::vec3 fireRot = poseFireRotation * (1.0f - easeOut);
                    extraTransform = glm::translate(extraTransform, firePos);
                    extraTransform = glm::rotate(extraTransform, glm::radians(fireRot.x), glm::vec3(1,0,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(fireRot.y), glm::vec3(0,1,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(fireRot.z), glm::vec3(0,0,1));
                }
                if (poseReloadEnabled && mReloadBlendCurrent > 0.001f) {
                    float b = mReloadBlendCurrent;
                    glm::vec3 rpPos = poseReloadOffset * b;
                    glm::vec3 rpRot = poseReloadRotation * b;
                    extraTransform = glm::translate(extraTransform, rpPos);
                    extraTransform = glm::rotate(extraTransform, glm::radians(rpRot.x), glm::vec3(1,0,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(rpRot.y), glm::vec3(0,1,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(rpRot.z), glm::vec3(0,0,1));
                }
                extraTransform = glm::translate(extraTransform, mRecoilPosition);
                extraTransform = glm::rotate(extraTransform, glm::radians(mRecoilRotation.x), glm::vec3(1,0,0));
                extraTransform = glm::rotate(extraTransform, glm::radians(mRecoilRotation.y), glm::vec3(0,1,0));
                extraTransform = glm::rotate(extraTransform, glm::radians(mRecoilRotation.z), glm::vec3(0,0,1));
                if (poseAdsEnabled && mAdsBlend > 0.0001f) {
                    const glm::vec3 adsPos = poseAdsOffset * mAdsBlend;
                    const glm::vec3 adsRot = poseAdsRotation * mAdsBlend;
                    extraTransform = glm::translate(extraTransform, adsPos);
                    extraTransform = glm::rotate(extraTransform, glm::radians(adsRot.x), glm::vec3(1,0,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(adsRot.y), glm::vec3(0,1,0));
                    extraTransform = glm::rotate(extraTransform, glm::radians(adsRot.z), glm::vec3(0,0,1));
                }
            }
            player.weaponCollisionState().weaponLocalToArm = armToWeapon * extraTransform;
            player.weaponCollisionState().weaponGripLocal = colGrip;
            player.weaponCollisionState().weaponMuzzleLocal = colMuzzle;
            player.weaponCollisionState().weaponRadiusLocal = colRadius;
        } else if (world) {
            player.collision.hasWeaponCollisionCapsule = false;
            player.weaponCollisionState().weaponCollisionCapsule = Capsule{};
            player.weaponCollisionState().weaponLocalToArm = glm::mat4(1.0f);
            player.weaponCollisionState().weaponGripLocal = glm::vec3(0.0f);
            player.weaponCollisionState().weaponMuzzleLocal = glm::vec3(0.0f);
            player.weaponCollisionState().weaponRadiusLocal = 0.0f;
        }
        if (def && !def->animationProfile.empty()) {
            glm::vec3 actionRotation(0.0f), actionOffset(0.0f);
            if (const auto* moveSet = WeaponData::MeleeMoveSetRegistry::instance().get(def->id)) {
                std::string actionId = player.weaponPoseActionState;
                const WeaponData::MeleeAction* action = actionId.empty() ? nullptr : moveSet->find(actionId);
                if (!action) {
                    for (const char* suffix : {"_windup", "_active", "_recovery"}) {
                        const size_t suffixLen = std::strlen(suffix);
                        if (actionId.size() > suffixLen &&
                            actionId.compare(actionId.size() - suffixLen, suffixLen, suffix) == 0) {
                            action = moveSet->find(actionId.substr(0, actionId.size() - suffixLen));
                            if (action) break;
                        }
                    }
                }
                if (action && action->hasWeaponPose) {
                    actionRotation = action->weaponPoseRotation;
                    actionOffset = action->weaponPoseOffset;
                }
            }
            WeaponAttachmentPose attachment;
            if (resolveWeaponAttachment(*def, part, player.sizeScale, attachment,
                                        actionRotation, actionOffset)) {
                weaponTransform = attachment.world;
                muzzle = attachment.bladeTip;
                forward = glm::normalize(attachment.bladeTip - attachment.bladeBase);
                if (world) {
                    player.weaponCollisionState().weaponModelTransform = attachment.world;
                    player.weaponCollisionState().weaponLocalToArm = attachment.localToArm;
                }
            }
        }
        break;
    }

    DebugVis::recordMovement(player.pos, player.externalImpulse * 0.1f, "weapon-recoil-impulse");
    disturbance = std::max(0.0f, disturbance - dt * 8.0f);
}

void WeaponViewModel::notifyShot(const WeaponDefinition& def, bool adsHeld)
{
    if (def.recoilDefinition.enabled) {
        const auto& r = def.recoilDefinition;
        const float scale = adsHeld ? r.viewmodelAdsScale : 1.0f;
        // Viewmodel local +Y is the barrel direction, so recoil travels -Y.
        mRecoilPosition.y -= r.viewmodelBackPerShot * scale;
        mRecoilRotation += glm::vec3(
            r.viewmodelPitchPerShot,
            r.viewmodelYawPerShot,
            r.viewmodelRollPerShot) * scale;
    }
    const WeaponViewModelConfig* vmcfg = WeaponConfig::instance().get(def.id);
    const WeaponPoseDef* poseDef =
        WeaponPoseCatalog::instance().forWeapon(def.id);
    if (poseDef != nullptr && poseDef->fire.enabled)
        mFireTimer = std::max(0.01f, poseDef->fire.durationSeconds);
    else if (vmcfg && vmcfg->hasFireAnim)
        mFireTimer = vmcfg->fireAnim.duration;
}

void WeaponViewModel::clearRecoil()
{
    mRecoilPosition = glm::vec3(0.0f);
    mRecoilRotation = glm::vec3(0.0f);
}

void WeaponViewModel::render(const Camera& camera, const Player& player, int equippedSlot) const {
    if (player.equippedSlot != equippedSlot || !gRenderer || !r::worldShader().ensureLoaded() || !vao || heldMesh.verts.empty())
        return;

    auto& shader = r::worldShader();
    glm::mat4 view = camera.getView();
    glm::mat4 projection = camera.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    r::useProgram(shader.program());
    // The viewmodel shares the world shader with the player/world pass. Reset
    // every state that can discard or fade an opaque held weapon, and restore
    // GL state afterward. Without this the local body's proximity fade or a
    // previous alpha-cutoff pass can dissolve the gun.
    const auto setIntIfPresent = [&](const char* name, int value) {
        const auto loc = shader.uniform(name);
        if (loc >= 0) r::uniform1i(loc, value);
    };
    const auto setFloatIfPresent = [&](const char* name, float value) {
        const auto loc = shader.uniform(name);
        if (loc >= 0) r::uniform1f(loc, value);
    };
    setIntIfPresent("uCameraProximityFadeEnabled", 0);
    setFloatIfPresent("uAlphaCutoff", 0.0f);
    setIntIfPresent("uOpacityEnabled", 1);
    setFloatIfPresent("uOpacity", 1.0f);
    setFloatIfPresent("uCosmeticOpacity", 1.0f);
    setIntIfPresent("uUsePartModels", 0);
    setIntIfPresent("uUseInstanceModel", 0);
    setIntIfPresent("uOutlinePass", 0);
    setIntIfPresent("uDebugView", 0);
    r::pushState();
    r::disable(r::Capability::Blend);
    r::enable(r::Capability::DepthTest);
    r::depthMask(true);
    r::uniformMatrix4fv(shader.uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(shader.uniform("projection"), 1, &projection[0][0]);
    r::uniformMatrix4fv(shader.uniform("model"), 1, &weaponTransform[0][0]);
    const std::string& poseAction = player.weaponPoseActionState;
    const bool maceActivePose = player.equippedWeaponId == "mace" &&
        poseAction.size() >= 7 &&
        poseAction.compare(poseAction.size() - 7, 7, "_active") == 0;
    r::uniform1i(shader.uniform("uUseColor"), maceActivePose ? 1 : 0);
    if (maceActivePose)
        r::uniform4f(shader.uniform("uColor"), 1.0f, 1.0f, 1.0f, 1.0f);
    r::uniform1i(shader.uniform("uTex"), 0);
    r::uniform1i(shader.uniform("uCosmeticTextureEnabled"), 0);
    r::uniform1i(shader.uniform("uTexBreatheEnabled"), 0);
    r::uniform3f(shader.uniform("uTint"), mTint.r, mTint.g, mTint.b);
    if (DebugConfig::DEBUG_WEAPON_VIEWMODEL) {
        printf("[WEAPON SHADER STATE] entityId=%s weaponId=slot_%d tint=(%.2f,%.2f,%.2f) "
               "useTexture=1 useColor=0\n",
               player.username.c_str(), equippedSlot, mTint.r, mTint.g, mTint.b);
    }
    r::activeTexture(0);
    r::bindVertexArray(vao);
    for (const Mesh::Batch& batch : heldMesh.batches) {
        r::bindTexture(r::TextureTarget::Texture2D,
                       batch.texture ? batch.texture : gTextures.get("default"));
        r::drawArrays(r::Primitive::Triangles,
                      static_cast<std::int32_t>(batch.first),
                      static_cast<std::int32_t>(batch.count));
        diagRenderCountWeaponDraw();
    }
    r::bindVertexArray(0);
    r::popState();
}
