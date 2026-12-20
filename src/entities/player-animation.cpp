#include "player.h"

// 2026-11-28 M3: foot-IK axis calibration + terminal animation edit commands.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <unordered_map>

#include "animation-rotation.h"
#include "animation-clip-sampling.h"
#include "animation-overrides.h"
#include "animation-procedural.h"
#include "animation-procedural-solver.h"
#include "animation-tick-rate.h"
#include "animation-movement-state.h"
#include "debug/structured-log.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-config.h"
#include "combat/weapon-melee-config.h"
#include "config.h"
#include "entities/aimbody-config.h"
#include "entities/player-avatar-animations.h"
#include "game/resident-state-module.h"
#include "gamemode/gamemode.h"
#include "world/world.h"
#include "physics/config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "network/net_common.h"
#include "network/community-match-client.h"
#include "perf/perf-spike.h"
using namespace MimitaNet;

static bool gAnimationPriorityDebug = false;

void setAnimationPriorityDebug(bool enabled) { gAnimationPriorityDebug = enabled; }
bool animationPriorityDebug() { return gAnimationPriorityDebug; }

// Mode 2 tether: keep the rotation, saturate the local translation. tanh is
// continuous and monotonic, so small motion is almost unchanged and large
// motion approaches the budget without a snap or a per-frame branch flip.
static glm::vec3 softTetherTranslation(const glm::vec3& raw, float budget)
{
    const float len = glm::length(raw);
    if (len <= 1e-6f) return glm::vec3(0.0f);
    if (!std::isfinite(budget) || budget <= 0.0f) return glm::vec3(0.0f);
    const float outLen = budget * std::tanh(len / budget);
    return raw * (outLen / len);
}

using AnimOverlayResult = AnimSampling::OverlayResult;

// Presentation-only ADS body gesture state. Keeping it out of Player avoids a
// player.h fan-out rebuild; the key is the owning Player instance. The entries
// are bounded so long server sessions cannot grow the map without limit.
struct AdsBodyPoseState {
    float blend = 0.0f;
    bool lastWanted = false;
    uint64_t lastEmitMs = 0;
    float lastEmitBlend = -1.0f;
    std::string lastWeapon;
};
static std::unordered_map<const Player*, AdsBodyPoseState> gAdsBodyPoses;
// Presentation-only crouch socket blend per player. The capsule shrink is
// authoritative via Player::crouching; this only moves the leg socket upward
// toward mid-torso so the crouch clip does not stretch the legs.
static std::unordered_map<const Player*, float> gCrouchSocketBlends;

// Mode-wide damped follow for the normal-play absolute-arm aim correction.
// Keeping it out of Player avoids a player.h fan-out; entries are bounded and
// reset on declared boundaries. The correction is local-space, so damping it
// does not change the clip/gait pose spring or the fixed-tick authority.
struct ArmAimFollowState {
    glm::quat leftCorrection{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat rightCorrection{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat headCorrection{1.0f, 0.0f, 0.0f, 0.0f};
    bool leftValid = false;
    bool rightValid = false;
    bool headValid = false;
    float leftStepDeg = 0.0f;
    float rightStepDeg = 0.0f;
    float headStepDeg = 0.0f;
    float leftErrorDeg = 0.0f;
    float rightErrorDeg = 0.0f;
    float headErrorDeg = 0.0f;
    float leftCameraErrorDeg = 0.0f;
    float rightCameraErrorDeg = 0.0f;
    float headCameraErrorDeg = 0.0f;
    float leftPivotDeltaM = 0.0f;
    float rightPivotDeltaM = 0.0f;
    float headPivotDeltaM = 0.0f;
    float leftBlend = 1.0f;
    float rightBlend = 1.0f;
    float headBlend = 1.0f;
    float leftResponseSeconds = 0.0f;
    float rightResponseSeconds = 0.0f;
    std::uint32_t lastTick = 0;
    std::uint32_t spawnGeneration = 0;
    // Animation smoothness detectors (issue-7c963343e9bf,
    // task animation-pose-diagnostics). Measurement only: these fields are
    // never read by the pose solve and never change an applied correction.
    glm::vec3 leftLastDeltaDeg{0.0f};
    glm::vec3 rightLastDeltaDeg{0.0f};
    bool leftHasLastDelta = false;
    bool rightHasLastDelta = false;
    std::uint32_t leftReversals = 0;
    std::uint32_t rightReversals = 0;
    std::uint32_t leftWindowTick = 0;
    std::uint32_t rightWindowTick = 0;
    glm::vec3 lastCameraDir{0.0f};
    bool hasLastCameraDir = false;
    float lastCameraStepDeg = 0.0f;
    bool cameraStill = false;
    glm::vec3 lastAimDir{0.0f};
    bool hasLastAimDir = false;
    std::uint32_t aimDirStaleTicks = 0;
    std::uint64_t lastOscillationMs = 0;
    std::uint64_t lastArmSnapMs = 0;
    std::uint64_t lastTargetStaleMs = 0;
    std::uint32_t oscillationCount = 0;
    std::uint32_t armSnapCount = 0;
    std::uint32_t targetStaleCount = 0;
    std::uint32_t cameraDiagTick = 0;
    std::uint32_t validSinceTick = 0;
    float lastBodyYawDeg = 0.0f;
    bool hasLastBodyYaw = false;
    float maxReversalDeltaDeg = 0.0f;
    float leftMaxDeltaDeg = 0.0f;
    float rightMaxDeltaDeg = 0.0f;
    float leftLastLenDeg = 0.0f;
    float rightLastLenDeg = 0.0f;
    std::uint64_t lastSolveTraceMs = 0;
    float aimStepDeg = 0.0f;
    std::uint32_t clampedSteps = 0;
};
static std::unordered_map<const Player*, ArmAimFollowState> gArmAimFollow;

// Detector constants, stated once. The reversal window and tolerance come from
// the animation spec ("Arm aim stability", diagnosis contract).
static constexpr std::uint32_t kArmOscillationWindowTicks = 8;
static constexpr std::uint32_t kArmOscillationMinReversals = 3;
static constexpr float kArmOscillationToleranceDeg = 1.0f;
static constexpr float kArmOscillationMinDeltaDeg = 0.05f;
static constexpr float kCameraStillStepDeg = 0.05f;
static constexpr float kArmSnapFloorDeg = 5.0f;
// Detectors need a settled window: spawn, respawn and action boundaries are
// declared snaps by contract and must not be reported as oscillation or snap.
static constexpr std::uint32_t kArmDetectorSettleTicks = 30;
static constexpr float kTargetStaleBodyYawDeg = 0.5f;

// Bounded selector for the arm detectors. The configured diagnostic actor is
// always selected; up to four other recently active actors are selected too so
// an NPC or remote row is covered without letting a systemic defect flood the
// journal.
static bool armDetectorSelected(const std::string& actor,
                               const std::string& diagnosticActor)
{
    if (!diagnosticActor.empty() && actor == diagnosticActor)
        return true;
    static std::unordered_map<std::string, std::uint64_t> sSelected;
    constexpr std::size_t kMaxSelected = 4;
    const std::uint64_t now = nowMs();
    auto it = sSelected.find(actor);
    if (it != sSelected.end()) {
        it->second = now;
        return true;
    }
    if (sSelected.size() >= kMaxSelected) {
        auto oldest = sSelected.begin();
        for (auto iter = sSelected.begin(); iter != sSelected.end(); ++iter) {
            if (iter->second < oldest->second)
                oldest = iter;
        }
        if (now - oldest->second < 10000)
            return false;
        sSelected.erase(oldest);
    }
    sSelected[actor] = now;
    return true;
}


static float shortestAngleDeg(float from, float to)
{
    return std::fmod(to - from + 540.0f, 360.0f) - 180.0f;
}

// Shortest rotation between two unit quaternions, in degrees. The quaternion
// double cover is removed so q and -q report the same angle.
static float quatAngleDeg(const glm::quat& a, const glm::quat& b)
{
    const float d = std::clamp(std::fabs(glm::dot(a, b)), 0.0f, 1.0f);
    return glm::degrees(2.0f * std::acos(d));
}

// Rotation vector (axis * angle in degrees) for a correction delta. Used by the
// arm oscillation detector to compare successive correction directions.
static glm::vec3 quatRotationVectorDeg(const glm::quat& q)
{
    glm::quat n = glm::normalize(q);
    if (n.w < 0.0f)
        n = glm::quat(-n.w, -n.x, -n.y, -n.z);
    const float angleRad =
        2.0f * std::acos(std::clamp(n.w, -1.0f, 1.0f));
    const glm::vec3 axis(n.x, n.y, n.z);
    const float axisLen = glm::length(axis);
    if (axisLen < 1e-6f || std::fabs(angleRad) < 1e-6f)
        return glm::vec3(0.0f);
    return (axis / axisLen) * glm::degrees(angleRad);
}

static glm::quat rotationBetweenDirections(const glm::vec3& from,
                                           const glm::vec3& to)
{
    if (glm::length(from) < 1e-5f || glm::length(to) < 1e-5f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 fromN = glm::normalize(from);
    const glm::vec3 toN = glm::normalize(to);
    const float alignment = glm::clamp(glm::dot(fromN, toN), -1.0f, 1.0f);
    if (alignment < -0.9999f) {
        glm::vec3 axis = glm::cross(fromN, glm::vec3(0.0f, 0.0f, 1.0f));
        if (glm::length(axis) < 1e-4f)
            axis = glm::cross(fromN, glm::vec3(1.0f, 0.0f, 0.0f));
        return glm::length(axis) > 1e-4f
            ? glm::angleAxis(3.14159265358979323846f, glm::normalize(axis))
            : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    }
    const glm::vec3 cross = glm::cross(fromN, toN);
    return glm::normalize(glm::quat(1.0f + alignment,
                                    cross.x, cross.y, cross.z));
}

static float pointSegmentDistance(const glm::vec3& p, const glm::vec3& a,
                                  const glm::vec3& b)
{
    const glm::vec3 ab = b - a;
    const float len2 = glm::dot(ab, ab);
    if (len2 < 1e-8f)
        return glm::length(p - a);
    const float t = glm::clamp(glm::dot(p - a, ab) / len2, 0.0f, 1.0f);
    return glm::length(p - (a + ab * t));
}

// World-space hand end of a body part, matching the weapon attachment's hand
// point derivation so the ADS diagnostic measures the same geometry the
// weapon is mounted on.
static glm::vec3 bodyPartHandWorld(const Player& player, const char* name)
{
    for (const PhysicalBodyPart& part : player.physicalBody.parts) {
        if (part.name != name)
            continue;
        const glm::vec3 boundsSize = part.collider.localMax - part.collider.localMin;
        int axis = boundsSize.y > boundsSize.x ? 1 : 0;
        if (boundsSize.z > boundsSize[axis])
            axis = 2;
        glm::vec3 handPoint = (part.collider.localMin + part.collider.localMax) * 0.5f;
        const float minDistance = std::fabs(part.collider.localMin[axis]);
        const float maxDistance = std::fabs(part.collider.localMax[axis]);
        handPoint[axis] = maxDistance >= minDistance
            ? part.collider.localMax[axis] : part.collider.localMin[axis];
        return glm::vec3(part.worldTransform * glm::vec4(handPoint, 1.0f));
    }
    return glm::vec3(0.0f);
}

// Canonical base-clip hashes are cached per clip object. The registry replaces
// clip storage on reload, so the pointer naturally invalidates.
static std::unordered_map<const AnimClip*, std::string> gClipHashCache;
static const std::string& clipBaseHash(const AnimClip& clip)
{
    auto it = gClipHashCache.find(&clip);
    if (it != gClipHashCache.end())
        return it->second;
    if (gClipHashCache.size() > 128)
        gClipHashCache.clear();
    const std::string hash = AnimationOverrideRegistry::baseClipHash(clip);
    return gClipHashCache.emplace(&clip, hash).first->second;
}

// Per-tick clip sampling must not allocate. The part names point into the
// selected clip's keyframe maps, which stay alive for the whole sample.
struct AnimOverlayBuffer {
    static constexpr int kMaxParts = 64;
    struct Entry {
        const std::string* name = nullptr;
        AnimOverlayResult value;
    };
    Entry entries[kMaxParts];
    int count = 0;

    const AnimOverlayResult* find(const std::string& name) const
    {
        for (int i = 0; i < count; ++i) {
            if (*entries[i].name == name)
                return &entries[i].value;
        }
        return nullptr;
    }

    AnimOverlayResult* findMutable(const std::string& name)
    {
        for (int i = 0; i < count; ++i) {
            if (*entries[i].name == name)
                return &entries[i].value;
        }
        return nullptr;
    }

    void add(const std::string& name, const AnimOverlayResult& value)
    {
        if (count >= kMaxParts)
            return;
        entries[count++] = {&name, value};
    }
};

static glm::mat4 poseMatrix(const ProceduralPose& pose)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), pose.translation);
    m = glm::rotate(m, glm::radians(pose.rotationEuler.x), glm::vec3(1, 0, 0));
    m = glm::rotate(m, glm::radians(pose.rotationEuler.y), glm::vec3(0, 1, 0));
    m = glm::rotate(m, glm::radians(pose.rotationEuler.z), glm::vec3(0, 0, 1));
    m = glm::scale(m, pose.scale);
    return m;
}

static float mapRuntimeTickToAuthoredTick(const AnimClip& clip, float runtimeTick)
{
    if (!clip.hasMeleePhaseTimeline)
        return runtimeTick;

    for (std::size_t phase = 0; phase < 3; ++phase) {
        const float runtimeStart = (float)clip.phaseTicks[phase];
        const float runtimeEnd = (float)clip.phaseTicks[phase + 1];
        if (runtimeTick < runtimeEnd || phase == 2) {
            const float sourceStart = (float)clip.phaseSourceTicks[phase];
            const float sourceEnd = (float)clip.phaseSourceTicks[phase + 1];
            const float amount = std::clamp(
                (runtimeTick - runtimeStart) / (runtimeEnd - runtimeStart), 0.0f, 1.0f);
            return sourceStart + (sourceEnd - sourceStart) * amount;
        }
    }
    return runtimeTick;
}

static glm::vec3 springVec3(SpringState& spring, const glm::vec3& target, float stiffness, float damping, float dt)
{
    float safeDt = std::min(dt, 0.05f);
    glm::vec3 acceleration = (target - spring.value) * stiffness - spring.velocity * damping;
    spring.velocity += acceleration * safeDt;
    spring.value += spring.velocity * safeDt;
    return spring.value;
}

static float interpolateAnimClip(
    const AnimClip& clip, float timeSeconds, AnimOverlayBuffer& result,
    float speedScale = 1.0f,
    float forcedLoopedTick = -1.0f, float forcedSampleDurationTicks = -1.0f)
{
    if (clip.keyframes.empty()) return 0.0f;

    const float loopedTick = AnimSampling::sampleTick(
        clip, timeSeconds, speedScale, forcedLoopedTick,
        forcedSampleDurationTicks);

    const std::string* names[AnimOverlayBuffer::kMaxParts];
    const int count = AnimSampling::partNamesAtTick(
        clip, loopedTick, names, AnimOverlayBuffer::kMaxParts);
    for (int i = 0; i < count; ++i) {
        AnimSampling::Sample sample;
        if (!AnimSampling::samplePart(clip, *names[i], loopedTick, sample))
            continue;
        AnimOverlayResult overlay;
        overlay.translation = sample.translation;
        // Canonical quaternion channels interpolate with shortest-arc SLERP.
        overlay.rotation = AnimRotation::eulerXyzDegreesFromQuat(sample.rotation);
        overlay.scale = sample.scale;
        result.add(*names[i], overlay);
    }
    return loopedTick;
}

void Player::playOneShot(const std::string& clip, bool loop)
{
    if (clip.empty())
        return;
    lockedClip = clip;
    lockedClipTime = 0.0f;
    lockedClipLoop = loop;
    lockedClipPhaseTick = 0;
    lockedClipPhaseTicks = 0;
    lockedClipSampleTick = -1;
}

void Player::playOneShotPhase(const std::string& clip, int phaseTick, int phaseTicks)
{
    if (clip.empty() || phaseTicks <= 0)
        return;
    lockedClip = clip;
    lockedClipTime = 0.0f;
    // Phase clips are held until the action owner clears or replaces them; the
    // pose is sampled from the phase progress, not from elapsed time.
    lockedClipLoop = true;
    lockedClipPhaseTick = std::max(0, phaseTick);
    lockedClipPhaseTicks = phaseTicks;
    lockedClipSampleTick = -1;
}

void Player::playOneShotAtTick(const std::string& clip, int clipTick)
{
    if (clip.empty()) return;
    if (lockedClip != clip) lockedClipTime = 0.0f;
    lockedClip = clip;
    lockedClipLoop = true; // The action owner clears it at the exclusive end marker.
    lockedClipPhaseTick = 0;
    lockedClipPhaseTicks = 0;
    lockedClipSampleTick = std::max(0, clipTick);
}

bool Player::usesMeleeAuthoredPose() const
{
    const WeaponDefinition* def = hasValidWeapon
        ? WeaponRegistry::instance().get(equippedWeaponId) : nullptr;
    if (dead && def && def->behaviorType != WeaponBehaviorType::Melee) return false;
    if (!def) return false;
    if (!def->animationProfile.empty()) {
        const AvatarAnimationSet* profile = AvatarAnimationRegistry::instance().getAnimationSet(
            "profile:" + def->animationProfile, (uint32_t)movementSimulationTick);
        return profile && profile->valid && profile->authoredOnly;
    }
    return WeaponData::MeleeMoveSetRegistry::instance().get(def->id) != nullptr;
}

static void applyAxisLocks(ProceduralPose& pose, const std::string& partName)
{
    auto it = gPlayerProcedural.axisLocks.find(partName);
    if (it == gPlayerProcedural.axisLocks.end()) return;
    if (!it->second.x) pose.rotationEuler.x = 0.0f;
    if (!it->second.y) pose.rotationEuler.y = 0.0f;
    if (!it->second.z) pose.rotationEuler.z = 0.0f;
}

void Player::updateProceduralAnimation(float dt, const glm::vec3& camForward, const glm::vec3& camPos, bool movementPressed)
{
    MIMITA_PERF_SCOPE("PlayerAnimation");
    updatePlayerProceduralHotReload(dt);
    AimBodyConfig::instance().pollReload();

    {
        static uint64_t lastPoseProbeMs = 0;
        const uint64_t nowP = nowMs();
        if (nowP - lastPoseProbeMs >= 1000) {
            lastPoseProbeMs = nowP;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.melee.pose_probe", avatarName().empty() ? username : avatarName(),
                "animation pose probe", (uint32_t)movementSimulationTick,
                {{"actor", username}, {"avatar", avatarName()},
                 {"mode", MimitaNet::CommunityMatchClient::instance().mode()},
                 {"authored_only", animationSet ? animationSet->authoredOnly : false},
                 {"set_valid", animationSet ? animationSet->valid : false},
                 {"runtime_count", weaponRuntimes.size()},
                 {"uses_melee_authored", usesMeleeAuthoredPose()},
                 {"crouching", crouching},
                 {"on_ground", ground.onGround},
                 {"stable_on_ground", ground.stableOnGround},
                 {"ragdoll_active", ragdollModeActive},
                 {"procedural_frozen", proceduralFrozen}});
        }
    }

    // Explicitly authored-only profiles suppress procedural and hybrid-body
    // pose layers. Shared weapon clips can instead layer over avatar movement.
    // See docs/specs/gamemodes/supersmashbrosmelee.md §57 and the "Exclusive
    // authored-pose policy" in docs/specs/animations/animations.md.
    const bool meleeExclusivePose = usesMeleeAuthoredPose();

    if (perfectPoseSkeleton.nodes.empty() ||
        perfectPoseSkeleton.restLocalTransforms.size() != perfectPoseSkeleton.nodes.size())
    {
        static uint64_t lastAnimEarlySkelLogMs = 0;
        uint64_t nowSkel = nowMs();
        if (nowSkel - lastAnimEarlySkelLogMs >= 1000)
        {
            Debug::warn(Debug::Category::Animation,
                "[ANIM EARLY RETURN] player=%s reason=invalid-skeleton "
                "modelLoaded=%d nodes=%zu restTransforms=%zu physicalParts=%zu "
                "movementPressed=%d\n",
                username.c_str(), (int)modelLoaded,
                perfectPoseSkeleton.nodes.size(),
                perfectPoseSkeleton.restLocalTransforms.size(),
                physicalBody.parts.size(),
                (int)movementPressed);
            lastAnimEarlySkelLogMs = nowSkel;
        }
        return;
    }
    if (proceduralFrozen && !meleeExclusivePose) {
        updateModelWorldTransforms();
        static uint64_t lastAnimEarlyFrozenLogMs = 0;
        uint64_t nowFrozen = nowMs();
        if (nowFrozen - lastAnimEarlyFrozenLogMs >= 1000)
        {
            Debug::warn(Debug::Category::Animation,
                "[ANIM EARLY RETURN] player=%s reason=procedural-frozen "
                "freezeActive=%d networkStateFlags=0x%04x movementPressed=%d\n",
                username.c_str(), (int)freeze.freezeActive,
                (unsigned)networkStateFlags, (int)movementPressed);
            lastAnimEarlyFrozenLogMs = nowFrozen;
        }
        return;
    }
    if (ragdollModeActive && !meleeExclusivePose) {
        updateModelWorldTransforms();
        return;
    }

    static bool loggedSkeleton = false;
    if (!loggedSkeleton) {
        loggedSkeleton = true;
        Debug::log(Debug::Category::Animation,
            "[ANIM PROFILE] entity=%s single global animation profile (gPlayerProcedural) nodes=%zu bodyParts=%zu\n",
            username.c_str(), perfectPoseSkeleton.nodes.size(), physicalBody.parts.size());
        for (const PhysicalBodyPart& bp : physicalBody.parts) {
            Debug::log(Debug::Category::Animation,
                "[ANIM BONE] %s -> nodeIndex=%d name=%s\n",
                bp.name.c_str(), bp.nodeIndex,
                bp.nodeIndex >= 0 && bp.nodeIndex < (int)perfectPoseSkeleton.nodes.size()
                    ? perfectPoseSkeleton.nodes[bp.nodeIndex].name.c_str() : "INVALID");
        }
    }

    if (glm::length(camForward) > 0.001f) {
        aimDirection = glm::normalize(camForward);
        aimPosition = camPos;
        hasAimData = true;
    }

    syncLegacyStateToLayers();
    const AnimationProceduralProfile& proceduralProfile =
        AnimationProceduralConfig::instance().forAvatar(avatarName());
    const World* proceduralWorld = mimita::game::worldPtr();
    weaponSwayTime += dt;

    glm::vec2 planarVel = glm::vec2(vel.x, vel.y);
    float speed = glm::length(planarVel);
    float move01 = std::min(speed / std::max(PHYS.moveSpeed, 0.001f), 1.6f);
    previousProceduralVelocity = vel;

    // === ANIMATION STATE MACHINE ===
    // Resolve the per-avatar rig + animation set (falls back to the global
    // profile in gPlayerProcedural). See docs/specs/animations/animations.md.
    if (avatarName() != mResolvedAnimAvatar) {
        mResolvedAnimAvatar = avatarName();
        animationSet = nullptr;
        rig = AvatarRig{};
        if (!mResolvedAnimAvatar.empty()) {
            animationSet = AvatarAnimationRegistry::instance()
                               .getAnimationSet(mResolvedAnimAvatar,
                                                (std::uint32_t)movementSimulationTick);
            const AvatarRig* r = AvatarAnimationRegistry::instance()
                                     .getRig(mResolvedAnimAvatar);
            if (r) rig = *r;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "anim.set.bound", mResolvedAnimAvatar,
            "player bound to avatar animation set",
            (uint32_t)movementSimulationTick,
            {{"avatar", mResolvedAnimAvatar},
             {"set_valid", animationSet && animationSet->valid},
             {"clip_count", animationSet ? animationSet->clips.size() : 0},
             {"has_rig", rig.present},
             {"rig_parts", rig.parts.size()},
             {"movement_mode", rig.movement.mode}},
            __FILE__, __LINE__, __FUNCTION__);
    } else if (!mResolvedAnimAvatar.empty()) {
        // pollReload marks changed entries stale; asking again parses and swaps
        // the set while keeping the cache address held by this Player valid.
        animationSet = AvatarAnimationRegistry::instance()
                           .getAnimationSet(mResolvedAnimAvatar,
                                            (std::uint32_t)movementSimulationTick);
    }

    const WeaponDefinition* animationWeapon = hasValidWeapon
        ? WeaponRegistry::instance().get(equippedWeaponId) : nullptr;
    const bool weaponAttackPoseActive = !weaponPoseActionState.empty() ||
        (!lockedClip.empty() &&
         (lockedClipPhaseTicks > 0 || lockedClipSampleTick >= 0));
    const bool preserveAttackOnDamage = animationWeapon &&
        animationWeapon->damageAnimationMode == 1 &&
        weaponAttackPoseActive;
    // NPC-only opt-in: one authored clip tick per fixed simulation tick at the
    // 60 Hz authored rate, independent of movement speed and per-clip playback
    // multipliers. The authored rate is applied separately from the simulation
    // rate by AnimTick.
    const bool npcTickLocked = isNpcActor && animationSet && animationSet->valid &&
                               animationSet->npcTickLocked;    const AvatarAnimationSet* weaponAnimationSet = animationWeapon &&
        !animationWeapon->animationProfile.empty()
        ? AvatarAnimationRegistry::instance().getAnimationSet(
            "profile:" + animationWeapon->animationProfile, (uint32_t)movementSimulationTick)
        : nullptr;
    auto clipFromAvatar = [&](const std::string& name) -> bool {
        if (weaponAnimationSet && weaponAnimationSet->valid &&
            weaponAnimationSet->clips.count(name)) return true;
        return animationSet && animationSet->valid &&
               animationSet->clips.find(name) != animationSet->clips.end();
    };
    auto findClip = [&](const std::string& name) -> const AnimClip* {
        if (name.empty()) return nullptr;
        if (weaponAnimationSet && weaponAnimationSet->valid) {
            auto it = weaponAnimationSet->clips.find(name);
            if (it != weaponAnimationSet->clips.end()) return &it->second;
        }
        if (animationSet && animationSet->valid && animationSet->clips.count(name))
            return &animationSet->clips.find(name)->second;
        // Melee exclusive: never fall through to the global profile or another
        // animation set. A missing clip uses this profile's configured fallback
        // (handled by the caller) instead.
        if (meleeExclusivePose)
            return nullptr;
        auto it = gPlayerProcedural.layers.animations.find(name);
        return it != gPlayerProcedural.layers.animations.end() ? &it->second : nullptr;
    };

    // Weapon profiles supply attack clips. Avatar profiles remain the owner of
    // locomotion, landing, and other movement states unless no avatar profile
    // is available.
    const AvatarStateMap* sm = animationSet && animationSet->valid
        ? &animationSet->states : (weaponAnimationSet && weaponAnimationSet->valid)
        ? &weaponAnimationSet->states : nullptr;
    auto locomotionClip = [&]() -> std::string {
        if (!sm) return "walk";
        const std::string& mode = rig.movement.mode;
        if (mode == "fly") return sm->fly;
        if (mode == "crawl") return sm->crawl;
        if (mode == "swim") return sm->swim;
        return sm->walk;
    };
    auto defaultClip = [&]() -> std::string {
        // A held tool may supply the actor's base idle pose. Movement states
        // still come from the avatar profile and can use the legacy arm overlay.
        if (weaponAnimationSet && weaponAnimationSet->valid &&
            weaponAnimationSet->clips.count(weaponAnimationSet->states.def))
            return weaponAnimationSet->states.def;
        return sm ? sm->def : "idle";
    };

    // One-shot lock (attack/hurt/death) owns the pose while it plays.
    if (!lockedClip.empty()) {
        const AnimClip* lc = findClip(lockedClip);
        if (!lc) {
            if (meleeExclusivePose) {
                const std::string fallback = sm ? sm->def : "idle";
                static uint64_t lastMeleeMissingClipMs = 0;
                const uint64_t nowMissing = nowMs();
                if (nowMissing - lastMeleeMissingClipMs >= 1000) {
                    lastMeleeMissingClipMs = nowMissing;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Avatar, StructuredLevel::Errors,
                        "anim.melee.clip_missing", avatarName(),
                        "Melee clip missing; using profile fallback", 0,
                        {{"avatar", avatarName()}, {"missing_clip", lockedClip},
                         {"fallback_clip", fallback}, {"mode", "ssbm"}});
                }
                lockedClip = (fallback != lockedClip && clipFromAvatar(fallback))
                    ? fallback : std::string();
            } else {
                lockedClip.clear();
            }
            lockedClipPhaseTick = 0;
            lockedClipPhaseTicks = 0;
            lockedClipSampleTick = -1;
        } else if (lockedClipPhaseTicks <= 0 && lockedClipSampleTick < 0) {
            // Time-driven one-shot. Phase-driven clips are held by the action
            // owner and are not auto-cleared by elapsed time.
            lockedClipTime += dt;
            const float speed = npcTickLocked ? 1.0f
                : std::max(0.01f, lc->speedMultiplier);
            const float holdSeconds = lc->lockTicks > 0
                ? AnimTick::simTicksToSeconds((float)lc->lockTicks)
                : AnimTick::authoredTicksToSeconds(
                      (float)std::max(1, lc->durationTicks)) / speed;
            if (!lockedClipLoop && lockedClipTime >= holdSeconds) {
                lockedClip.clear();
            }
        }
    }

    const AnimClip* locoClip = findClip(locomotionClip());
    bool locoInputTriggered = locoClip ? locoClip->inputTriggered : false;
    bool nowMoving = locoInputTriggered ? movementPressed : (move01 >= 0.01f);
    previousMove01 = move01;

    // Landing is a low-priority pose: it plays only while standing still and
    // never blocks walking/running. Moving clears it immediately.
    const AnimClip* landingClip = sm ? findClip(sm->land) : nullptr;
    const float landingDuration = landingClip
        ? AnimTick::authoredTicksToSeconds(
              (float)std::max(1, landingClip->durationTicks))
        : 0.12f;
    if (nowMoving) {
        landAnimTimer = 0.0f;
    } else if (ground.didLand) {
        landAnimTimer = landingDuration;
    } else {
        landAnimTimer = std::max(0.0f, landAnimTimer - dt);
    }

    // Authored action triggers. Timers hold the one-shot pose for its clip
    // duration; the procedural overlays are suppressed while an authored clip
    // owns the state (see below).
    auto clipDurationSeconds = [&](const std::string& clipName) -> float {
        const AnimClip* c = findClip(clipName);
        if (!c) return 0.0f;
        if (c->lockTicks > 0)
            return AnimTick::simTicksToSeconds((float)c->lockTicks);
        return AnimTick::authoredTicksToSeconds(
                   (float)std::max(1, c->durationTicks)) /
            (npcTickLocked ? 1.0f
                           : std::max(0.01f, c->speedMultiplier));
    };
    const std::string dashClipName = sm
        ? (sm->dash.empty() ? "dash" : sm->dash) : std::string();
    const std::string downDashClipName = sm
        ? (sm->downDash.empty() ? "downDash" : sm->downDash) : std::string();
    if (dash.didDash && !dashClipName.empty()) {
        dashAnimTimer = clipDurationSeconds(dashClipName);
        if (dashAnimTimer <= 0.0f) {
            static uint64_t lastDashMissingMs = 0;
            const uint64_t nowDash = nowMs();
            if (nowDash - lastDashMissingMs >= 1000) {
                lastDashMissingMs = nowDash;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Errors,
                    "anim.dash.clip_missing", avatarName(),
                    "dash state has no clip; holding a short fallback window",
                    (uint32_t)movementSimulationTick,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"clip", dashClipName},
                     {"weapon", equippedWeaponId}});
            }
            dashAnimTimer = 0.15f;
        }
    } else {
        dashAnimTimer = std::max(0.0f, dashAnimTimer - dt);
    }
    if (dash.didDownDash && !downDashClipName.empty()) {
        downDashAnimTimer = clipDurationSeconds(downDashClipName);
        if (downDashAnimTimer <= 0.0f)
            downDashAnimTimer = 0.15f;
    } else {
        downDashAnimTimer = std::max(0.0f, downDashAnimTimer - dt);
    }
    knockbackAnimTimer = std::max(0.0f, knockbackAnimTimer - dt);

    if (crouching != animPrevCrouching) {
        // A new crouch transition supersedes a landing presentation.
        landAnimTimer = 0.0f;
        const std::string crouchClip = sm
            ? (crouching ? sm->crouchIn : sm->crouchOut) : std::string();
        crouchAnimTimer = crouchClip.empty() ? 0.0f : clipDurationSeconds(crouchClip);
        crouchAnimInto = crouching;
        animPrevCrouching = crouching;
    } else {
        crouchAnimTimer = std::max(0.0f, crouchAnimTimer - dt);
    }
    // Crouch-in/out are transitions for a stationary stance. Moving or taking
    // off immediately selects the new movement pose instead of finishing them.
    if (nowMoving || !ground.stableOnGround)
        crouchAnimTimer = 0.0f;

    // Tool equip clip (owned by the weapon animation profile).
    const WeaponRuntime* preRuntime = nullptr;
    auto preRuntimeIt = weaponRuntimes.find(equippedWeaponId);
    if (preRuntimeIt != weaponRuntimes.end())
        preRuntime = &preRuntimeIt->second;
    if (preRuntime) {
        auto equipIt = preRuntime->customFloats.find("equipTimer");
        if (equipIt != preRuntime->customFloats.end() && equipIt->second > 0.0f)
            equipAnimTimer = std::max(equipAnimTimer, 0.05f);
    }
    equipAnimTimer = std::max(0.0f, equipAnimTimer - dt);

    // Hit reaction: percent damage (Melee), local takeDamage, and replicated
    // health drops all feed the configured hurt tier. The health path makes
    // remote players and NPC replicas animate hurt without a local damage call.
    if (animPrevHp >= 0 && currentHp < animPrevHp) {
        const int damage = animPrevHp - currentHp;
        const AnimationRuntimeSettings& hs = animationRuntimeSettings();
        int tier = 3;
        if (hs.hurtTierMode == 1) {
            const float pct = 100.0f * (float)damage / (float)std::max(1, maxHp);
            tier = pct <= hs.hurtPercentSmallMax ? 1
                 : pct <= hs.hurtPercentNormalMax ? 2 : 3;
        } else {
            tier = damage <= hs.hurtFixedSmallMax ? 1
                 : damage <= hs.hurtFixedNormalMax ? 2 : 3;
        }
        pendingHurtTier = std::max(pendingHurtTier, tier);
    }
    animPrevHp = currentHp;
    if (percent > animPrevPercent + 0.5f)
        pendingHurtTier = std::max(pendingHurtTier, 2);
    animPrevPercent = percent;
    if (!preserveAttackOnDamage && animationWeapon &&
        animationWeapon->damageAnimationMode == 2 &&
        pendingHurtTier > 0 && weaponAttackPoseActive &&
        !lockedClip.empty() && !dead) {
        // The hurt clip must replace a locked attack on the damage tick.
        // The action owner will cancel its timeline on the next fixed tick.
        clearOneShot();
    }
    std::string activeHurtClip;
    if (preserveAttackOnDamage) {
        // Consume damage reactions during this attack; never replay one after it ends.
        pendingHurtTier = 0;
        hurtTimer = 0.0f;
    } else if (sm && pendingHurtTier > 0) {
        if (pendingHurtTier == 1) activeHurtClip = sm->hurtSmall;
        else if (pendingHurtTier == 2) activeHurtClip = sm->hurtNormal;
        else activeHurtClip = sm->hurtLarge;
        if (activeHurtClip.empty()) activeHurtClip = sm->hurt;
        if (!activeHurtClip.empty() && findClip(activeHurtClip))
            hurtTimer = clipDurationSeconds(activeHurtClip);
        pendingHurtTier = 0;
    }
    hurtTimer = std::max(0.0f, hurtTimer - dt);

    // Respawn: play the `respawn` clip briefly on a dead->alive transition
    // (reuses the existing respawn lifecycle; the client sees dead flip to false).
    if (!dead && animPrevDead)
        respawnAnimTimer = 0.30f;
    else
        respawnAnimTimer = std::max(0.0f, respawnAnimTimer - dt);
    animPrevDead = dead;
    const AnimationRuntimeSettings& animSettings = animationRuntimeSettings();

    // Crouch socket blend. The torso socket stays fixed; only the leg sockets
    // lift toward mid-torso, configurable in animation settings.
    float& crouchSocketBlend = gCrouchSocketBlends[this];
    {
        const float target = crouching ? 1.0f : 0.0f;
        const float blendSeconds = animSettings.crouchSocketBlendSeconds;
        const float rate = blendSeconds > 0.0001f ? dt / blendSeconds : 1.0f;
        crouchSocketBlend += glm::clamp(target - crouchSocketBlend, -rate, rate);
        crouchSocketBlend = glm::clamp(crouchSocketBlend, 0.0f, 1.0f);
    }

    // Death is a hard animation reset: discard the interrupted action and all
    // transient state so no weapon/reload/dash pose can resume during this life.
    if (dead) {
        clearOneShot();
        hurtTimer = 0.0f;
        landAnimTimer = 0.0f;
        respawnAnimTimer = 0.0f;
        dashAnimTimer = 0.0f;
        downDashAnimTimer = 0.0f;
        knockbackAnimTimer = 0.0f;
        crouchAnimTimer = 0.0f;
        equipAnimTimer = 0.0f;
        authoredDeathTimer = 0.0f;
        authoredDeathActive = false;
        dashPoseTimer = -1.0f;
        freezePoseTimer = -1.0f;
    }

    authoredDeathTimer = 0.0f;
    authoredDeathActive = false;

    std::string activeAnim = currentAnimName;
    nlohmann::json candidateJson;
    if (gAnimationPriorityDebug)
        candidateJson = nlohmann::json::array();
    std::string selectedState;
    int selectedPriority = -1;
    if (!lockedClip.empty()) {
        activeAnim = lockedClip;
        selectedState = "locked";
        selectedPriority = animationStatePriority("locked");
    } else if (sm) {
        MIMITA_PERF_SCOPE("AnimStateSelect");
        // Candidate scoring makes the JSON priorities authoritative. Ties keep
        // the earlier candidate, so set order still acts as a stable fallback.
        struct StateCandidate {
            std::string state;
            std::string clip;
            int priority = 0;
        };
        StateCandidate candidates[24];
        int candidateCount = 0;
        const auto& statePriorities =
            animationRuntimeSettings().statePriorities;
        auto statePriority = [&](const char* state) {
            const auto it = statePriorities.find(state);
            return it != statePriorities.end() ? it->second : 0;
        };
        auto addCandidate = [&](const char* state, const std::string& clip,
                                bool eligible) {
            if (candidateCount >= 24) return;
            const AnimClip* c = clip.empty() ? nullptr : findClip(clip);
            const int priority = statePriority(state) + (c ? c->priority : 0);
            if (gAnimationPriorityDebug) {
                candidateJson.push_back({{"state", state}, {"clip", clip},
                    {"priority", priority}, {"eligible", eligible},
                    {"clip_found", c != nullptr}});
            }
            if (!eligible || !c) return;
            candidates[candidateCount++] = {state, clip, priority};
        };

        const bool airborne = !ground.stableOnGround;
    // Landing is a one-time presentation of the grounded landing state. Any
    // move or renewed airborne state supersedes it instead of letting it
    // reappear later when movement stops.
    if (nowMoving || airborne)
        landAnimTimer = 0.0f;
        const bool preferRun = !sm->run.empty() && currentAnimName == sm->run;
        const AnimationMovementState movementState = resolveAnimationMovementState(
            speed, vel.z, ground.stableOnGround, crouching, nowMoving, preferRun);
        const std::string airFallback = !sm->fall.empty()
            ? sm->fall
            : (!sm->jump.empty() ? sm->jump : locomotionClip());
        addCandidate("death", std::string(), authoredDeathActive);
        addCandidate("respawn", sm->respawn, respawnAnimTimer > 0.0f);
        addCandidate("hurt", activeHurtClip, hurtTimer > 0.0f);
        addCandidate("freeze", sm->freeze, freeze.freezeActive || freeze.didFreeze);
        addCandidate("downDash", downDashClipName, downDashAnimTimer > 0.0f);
        addCandidate("dash", dashClipName, dashAnimTimer > 0.0f);
        addCandidate("knockback", sm->knockback, knockbackAnimTimer > 0.0f);
        const bool landingActive = ground.stableOnGround && !nowMoving &&
                                   landAnimTimer > 0.0f && !sm->land.empty();
        if (landingActive) {
            addCandidate("land", sm->land, true);
        } else {
            switch (movementState) {
                case AnimationMovementState::Idle:
                    addCandidate("idle", defaultClip(), true);
                    break;
                case AnimationMovementState::Walk:
                    addCandidate("walk", locomotionClip(), true);
                    break;
                case AnimationMovementState::Run:
                    addCandidate("run", sm->run.empty() ? locomotionClip() : sm->run, true);
                    break;
                case AnimationMovementState::Crouch: {
                    const std::string clip = crouchAnimTimer > 0.0f
                        ? (crouchAnimInto ? sm->crouchIn : sm->crouchOut)
                        : sm->crouch;
                    addCandidate("crouch", clip, !clip.empty());
                    break;
                }
                case AnimationMovementState::CrouchWalk: {
                    std::string clip = sm->crouchWalk.empty()
                        ? locomotionClip() : sm->crouchWalk;
                    if (!findClip(clip)) clip = locomotionClip();
                    addCandidate("crouchWalk", clip, true);
                    break;
                }
                case AnimationMovementState::Jump:
                    addCandidate("jump", sm->jump.empty() ? airFallback : sm->jump, true);
                    break;
                case AnimationMovementState::Fall:
                    addCandidate("fall", airFallback, airborne);
                    break;
            }
        }
        if (equipAnimTimer > 0.0f) {
            const std::string equipClip = weaponAnimationSet && weaponAnimationSet->valid
                ? weaponAnimationSet->states.equip : sm->equip;
            addCandidate("attack", equipClip, !equipClip.empty());
        }

        for (int i = 0; i < candidateCount; ++i) {
            if (candidates[i].priority > selectedPriority) {
                selectedPriority = candidates[i].priority;
                selectedState = candidates[i].state;
                activeAnim = candidates[i].clip;
            }
        }
        if (selectedPriority < 0) {
            selectedState = "idle_fallback";
            selectedPriority = animationStatePriority("idle");
            activeAnim = defaultClip();
        }
    } else if (nowMoving) {
        activeAnim = locomotionClip();
    } else if (currentAnimName != defaultClip()) {
        const AnimClip* cur = findClip(currentAnimName);
        const bool returnToIdle =
            cur && cur->tickBasedReturnToIdle && findClip("return_to_idle") &&
            currentAnimName != "return_to_idle";
        if (returnToIdle) {
            activeAnim = "return_to_idle";
        } else if (currentAnimName == "return_to_idle") {
            const AnimClip* rc = findClip("return_to_idle");
            activeAnim = (rc && animStateTime <
                    AnimTick::authoredTicksToSeconds((float)rc->durationTicks))
                ? "return_to_idle" : defaultClip();
        } else {
            activeAnim = defaultClip();
        }
    }

    // While dead, the idle/default clip is the sole selected animation state.
    // This also overrides locked clips and death/hurt candidates on remote actors.
    if (dead) {
        activeAnim = defaultClip();
        selectedState = "idle";
        selectedPriority = animationStatePriority("idle");
    }

    if (gAnimationPriorityDebug) {
        static uint64_t lastPriorityLogMs = 0;
        const uint64_t nowPriority = nowMs();
        if (activeAnim != currentAnimName || nowPriority - lastPriorityLogMs >= 1000) {
            lastPriorityLogMs = nowPriority;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.priority", avatarName().empty() ? username : avatarName(),
                "animation candidate priorities and selected state",
                (uint32_t)movementSimulationTick,
                {{"actor", username}, {"avatar", avatarName()},
                 {"weapon", equippedWeaponId}, {"weapon_equipped", hasValidWeapon},
                 {"selected_state", selectedState}, {"selected_priority", selectedPriority},
                 {"selected_clip", activeAnim}, {"current_clip", currentAnimName},
                 {"locked_clip", lockedClip}, {"locked_clip_time", lockedClipTime},
                 {"locked_clip_sample_tick", lockedClipSampleTick},
                 {"weapon_pose_action", weaponPoseActionState},
                 {"dash_timer", dashAnimTimer}, {"downdash_timer", downDashAnimTimer},
                 {"hurt_timer", hurtTimer}, {"land_timer", landAnimTimer},
                 {"crouch_timer", crouchAnimTimer}, {"equip_timer", equipAnimTimer},
                 {"on_ground", ground.onGround},
                 {"stable_on_ground", ground.stableOnGround},
                 {"moving", nowMoving}, {"move01", move01},
                 {"velocity", {vel.x, vel.y, vel.z}},
                 {"candidates", candidateJson}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    {
        static uint64_t lastAnimStateLogMs = 0;
        uint64_t nowAnim = nowMs();
        if (nowAnim - lastAnimStateLogMs >= 1000)
        {
            DBG(Animation, "player=%s movementPressed=%d locoInputTriggered=%d "
                "speed=%.2f move01=%.3f nowMoving=%d currentAnim=%s activeAnim=%s "
                "animStateTimeBefore=%.3f",
                username.c_str(), (int)movementPressed, (int)locoInputTriggered,
                speed, move01, (int)nowMoving,
                currentAnimName.c_str(), activeAnim.c_str(), animStateTime);
            lastAnimStateLogMs = nowAnim;
        }
    }

    if (activeAnim != currentAnimName) {
        const std::string prevAnim = currentAnimName;
        currentAnimName = activeAnim;
        const bool restartLanding = ground.didLand && lockedClip.empty() && sm &&
                                    activeAnim == sm->land;
        // The transition tick itself samples the first landing pose (tick 0).
        animStateTime = restartLanding ? -dt : 0.0f;

        const std::string logActor = avatarName().empty() ? username : avatarName();
        struct ChangeLogState {
            uint64_t lastMs = 0;
            uint32_t suppressed = 0;
        };
        static std::unordered_map<std::string, ChangeLogState> changeLogs;
        ChangeLogState& logState = changeLogs[logActor];
        const uint64_t nowChange = nowMs();
        const bool writeChange =
            logState.lastMs == 0 || nowChange - logState.lastMs >= 250;
        if (writeChange) {
        nlohmann::json stateFields = {
             {"avatar", avatarName()},
             {"from", prevAnim}, {"to", activeAnim},
             {"suppressed_since_last", logState.suppressed},
             {"selected_state", selectedState},
             {"selected_priority", selectedPriority},
             {"aim_layer", [&]() {
                 const AnimClip* selected = findClip(activeAnim);
                 return selected && selected->aimLayer;
             }()},
             {"moving", nowMoving},
             {"movement_mode", rig.movement.mode},
             {"animation_source", !lockedClip.empty() ? "locked_clip" :
                                  (sm && meleeExclusivePose ? "melee_locomotion" : "locomotion")},
             {"locked_clip", lockedClip},
             {"on_ground", ground.onGround},
             {"stable_on_ground", ground.stableOnGround},
             {"crouching", crouching},
             {"move01", move01},
             {"velocity", {vel.x, vel.y, vel.z}}};
        // Candidate arrays are large and hot; keep them behind the explicit
        // priority-debug switch so normal play does not pay JSON/log cost.
        if (gAnimationPriorityDebug)
            stateFields["candidates"] = candidateJson;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "anim.state.changed", logActor,
            "animation state changed",
            (uint32_t)movementSimulationTick, stateFields,
            __FILE__, __LINE__, __FUNCTION__);
        logState.lastMs = nowChange;
        logState.suppressed = 0;
        } else {
            ++logState.suppressed;
        }

        if (meleeExclusivePose && lockedClip.empty()) {
            struct FlapWindow {
                uint64_t lastMs = 0;
                uint32_t changes = 0;
                std::string pair;
            };
            static std::unordered_map<std::string, FlapWindow> windows;
            const std::string& key = username.empty() ? avatarName() : username;
            FlapWindow& window = windows[key];
            const uint64_t nowFlap = nowMs();
            const std::string pair = prevAnim + "->" + activeAnim;
            if (nowFlap - window.lastMs <= 500 && window.pair == pair)
                ++window.changes;
            else
                window.changes = 1;
            window.lastMs = nowFlap;
            window.pair = pair;
            if (window.changes == 4) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Errors,
                    "anim.melee.state_flap", avatarName(),
                    "Melee animation state changed repeatedly within 500ms",
                    (uint32_t)movementSimulationTick,
                    {{"actor", username}, {"from", prevAnim}, {"to", activeAnim},
                     {"changes_in_window", window.changes},
                     {"on_ground", ground.onGround},
                     {"stable_on_ground", ground.stableOnGround},
                     {"crouching", crouching},
                     {"velocity", {vel.x, vel.y, vel.z}}});
            }
        }
    } else if (ground.didLand && lockedClip.empty() && sm &&
               activeAnim == sm->land) {
        // A second landing can occur before the prior landing clip changes
        // state. Retrigger that same clip from tick 0 instead of leaving it
        // clamped at its final pose.
        animStateTime = -dt;
    }

    animStateTime += dt;

    // Bounded evidence that the Melee exclusive authored-pose policy is active
    // for this actor: identifies actor, mode, avatar, selected clip, AimBody
    // selection, and the unrelated pose layers that were suppressed.
    if (meleeExclusivePose) {
        static uint64_t lastMeleeAuthoredLogMs = 0;
        const uint64_t nowAuthored = nowMs();
        if (nowAuthored - lastMeleeAuthoredLogMs >= 1000) {
            lastMeleeAuthoredLogMs = nowAuthored;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.melee.authored_pose", avatarName(),
                "Melee exclusive authored pose active", (uint32_t)movementSimulationTick,
                {{"actor", username},
                 {"mode", "ssbm"},
                 {"avatar", avatarName()},
                 {"clip", activeAnim},
                 {"pose_policy", "authored_only"},
                 {"aim_layer", [&]() {
                     const AnimClip* selected = findClip(activeAnim);
                     return selected && selected->aimLayer;
                 }()},
                 {"suppressed_layers", {"weapon_pose", "reload_overlay",
                                        "freeze_pose", "dash_pose", "idle_sway",
                                        "ragdoll_presentation", "global_fallback"}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // === DASH POSE TIMER ===
    if (dash.didDash && dashPoseTimer < 0.0f)
    {
        printf("[DASH ANIM] player=%s starting dash pose timer\n", username.c_str());
        dashPoseTimer = 0.0f;
    }

    float dashWeight = 0.0f;
    if (!dead && forceDashPose) {
        dashWeight = 1.0f;
    } else if (!dead && dashPoseTimer >= 0.0f) {
        const auto& dp = gPlayerProcedural.dashPose;
        if (dp.snapIn && dashPoseTimer == 0.0f) {
            dashWeight = 1.0f;
            dashPoseTimer = dp.blendInTime;
        }
        dashPoseTimer += dt;
        float holdDuration = 0.15f;
        float totalDuration = dp.blendInTime + holdDuration + dp.blendOutTime;
        if (dashPoseTimer <= dp.blendInTime) {
            float t = dashPoseTimer / dp.blendInTime;
            dashWeight = t * t * (3.0f - 2.0f * t);
        } else if (dashPoseTimer <= dp.blendInTime + holdDuration) {
            dashWeight = 1.0f;
        } else if (dashPoseTimer <= totalDuration) {
            float t = (dashPoseTimer - dp.blendInTime - holdDuration) / dp.blendOutTime;
            dashWeight = 1.0f - t * t * (3.0f - 2.0f * t);
        } else {
            dashWeight = 0.0f;
            dashPoseTimer = -1.0f;
        }
    }

    const bool authoredDashPose = sm &&
        ((!sm->dash.empty() && activeAnim == sm->dash) ||
         (!sm->downDash.empty() && activeAnim == sm->downDash) ||
         (!sm->knockback.empty() && activeAnim == sm->knockback));
    if (authoredDashPose) dashWeight = 0.0f;

    // === FREEZE POSE TIMER ===
    bool wasFreezeActive = freezePoseActive;
    freezePoseActive = !dead && freeze.freezeActive;
    if (freeze.freezeActive && !wasFreezeActive)
        freezePoseTimer = 0.0f;
    else if (!freeze.freezeActive && wasFreezeActive)
        freezePoseTimer = 0.0f;

    float freezeWeight = 0.0f;
    if (freezePoseTimer >= 0.0f) {
        freezePoseTimer += dt;
        const auto& fp = gPlayerProcedural.freezePose;
        if (freeze.freezeActive) {
            if (fp.snapIn) {
                freezeWeight = 1.0f;
                freezePoseTimer = fp.blendInTime;
            } else if (freezePoseTimer <= fp.blendInTime) {
                float t = freezePoseTimer / fp.blendInTime;
                freezeWeight = t * t * (3.0f - 2.0f * t);
            } else {
                freezeWeight = 1.0f;
            }
        } else {
            if (freezePoseTimer <= fp.blendOutTime) {
                float t = freezePoseTimer / fp.blendOutTime;
                freezeWeight = 1.0f - t * t * (3.0f - 2.0f * t);
            } else {
                freezeWeight = 0.0f;
                freezePoseTimer = -1.0f;
            }
        }
    }
    if (sm && !sm->freeze.empty() && activeAnim == sm->freeze)
        freezeWeight = 0.0f;

    // === COMPUTE JSON KEYFRAME ANIMATION ===
    const AnimClip* activeClip = findClip(activeAnim);
    // Melee exclusive: a missing selected clip must not fall through to the rest
    // pose, AimBody, ragdoll, or another profile. Use this profile's configured
    // fallback (idle) and emit a bounded diagnostic.
    if (meleeExclusivePose && !activeClip) {
        const std::string fallback = sm ? sm->def : "idle";
        if (const AnimClip* fbClip = findClip(fallback)) {
            static uint64_t lastMeleeStateMissingMs = 0;
            const uint64_t nowStateMissing = nowMs();
            if (nowStateMissing - lastMeleeStateMissingMs >= 1000) {
                lastMeleeStateMissingMs = nowStateMissing;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Errors,
                    "anim.melee.clip_missing", avatarName(),
                    "Melee state clip missing; using profile fallback", 0,
                    {{"avatar", avatarName()}, {"missing_clip", activeAnim},
                     {"fallback_clip", fallback}, {"mode", "ssbm"}});
            }
            activeClip = fbClip;
        }
    }
    // Melee phase sampling: when the active clip is a phase-driven one-shot,
    // evaluate it at the phase-mapped sample instead of advancing by time.
    float animForcedSampleTick = -1.0f;
    float animForcedSampleDurationTicks = -1.0f;
    if (!lockedClip.empty() && activeAnim == lockedClip && lockedClipSampleTick >= 0) {
        const AnimClip* lc = findClip(lockedClip);
        const float runtimeTick = (float)lockedClipSampleTick;
        animForcedSampleTick = lc
            ? mapRuntimeTickToAuthoredTick(*lc, runtimeTick) : runtimeTick;
        if (lc && lc->hasMeleePhaseTimeline)
            animForcedSampleDurationTicks = (float)lc->phaseSourceTicks[3];
    } else if (!lockedClip.empty() && activeAnim == lockedClip && lockedClipPhaseTicks > 0) {
        const AnimClip* lc = findClip(lockedClip);
        if (lc) {
            animForcedSampleTick = AnimRotation::samplePhaseClipTick(
                lockedClipPhaseTick, lockedClipPhaseTicks, lc->durationTicks);
        }
    }
    AnimOverlayBuffer animOverlay;
    if (activeClip) {
        float animSpeedScale = npcTickLocked ? 1.0f
            : std::max(0.01f, activeClip->speedMultiplier);
        if (!npcTickLocked && activeClip->speedBased && activeClip->speedScaleFromVelocity)
            animSpeedScale *= 0.3f + move01 * 1.2f;

        // The global profile scales playback by the walk frequency knobs;
        // per-avatar clips play at their authored rate.
        if (!npcTickLocked && !clipFromAvatar(activeAnim))
            animSpeedScale *= std::max(0.01f,
                gPlayerProcedural.walkFrequency *
                gPlayerProcedural.walkFrequencyMultiplier);

        if (DebugConfig::DEBUG_ANIMATION) {
            Debug::log(Debug::Category::Animation,
                "[ANIM] state=%s walkFrequency=%.2f finalSpeed=%.2f move01=%.2f nowMoving=%d\n",
                activeAnim.c_str(), gPlayerProcedural.walkFrequency,
                animSpeedScale, move01, (int)nowMoving);
        }

        const float sampledTick = interpolateAnimClip(
            *activeClip, animStateTime, animOverlay, animSpeedScale,
            animForcedSampleTick, animForcedSampleDurationTicks);

        // Per-avatar/clip overrides are part of the base-clip layer: they
        // replace a part's authored channel before weapon/aim/IK layers and
        // never touch the base clip file.
        if (const AnimationClipOverride* clipOverride =
                AnimationOverrideRegistry::instance().activeFor(
                    avatarName(), activeAnim)) {
            const std::string& expected = clipBaseHash(*activeClip);
            if (!clipOverride->baseClipSha256.empty() &&
                clipOverride->baseClipSha256 != expected) {
                static std::string lastBaseMismatch;
                const std::string mismatchKey =
                    avatarName() + "|" + activeAnim + "|" + expected;
                if (lastBaseMismatch != mismatchKey) {
                    lastBaseMismatch = mismatchKey;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Errors,
                        "anim.override.base_mismatch", username,
                        "clip override authored against a different base clip",
                        0,
                        {{"actor", username}, {"avatar", avatarName()},
                         {"clip", activeAnim},
                         {"override_base_sha256", clipOverride->baseClipSha256},
                         {"current_base_sha256", expected}});
                }
            }
            for (const auto& entry : clipOverride->tracks) {
                if (entry.second.empty())
                    continue;
                AnimOverlayResult* overlayValue =
                    animOverlay.findMutable(entry.first);
                if (overlayValue == nullptr) {
                    animOverlay.add(entry.first, AnimOverlayResult{});
                    overlayValue = animOverlay.findMutable(entry.first);
                }
                if (overlayValue == nullptr)
                    continue;
                AnimationOverrideRegistry::applyToPart(
                    *clipOverride, entry.first, sampledTick,
                    activeClip->durationTicks, activeClip->loop,
                    *overlayValue);
            }
            // R-NPC-IDLE-ANIM-01: bounded evidence that an authored clip
            // override is actually applied to this actor's sampled pose.
            static uint64_t lastOverrideAppliedMs = 0;
            const uint64_t nowOverride = nowMs();
            if (nowOverride - lastOverrideAppliedMs >= 250) {
                lastOverrideAppliedMs = nowOverride;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.override.applied", username,
                    "authored animation clip override applied to sampled pose",
                    (uint32_t)movementSimulationTick,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"clip", activeAnim}, {"parts", clipOverride->tracks.size()},
                     {"clip_tick", sampledTick},
                     {"base_clip_sha256", clipOverride->baseClipSha256}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }

        if (npcTickLocked) {
            static uint64_t lastNpcTickLockedMs = 0;
            const uint64_t nowTickLocked = nowMs();
            if (nowTickLocked - lastNpcTickLockedMs >= 250) {
                lastNpcTickLockedMs = nowTickLocked;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "anim.npc.ticklocked", avatarName(),
                    "NPC tick-locked animation advanced one authored tick",
                    (uint32_t)movementSimulationTick,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"clip", activeAnim},
                     {"clip_tick", AnimTick::secondsToAuthoredTicks(animStateTime)},
                     {"speed_mps", speed}, {"playback_scale", animSpeedScale}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    // Weapon state
    bool weaponEquipped = !dead && hasValidWeapon && (equippedSlot >= 1);
    std::string weaponId = equippedWeaponId;
    std::string poseLookupId = weaponId;
    const WeaponRuntime* currentWeaponRuntime = nullptr;
    auto runtimeIt = weaponRuntimes.find(weaponId);
    if (runtimeIt != weaponRuntimes.end())
        currentWeaponRuntime = &runtimeIt->second;
    bool isReloading = currentWeaponRuntime && currentWeaponRuntime->isReloading;
    {
        const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
        if (def && !def->poseId.empty())
            poseLookupId = def->poseId;
    }

    auto tryWeaponPoseState = [&](const char* stateName) {
        const std::string stateKey = poseLookupId + ":" + stateName;
        auto stateIt = gPlayerProcedural.weaponPoses.find(stateKey);
        if (stateIt == gPlayerProcedural.weaponPoses.end() || !stateIt->second.useWeaponPose)
            return false;
        poseLookupId = stateKey;
        return true;
    };
    if (weaponEquipped) {
        bool equipping = false;
        if (currentWeaponRuntime) {
            auto equipIt = currentWeaponRuntime->customFloats.find("equipTimer");
            equipping = equipIt != currentWeaponRuntime->customFloats.end() && equipIt->second > 0.0f;
        }
        std::string actionPoseState = weaponPoseActionState;
        if (actionPoseState.empty() && weaponId == "chainsaw" && currentWeaponRuntime) {
            const auto revIt = currentWeaponRuntime->customFloats.find("chainsawRevMultiplier");
            if (revIt != currentWeaponRuntime->customFloats.end() && revIt->second > 1.001f)
                actionPoseState = "rev";
        }
        const bool hasActionPose = !actionPoseState.empty() &&
            tryWeaponPoseState(actionPoseState.c_str());
        if (hasActionPose) {
            // The active melee action selects its own weapon-specific pose.
        } else if (equipping) {
            if (!tryWeaponPoseState("equipping"))
                tryWeaponPoseState("equip");
        } else if (currentWeaponRuntime && isReloading) {
            if (!tryWeaponPoseState("reloading"))
                tryWeaponPoseState("reload");
        } else if (currentWeaponRuntime) {
            if (currentWeaponRuntime->shootEffectTimer > 0.0f) {
                auto poseIt = currentWeaponRuntime->customFloats.find("weaponPoseState");
                if (poseIt != currentWeaponRuntime->customFloats.end()) {
                    if (poseIt->second == 1.0f)
                        tryWeaponPoseState("slash");
                    else if (poseIt->second == 2.0f)
                        tryWeaponPoseState("lunge");
                    else if (poseIt->second == 4.0f)
                        tryWeaponPoseState("defensive");
                    else
                        tryWeaponPoseState("shooting");
                } else if (!tryWeaponPoseState("shooting")) {
                    tryWeaponPoseState("fire");
                }
            } else if (currentWeaponRuntime->fireCooldown > 0.0f) {
                if (!tryWeaponPoseState("cooldown"))
                    tryWeaponPoseState("just_shot");
            } else if (!tryWeaponPoseState("idle")) {
                tryWeaponPoseState("equipped");
            }
        } else {
            if (!tryWeaponPoseState("idle"))
                tryWeaponPoseState("equipped");
        }
    }

    bool hasWeaponPose = false;
    WeaponPoseConfig* weaponPoseCfg = nullptr;
    if (weaponEquipped) {
        auto wpIt = gPlayerProcedural.weaponPoses.find(poseLookupId);
        if (wpIt != gPlayerProcedural.weaponPoses.end() && wpIt->second.useWeaponPose) {
            hasWeaponPose = true;
            weaponPoseCfg = &wpIt->second;
            Debug::log(Debug::Category::Animation,
                "[ANIM] selected weapon pose poseLookupId=%s weaponId=%s\n",
                poseLookupId.c_str(), weaponId.c_str());
        }
    }

    // A Blender-authored tool clip already owns the arm base pose. The legacy
    // weapon pose must not replace its arm channels before AimBody is layered.
    if (activeClip && weaponAnimationSet &&
        weaponAnimationSet->clips.count(activeAnim)) {
        hasWeaponPose = false;
        weaponPoseCfg = nullptr;
    }

    if (weaponId == "mace" && (!lockedClip.empty() || !weaponPoseActionState.empty())) {
        static uint64_t lastMaceTraceMs = 0;
        static std::string lastMaceTraceKey;
        const std::string traceSelectedWeaponPose =
            hasWeaponPose ? poseLookupId : std::string();
        const std::string traceKey = activeAnim + "|" + lockedClip + "|" +
            weaponPoseActionState + "|" + traceSelectedWeaponPose + "|" +
            std::to_string((int)nowMoving) + "|" + std::to_string((int)ground.stableOnGround);
        const uint64_t nowTrace = nowMs();
        if (traceKey != lastMaceTraceKey || nowTrace - lastMaceTraceMs >= 250) {
            lastMaceTraceKey = traceKey;
            lastMaceTraceMs = nowTrace;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "mace.anim.trace", avatarName().empty() ? username : avatarName(),
                "Mace action animation ownership snapshot",
                (uint32_t)movementSimulationTick,
                {{"actor", username}, {"avatar", avatarName()},
                 {"weapon", weaponId}, {"action_locked_clip", lockedClip},
                 {"locked_clip_sample_tick", lockedClipSampleTick},
                 {"selected_clip", activeAnim}, {"current_clip", currentAnimName},
                 {"selected_state", selectedState},
                 {"selected_priority", selectedPriority},
                 {"weapon_pose_action", weaponPoseActionState},
                 {"selected_weapon_pose", traceSelectedWeaponPose},
                 {"has_weapon_pose", hasWeaponPose},
                 {"active_clip_in_weapon_profile", activeClip && weaponAnimationSet &&
                    weaponAnimationSet->clips.count(activeAnim) > 0},
                 {"moving", nowMoving}, {"movement_pressed", movementPressed},
                 {"on_ground", ground.onGround},
                 {"stable_on_ground", ground.stableOnGround},
                 {"velocity", {vel.x, vel.y, vel.z}},
                 {"hitbox_action_active", !lockedClip.empty()},
                 {"damage_animation_mode", animationWeapon
                    ? animationWeapon->damageAnimationMode : 2},
                 {"pending_hurt_tier", pendingHurtTier},
                 {"hurt_timer", hurtTimer}, {"hp", currentHp}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    const std::string selectedWeaponPose = hasWeaponPose ? poseLookupId : std::string();
    if (selectedWeaponPose != lastLoggedWeaponPoseKey) {
        lastLoggedWeaponPoseKey = selectedWeaponPose;
        if (hasWeaponPose) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "weapon.pose.selected", username,
                "configured weapon pose selected for actor presentation", 0,
                {{"actor", username}, {"weapon", weaponId},
                 {"pose", selectedWeaponPose}});
        }
    }

    // Smooth the actor's look pitch once per simulation tick. Repeating this
    // inside the part loop makes the response depend on the number of limbs.
    AimBodyConfig& aimBodyConfig = AimBodyConfig::instance();
    const float desiredLookPitch = glm::degrees(std::asin(
        glm::clamp(camForward.z, -1.0f, 1.0f)));
    if (aimBodyConfig.enabled())
        aimBodyPitch = aimBodyConfig.smoothValue(aimBodyPitch, desiredLookPitch, dt);

    // ADS body gesture: torso/head/arms ease toward the sight while aiming.
    // Duration comes from the equipped weapon's ads.blend_seconds so the body
    // and the first-person viewmodel share one configurable 0.30-0.40 s blend.
    const WeaponViewModelConfig* adsCfg =
        WeaponConfig::instance().get(weaponId);
    if (gAdsBodyPoses.size() > 512)
        gAdsBodyPoses.clear();
    AdsBodyPoseState& adsPose = gAdsBodyPoses[this];
    const float adsBlendSeconds = (adsCfg && adsCfg->ads.blendSeconds > 0.0f)
        ? adsCfg->ads.blendSeconds : 0.33f;
    const float adsRate = 3.0f / std::max(0.01f, adsBlendSeconds);
    const bool adsWanted = weaponAimDownSights && adsCfg && adsCfg->ads.enabled &&
        !dead && !ragdollModeActive && !meleeExclusivePose;
    const float adsAlpha = 1.0f - std::exp(-adsRate * std::max(0.0f, dt));
    adsPose.blend += ((adsWanted ? 1.0f : 0.0f) - adsPose.blend) * adsAlpha;
    adsPose.blend = glm::clamp(adsPose.blend, 0.0f, 1.0f);
    const float flatYawDeg = glm::length(glm::vec2(camForward))
        > 1e-5f ? glm::degrees(std::atan2(camForward.y, camForward.x)) : yaw;
    const float lookYawRelDeg = shortestAngleDeg(yaw, flatYawDeg);
    const float adsTorsoYaw = lookYawRelDeg *
        gPlayerProcedural.torsoAimYawStrength * adsPose.blend;
    const float adsTorsoPitch = aimBodyPitch *
        gPlayerProcedural.torsoAimPitchStrength * adsPose.blend;
    const float adsArmYaw = lookYawRelDeg *
        gPlayerProcedural.armAimYawStrength * adsPose.blend;
    const float adsArmPitch = aimBodyPitch *
        gPlayerProcedural.armAimPitchStrength * adsPose.blend;
    const float adsHeadPitch = aimBodyPitch *
        gPlayerProcedural.armAimPitchStrength * adsPose.blend;
    const float adsHeadTilt = -8.0f * adsPose.blend;

    // Mode 2 limb tether (2026-11-26). The global mode owns the tether so no
    // per-clip root mode can let a limb escape during normal play.
    const bool tetherActive = animationRootTranslationMode() == 2;
    bool tetherDiag = false;
    if (tetherActive && !username.empty() &&
        animationTetherDiagnosticActor() == username) {
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        static std::int64_t lastTetherLogMs = 0;
        if (nowMs - lastTetherLogMs >= 1000) {
            lastTetherLogMs = nowMs;
            tetherDiag = true;
        }
    }
    double tetherMaxOut = 0.0;
    double tetherMaxBudget = 0.0;
    int tetherOverBudget = 0;

    // Foot IK is solved from the actor's current world transforms once per
    // fixed tick; the per-leg pitch delta is applied in the part loop before
    // the tether clamp so tether remains the final translation constraint.
    AnimationProc::FootIkResult footIk;
    const bool localProceduralActor = mimita::game::playerPtr() == this;
    const bool nearCameraForIk = localProceduralActor ||
        glm::distance(pos, camPos) < 60.0f;
    if (proceduralWorld != nullptr && proceduralProfile.footIk.enabled &&
        !dead && !ragdollModeActive && nearCameraForIk) {
        footIk = AnimationProc::solveFootIk(
            *this, *proceduralWorld, proceduralProfile, dt);
    }

    // === PERFECT POSE GENERATION ===
    for (PhysicalBodyPart& part : physicalBody.parts)
    {
        if (part.nodeIndex < 0 || part.nodeIndex >= (int)perfectPoseSkeleton.nodes.size())
            continue;

        ProceduralPose target;

        {
            bool partAllowed = true;
            if (activeClip && !activeClip->partMask.empty()) {
                partAllowed = std::find(activeClip->partMask.begin(),
                                        activeClip->partMask.end(),
                                        part.name) != activeClip->partMask.end();
            }
            const AnimOverlayResult* overlay = animOverlay.find(part.name);
            if (partAllowed && overlay) {
                const float rootScale = activeClip
                    ? activeClip->rootTranslationScale : 1.0f;
                // The old mode 2 zeroed this. Mode 2 now keeps the translation
                // and lets the final tether below saturate it smoothly.
                target.translation = overlay->translation * rootScale;
                target.rotationEuler = overlay->rotation;
                target.scale = overlay->scale;
            }
        }

        // Melee exclusive authored-pose policy suppresses every non-authored
        // pose source (weapon/reload, freeze, dash, axis locks, idle sway).
        if (hasWeaponPose && weaponPoseCfg) {
            if ((!meleeExclusivePose || !weaponPoseActionState.empty()) &&
                part.name == "leftArm") {
                target.rotationEuler = weaponPoseCfg->leftArm.rotation;
                target.translation += weaponPoseCfg->leftArm.translation;
            } else if ((!meleeExclusivePose || !weaponPoseActionState.empty()) &&
                       part.name == "rightArm") {
                target.rotationEuler = weaponPoseCfg->rightArm.rotation;
                target.translation += weaponPoseCfg->rightArm.translation;
            }
        }

        if (!meleeExclusivePose) {

        if (!dead && isReloading && (part.name == "leftArm" || part.name == "rightArm")) {
            target.rotationEuler += gPlayerProcedural.layers.reloadOverlay.rotation;
            target.translation += gPlayerProcedural.layers.reloadOverlay.translation;
        }

        // Freeze pose blending (overrides base, before dash/weapon)
        if (freezeWeight > 0.0f) {
            const auto& fp = gPlayerProcedural.freezePose;
            auto blend = [&](const glm::vec3& rot, const glm::vec3& trans) {
                target.rotationEuler = glm::mix(target.rotationEuler, rot, freezeWeight);
                target.translation = glm::mix(target.translation, trans, freezeWeight);
            };
            if (part.name == "torso")
                blend(fp.torsoRotation, fp.torsoTranslation);
            else if (part.name == "head")
                blend(fp.headRotation, fp.headTranslation);
            else if (part.name == "leftArm")
                blend(fp.leftArmRotation, fp.leftArmTranslation);
            else if (part.name == "rightArm")
                blend(fp.rightArmRotation, fp.rightArmTranslation);
            else if (part.name == "leftLeg")
                blend(fp.leftLegRotation, fp.leftLegTranslation);
            else if (part.name == "rightLeg")
                blend(fp.rightLegRotation, fp.rightLegTranslation);
        }

        if (dashWeight > 0.0f) {
            bool partHasWeaponPose = hasWeaponPose && (part.name == "leftArm" || part.name == "rightArm");
            if (!partHasWeaponPose) {
                const auto& dp = gPlayerProcedural.dashPose;
                if (part.name == "torso") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.torsoRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.torsoTranslation, dashWeight);
                } else if (part.name == "head") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.headRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.headTranslation, dashWeight);
                } else if (part.name == "leftArm") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.leftArmRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.leftArmTranslation, dashWeight);
                } else if (part.name == "rightArm") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.rightArmRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.rightArmTranslation, dashWeight);
                } else if (part.name == "leftLeg") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.leftLegRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.leftLegTranslation, dashWeight);
                } else if (part.name == "rightLeg") {
                    target.rotationEuler = glm::mix(target.rotationEuler, dp.rightLegRotation, dashWeight);
                    target.translation = glm::mix(target.translation, dp.rightLegTranslation, dashWeight);
                }
            }
        }

        // (Look-pitch is applied at the skeleton assignment below, after the
        // pose, so the rotation axis stays fixed regardless of the current
        // stance/animation rotation.)

        // Axis locks: clamp unwanted axes to 0
        applyAxisLocks(target, part.name);

        if (activeAnim == "idle") {
            auto& c = gPlayerProcedural;
            float t = weaponSwayTime, str = c.idleDebugStrength;
            float breathMult = freeze.freezeActive ? 0.2f : 1.0f;
            if (part.name == "leftArm")
                target.rotationEuler.x += std::sin(t * c.idleArmSpeed) * c.idleArmRotationDeg * str * (freeze.freezeActive ? 0.0f : 1.0f);
            else if (part.name == "rightArm")
                target.rotationEuler.x += std::sin(t * c.idleArmSpeed + 1.5f) * c.idleArmRotationDeg * str * (freeze.freezeActive ? 0.0f : 1.0f);
            else if (part.name == "leftLeg")
                target.rotationEuler.x += std::sin(t * c.idleLegSpeed) * c.idleLegRotationDeg * str * (freeze.freezeActive ? 0.0f : 1.0f);
            else if (part.name == "rightLeg")
                target.rotationEuler.x += std::sin(t * c.idleLegSpeed + 2.0f) * c.idleLegRotationDeg * str * (freeze.freezeActive ? 0.0f : 1.0f);
            else if (part.name == "torso") {
                target.rotationEuler.z += std::sin(t * c.idleTorsoSpeed) * c.idleTorsoRotationDeg * str;
                target.translation.y += std::sin(t * c.idleBreathingSpeed) * c.idleBreathingAmount * breathMult * str;
            } else if (part.name == "head")
                target.rotationEuler.x += std::sin(t * c.idleHeadSpeed) * c.idleHeadRotationDeg * str;
        }

        }

        const bool configuredMeleeActionPose = hasWeaponPose &&
            !weaponPoseActionState.empty();
        if (proceduralMeleePoseActive && !configuredMeleeActionPose) {
            if (part.name == "rightArm") {
                target.rotationEuler = proceduralMeleeRightArmRotation;
                target.translation += proceduralMeleeRightArmTranslation;
            } else if (part.name == "torso") {
                target.rotationEuler = proceduralMeleeTorsoRotation;
            }
        }

        if (adsPose.blend > 0.001f && !meleeExclusivePose) {
            if (part.name == "torso") {
                target.rotationEuler.z += adsTorsoYaw;
                target.rotationEuler.x += adsTorsoPitch;
            } else if (part.name == "head") {
                target.rotationEuler.x += adsHeadPitch;
                target.rotationEuler.z += adsHeadTilt;
            } else if (part.name == "leftArm" || part.name == "rightArm") {
                target.rotationEuler.z += adsArmYaw;
                target.rotationEuler.x += adsArmPitch;
            }
        }

        // Gait hip solve: the gait owner returns a world-space rotation about
        // the hip; conjugate it into the leg's rest frame and pre-multiply the
        // sampled pose. The step comes from leg rotation, never from raising
        // the 0.01 m tether.
        if (!dead && !ragdollModeActive && footIk.valid) {
            const AnimationProc::FootIkLegResult* leg = nullptr;
            if (part.name == "leftLeg" && footIk.left.valid)
                leg = &footIk.left;
            else if (part.name == "rightLeg" && footIk.right.valid)
                leg = &footIk.right;
            if (leg != nullptr && leg->grounded) {
                // The world transform was built from the spring-smoothed
                // `part.pose`, not from `perfectPose`. Using the perfect pose
                // here gives the wrong rest frame whenever the spring lags,
                // which discarded most of the correction (run 20261203_190213).
                const glm::quat prevPose = AnimRotation::eulerXyzDegreesToQuat(
                    part.pose.rotationEuler);
                const glm::mat3 poseRot = glm::mat3_cast(prevPose);
                const glm::mat3 worldRot(part.worldTransform);
                glm::mat3 rest = worldRot;
                if (std::fabs(glm::determinant(poseRot)) > 1e-8f)
                    rest = worldRot * glm::inverse(poseRot);
                if (std::isfinite(glm::determinant(rest)) &&
                    std::fabs(glm::determinant(rest)) > 1e-8f) {
                    const glm::quat restQuat = glm::quat_cast(rest);
                    const glm::quat local = glm::normalize(
                        glm::inverse(restQuat) * leg->correction * restQuat);
                    const glm::quat basePose =
                        AnimRotation::eulerXyzDegreesToQuat(target.rotationEuler);
                    const glm::quat posed = glm::normalize(local * basePose);
                    // Degenerate rest frame: never emit a non-finite pose into
                    // the physics broadphase (gen 849 crash).
                    if (std::isfinite(posed.w) && std::isfinite(posed.x) &&
                        std::isfinite(posed.y) && std::isfinite(posed.z))
                        target.rotationEuler =
                            AnimRotation::eulerXyzDegreesFromQuat(posed);
                }
            }
        }

        // Mode 2 tether: apply after every translation layer so the weapon,
        // reload, freeze, dash and melee poses cannot push the limb away.
        if (tetherActive || (activeClip && activeClip->rootTranslationMode == 2)) {
            const float budget = animationTetherBudget(part.name);
            const float rawLen = glm::length(target.translation);
            target.translation = softTetherTranslation(target.translation, budget);
            const float outLen = glm::length(target.translation);
            if (tetherDiag) {
                const bool engaged = rawLen > budget * 1.05f;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "anim.tether", username,
                    "limb translation tethered to the body", 0,
                    nlohmann::json{
                        {"actor", username}, {"part", part.name},
                        {"raw_len", rawLen}, {"out_len", outLen},
                        {"budget", budget}, {"engaged", engaged},
                        {"mode", 2}});
                tetherMaxOut = std::max(tetherMaxOut,
                                        static_cast<double>(outLen));
                tetherMaxBudget = std::max(tetherMaxBudget,
                                           static_cast<double>(budget));
                if (outLen > budget * 1.05f) ++tetherOverBudget;
            }
        }

        // Store the clean perfect pose (exact JSON target, no smoothing)
        part.perfectPose = target;

        if (meleeExclusivePose) {
            // Exclusive authored pose: use the sampled authored transform exactly,
            // with no spring smoothing that could lag or alter it.
            part.pose = target;
        } else {
            // Physical body follows perfect pose with spring smoothing
            part.pose.translation =
                springVec3(part.translationSpring, target.translation, 90.0f, 16.0f, dt);
            part.pose.rotationEuler =
                springVec3(part.rotationSpring, target.rotationEuler, 80.0f, 14.0f, dt);
            part.pose.scale = target.scale;
        }

        // Apply to skeleton for rendering
        glm::mat4 restM = perfectPoseSkeleton.restLocalTransforms[part.nodeIndex];
        if (crouchSocketBlend > 0.001f &&
            (part.name == "leftLeg" || part.name == "rightLeg")) {
            const float lift = animSettings.crouchLegSocketLiftM * crouchSocketBlend;
            restM = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, lift, 0.0f)) * restM;
        }
        glm::mat4 poseM = poseMatrix(part.pose);
        {
            // Body-aim: limbs follow the camera look pitch (up/down). Per limb
            // and per axis (pitch/yaw/roll) the gain in config/aimbody.json says
            // how many degrees the limb rotates per degree of look pitch, around
            // that character axis. Applied AFTER the pose so the axes stay fixed
            // in the character frame regardless of stance/animation rotation —
            // pitching through the pose euler skews into roll for the
            // weapon-posed arms (~80deg rolls) and looks like tilting sideways.
            // The selected clip owns its base pose. AimBody adds look direction
            // over that pose unless this particular clip opts out. Authored-only
            // still suppresses the unrelated procedural pose layers above.
            const LimbAim* limb = aimBodyConfig.limb(part.name);
            const bool selectedClipAllowsAim = activeClip
                ? activeClip->aimLayer : !meleeExclusivePose;
            const ProceduralAimConfig& aimCfg = proceduralProfile.aim;
            constexpr float cameraPoseWeight = 0.99f;
            float partYawWeight = 0.0f;
            float partPitchWeight = 0.0f;
            if (aimCfg.enabled) {
                if (part.name == "leftArm" || part.name == "rightArm") {
                    partYawWeight = cameraPoseWeight;
                    partPitchWeight = cameraPoseWeight;
                } else if (part.name == "head") {
                    partYawWeight = cameraPoseWeight;
                    partPitchWeight = cameraPoseWeight;
                } else if (part.name == "torso") {
                    partYawWeight = aimCfg.torsoYawWeight;
                    partPitchWeight = aimCfg.torsoPitchWeight;
                }
            }
            const bool absoluteArm = aimCfg.enabled && aimCfg.absoluteArms &&
                selectedClipAllowsAim && hasAimData &&
                (part.name == "leftArm" || part.name == "rightArm");
            const bool absoluteHead = aimCfg.enabled && selectedClipAllowsAim &&
                hasAimData && part.name == "head";
            const bool hasLimbGain = limb &&
                (limb->pitch != 0.0f || limb->yaw != 0.0f || limb->roll != 0.0f);
            if (absoluteArm || absoluteHead) {
                // Solve the arm or head direction in world space so torso
                // animation cannot rotate the camera target a second time.
                // The joint-local translation is restored after applying the
                // correction, keeping shoulder and neck attachment pivots put.
                if (limb && limb->roll != 0.0f) {
                    glm::mat4 q(1.0f);
                    q = glm::rotate(q, glm::radians(
                                        aimBodyPitch * limb->roll *
                                        (1.0f - cameraPoseWeight)),
                                    glm::vec3(0, 0, -1));
                    restM = restM * q;
                }
                const bool isLeft = part.name == "leftArm";
                const glm::vec3 pivot = glm::vec3(part.worldTransform[3]);
                glm::vec3 currentDir;
                glm::vec3 targetDir;
                glm::vec3 solveHand{0.0f};
                if (absoluteHead) {
                    // Project character forward is local +X. Head direction is
                    // aimed directly along camera forward from the neck pivot.
                    currentDir = glm::vec3(part.worldTransform[0]);
                    targetDir = aimDirection;
                } else {
                    const glm::vec3 hand =
                        bodyPartHandWorld(*this, part.name.c_str());
                    solveHand = hand;
                    currentDir = hand - pivot;
                    targetDir = aimDirection;
                }
                if (glm::length(currentDir) > 1e-4f &&
                    glm::length(targetDir) > 1e-4f) {
                    currentDir = glm::normalize(currentDir);
                    targetDir = glm::normalize(targetDir);
                    const glm::quat qWorld =
                        rotationBetweenDirections(currentDir, targetDir);
                    const glm::quat poseQuat =
                        AnimRotation::eulerXyzDegreesToQuat(
                            part.perfectPose.rotationEuler);
                    const glm::mat3 poseRot = glm::mat3_cast(poseQuat);
                    const glm::mat3 worldRot(part.worldTransform);
                    glm::mat3 rest = worldRot;
                    if (std::fabs(glm::determinant(poseRot)) > 1e-8f)
                        rest = worldRot * glm::inverse(poseRot);
                    if (std::fabs(glm::determinant(rest)) > 1e-8f) {
                        const glm::quat restQuat = glm::quat_cast(rest);
                        const glm::quat qLocal = glm::normalize(
                            glm::inverse(restQuat) * qWorld * restQuat);
                        glm::quat qAim = glm::slerp(
                            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), qLocal,
                            cameraPoseWeight);
                        // Mode-wide damped follow. The correction is applied
                        // after the clip/pose spring, so it needs its own
                        // temporal damping; otherwise every fixed tick can flip
                        // the arm between two orientations while walking or
                        // pitching the camera.
                        // R-ARM-AIM-01: only weapon-ADS arms select the ADS
                        // response; normal aim and the head retain the normal
                        // response. Keep it through the visible ADS blend-out.
                        const AnimationRuntimeSettings& aimSettings =
                            animationRuntimeSettings();
                        const bool adsArmFollow = !absoluteHead &&
                            (adsWanted || adsPose.blend > 0.001f);
                        const float response = adsArmFollow
                            ? aimSettings.adsArmAimFollowResponseSeconds
                            : aimSettings.armAimFollowResponseSeconds;
                        if (gArmAimFollow.size() > 512)
                            gArmAimFollow.clear();
                        ArmAimFollowState& follow = gArmAimFollow[this];
                        if (!absoluteHead) {
                            (isLeft ? follow.leftResponseSeconds
                                    : follow.rightResponseSeconds) = response;
                        }
                        glm::quat& previous = absoluteHead
                            ? follow.headCorrection
                            : (isLeft ? follow.leftCorrection
                                      : follow.rightCorrection);
                        bool& valid = absoluteHead
                            ? follow.headValid
                            : (isLeft ? follow.leftValid : follow.rightValid);
                        float& stepDeg = absoluteHead
                            ? follow.headStepDeg
                            : (isLeft ? follow.leftStepDeg
                                      : follow.rightStepDeg);
                        float& errorDeg = absoluteHead
                            ? follow.headErrorDeg
                            : (isLeft ? follow.leftErrorDeg
                                      : follow.rightErrorDeg);
                        float& appliedBlend = absoluteHead
                            ? follow.headBlend
                            : (isLeft ? follow.leftBlend : follow.rightBlend);
                        glm::quat qApplied = qAim;
                        if (response > 1e-4f) {
                            const bool wasValid = valid;
                            const bool tickGap =
                                follow.lastTick != 0 &&
                                movementSimulationTick > follow.lastTick + 2;
                            const bool actorReset =
                                follow.spawnGeneration != spawnGeneration ||
                                (follow.lastTick != 0 &&
                                 movementSimulationTick < follow.lastTick);
                            if (dead || ragdollModeActive || tickGap || actorReset)
                                valid = false;
                            follow.lastTick = movementSimulationTick;
                            follow.spawnGeneration = spawnGeneration;

                            appliedBlend = 1.0f;
                            const float jumpDeg = valid
                                ? quatAngleDeg(previous, qAim)
                                : 180.0f;
                            if (valid && jumpDeg <= 60.0f) {
                                appliedBlend = glm::clamp(
                                    1.0f - std::exp(-std::max(0.0f, dt) / response),
                                    0.0f, 1.0f);
                                qApplied = glm::slerp(previous, qAim, appliedBlend);
                                stepDeg = quatAngleDeg(previous, qApplied);
                            } else {
                                // Spawn/respawn/teleport/avatar swap or a large
                                // target jump: snap rather than lagging behind.
                                stepDeg = 0.0f;
                            }
                            errorDeg = quatAngleDeg(qApplied, qAim);
                            const glm::quat appliedPrev = previous;
                            // Bound how fast the applied arm correction may
                            // change. The absolute-arm solve is expressed in the
                            // clip-relative basis, which moves with the gait, so
                            // a fast walk can request a large correction change
                            // while the camera is still (measured: 57 deg/tick at
                            // 0.3 deg of camera motion). Clamping the change to
                            // the declared arm budget stops the arm flailing
                            // without touching the target derivation.
                            if (!absoluteHead) {
                                const float allowDeg = std::max(
                                    kArmSnapFloorDeg,
                                    follow.lastCameraStepDeg + kArmSnapFloorDeg);
                                const float changeDeg =
                                    quatAngleDeg(appliedPrev, qApplied);
                                if (changeDeg > allowDeg && changeDeg > 1e-4f) {
                                    qApplied = glm::slerp(
                                        appliedPrev, qApplied,
                                        allowDeg / changeDeg);
                                    stepDeg = quatAngleDeg(appliedPrev, qApplied);
                                    errorDeg = quatAngleDeg(qApplied, qAim);
                                    ++follow.clampedSteps;
                                }
                                // Deadband: while the camera is still and both
                                // the previous and new corrections are inside
                                // the 1 deg tolerance, hold the applied pose
                                // instead of chasing sub-degree clip-gait
                                // jitter. This removes micro reversals without
                                // delaying a real target move (camera motion or
                                // error above tolerance bypasses the deadband).
                                if (valid && jumpDeg <= 60.0f && follow.cameraStill &&
                                    errorDeg <= kArmOscillationToleranceDeg &&
                                    quatAngleDeg(appliedPrev, qAim) <=
                                        kArmOscillationToleranceDeg) {
                                    qApplied = appliedPrev;
                                    stepDeg = 0.0f;
                                    errorDeg = quatAngleDeg(qApplied, qAim);
                                }
                            }
                            previous = qApplied;
                            valid = true;
                            qAim = qApplied;
                            if (!wasValid)
                                follow.validSinceTick = movementSimulationTick;
                            if (!wasValid && !absoluteHead) {
                                // A boundary is a declared snap. Reset that arm's
                                // reversal window so the boundary delta cannot be
                                // compared with settled ticks.
                                if (isLeft) {
                                    follow.leftHasLastDelta = false;
                                    follow.leftReversals = 0;
                                    follow.leftWindowTick = 0;
                                    follow.leftMaxDeltaDeg = 0.0f;
                                    follow.leftLastLenDeg = 0.0f;
                                } else {
                                    follow.rightHasLastDelta = false;
                                    follow.rightReversals = 0;
                                    follow.rightWindowTick = 0;
                                    follow.rightMaxDeltaDeg = 0.0f;
                                    follow.rightLastLenDeg = 0.0f;
                                }
                            }
                            const bool armDetectorSettled =
                                follow.validSinceTick != 0 &&
                                movementSimulationTick - follow.validSinceTick >=
                                    kArmDetectorSettleTicks;

                            // ── Arm smoothness detectors (measurement only) ──
                            // Camera/target stillness is evaluated once per fixed
                            // tick, on the first arm/head branch of the tick.
                            if (follow.cameraDiagTick != movementSimulationTick) {
                                follow.cameraDiagTick = movementSimulationTick;
                                if (follow.hasLastCameraDir) {
                                    const float camDot = glm::clamp(
                                        glm::dot(glm::normalize(follow.lastCameraDir),
                                                 glm::normalize(aimDirection)),
                                        -1.0f, 1.0f);
                                    follow.lastCameraStepDeg =
                                        glm::degrees(std::acos(camDot));
                                }
                                follow.cameraStill =
                                    follow.hasLastCameraDir &&
                                    follow.lastCameraStepDeg <= kCameraStillStepDeg;
                                if (glm::length(aimDirection) > 1e-5f) {
                                    follow.lastCameraDir = aimDirection;
                                    follow.hasLastCameraDir = true;
                                }
                                const float planarSpeedMps =
                                    glm::length(glm::vec2(vel.x, vel.y)) / 2.0f;
                                const float stepBudgetM = std::max(
                                    0.05f, planarSpeedMps * dt * 2.0f);
                                const bool aimDirUnchanged = follow.hasLastAimDir &&
                                    glm::length(aimDirection - follow.lastAimDir) < 1e-5f;
                                if (follow.hasLastAimDir) {
                                    follow.aimStepDeg = glm::degrees(std::acos(
                                        glm::clamp(glm::dot(
                                            glm::normalize(follow.lastAimDir),
                                            glm::normalize(aimDirection)),
                                            -1.0f, 1.0f)));
                                }
                                float bodyYawStepDeg = 0.0f;
                                if (follow.hasLastBodyYaw) {
                                    float delta = std::fmod(
                                        yaw - follow.lastBodyYawDeg + 540.0f,
                                        360.0f) - 180.0f;
                                    bodyYawStepDeg = std::fabs(delta);
                                }
                                follow.lastBodyYawDeg = yaw;
                                follow.hasLastBodyYaw = true;
                                // "Moved more than the step budget" uses the
                                // 0.05 m floor: the speed term already scales
                                // with dt, so a speed-derived comparison would
                                // never be true at a steady speed.
                                if (aimDirUnchanged && planarSpeedMps * dt > 0.05f &&
                                    bodyYawStepDeg > kTargetStaleBodyYawDeg &&
                                    !dead && !ragdollModeActive) {
                                    ++follow.aimDirStaleTicks;
                                } else {
                                    follow.aimDirStaleTicks = 0;
                                }
                                follow.lastAimDir = aimDirection;
                                follow.hasLastAimDir = true;
                                if (follow.aimDirStaleTicks >= 2 &&
                                    nowMs() - follow.lastTargetStaleMs >= 1000) {
                                    follow.lastTargetStaleMs = nowMs();
                                    ++follow.targetStaleCount;
                                    StructuredLogger::instance().writeEvent(
                                        StructuredCategory::Animation,
                                        StructuredLevel::Important,
                                        "anim.arm.target_stale", username,
                                        "aim target did not refresh while the actor moved",
                                        static_cast<std::uint32_t>(movementSimulationTick),
                                        {{"actor", username},
                                         {"avatar", avatarName()},
                                         {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                                         {"stale_ticks", follow.aimDirStaleTicks},
                                         {"speed_mps", planarSpeedMps},
                                         {"budget_m", stepBudgetM},
                                         {"reason", "aim_target_not_refreshed"},
                                         {"stale_count", follow.targetStaleCount}});
                                }
                            }

                            if (!absoluteHead) {
                                glm::vec3& lastDelta = isLeft
                                    ? follow.leftLastDeltaDeg
                                    : follow.rightLastDeltaDeg;
                                bool& hasLastDelta = isLeft
                                    ? follow.leftHasLastDelta
                                    : follow.rightHasLastDelta;
                                std::uint32_t& reversals = isLeft
                                    ? follow.leftReversals
                                    : follow.rightReversals;
                                std::uint32_t& windowTick = isLeft
                                    ? follow.leftWindowTick
                                    : follow.rightWindowTick;
                                const glm::vec3 deltaDeg = quatRotationVectorDeg(
                                    glm::normalize(qApplied * glm::inverse(appliedPrev)));
                                const float deltaLen = glm::length(deltaDeg);
                                float& lastLenDeg = isLeft ? follow.leftLastLenDeg
                                                           : follow.rightLastLenDeg;
                                float& maxDeltaDeg = isLeft ? follow.leftMaxDeltaDeg
                                                            : follow.rightMaxDeltaDeg;
                                if (windowTick == 0 ||
                                    movementSimulationTick - windowTick >=
                                        kArmOscillationWindowTicks) {
                                    windowTick = movementSimulationTick;
                                    reversals = 0;
                                    maxDeltaDeg = 0.0f;
                                }
                                // The oscillation contract applies while the
                                // camera is still and the target is inside the
                                // 1 deg tolerance. Reversals accumulated during
                                // camera motion or target convergence outside
                                // tolerance are legitimate following, so reset
                                // the reversal window whenever either condition
                                // is false.
                                const bool armStillTolerance =
                                    follow.cameraStill &&
                                    errorDeg <= kArmOscillationToleranceDeg;
                                if (!armStillTolerance) {
                                    hasLastDelta = false;
                                    lastLenDeg = 0.0f;
                                    reversals = 0;
                                    maxDeltaDeg = 0.0f;
                                } else {
                                    // Compare consecutive ticks of the same arm,
                                    // and only count a reversal when both steps
                                    // are above the floor. The previous step
                                    // must also be replaced by the current one
                                    // unconditionally, otherwise one large
                                    // boundary delta is compared against every
                                    // later small step.
                                    if (hasLastDelta &&
                                        deltaLen > kArmOscillationMinDeltaDeg &&
                                        lastLenDeg > kArmOscillationMinDeltaDeg &&
                                        glm::dot(lastDelta, deltaDeg) < 0.0f) {
                                        ++reversals;
                                        maxDeltaDeg = std::max(
                                            maxDeltaDeg,
                                            std::min(lastLenDeg, deltaLen));
                                    }
                                    lastLenDeg = deltaLen;
                                    if (deltaLen > 0.0f) {
                                        lastDelta = deltaDeg;
                                        hasLastDelta = true;
                                    }
                                }
                                const bool oscGate = armDetectorSelected(
                                    username, animationTetherDiagnosticActor()) &&
                                    armDetectorSettled;
                                if (oscGate && reversals >= kArmOscillationMinReversals &&
                                    follow.cameraStill &&
                                    errorDeg <= kArmOscillationToleranceDeg &&
                                    nowMs() - follow.lastOscillationMs >= 1000) {
                                    follow.lastOscillationMs = nowMs();
                                    ++follow.oscillationCount;
                                    StructuredLogger::instance().writeEvent(
                                        StructuredCategory::Animation,
                                        StructuredLevel::Important,
                                        "anim.arm.oscillation", username,
                                        "applied arm correction reversed direction while still",
                                        static_cast<std::uint32_t>(movementSimulationTick),
                                        {{"actor", username},
                                         {"avatar", avatarName()},
                                         {"arm", isLeft ? "left" : "right"},
                                         {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                                         {"reversals", reversals},
                                         {"window_ticks", kArmOscillationWindowTicks},
                                         {"camera_still", follow.cameraStill},
                                         {"camera_step_deg", follow.lastCameraStepDeg},
                                         {"target_error_deg", errorDeg},
                                         {"tolerance_deg", kArmOscillationToleranceDeg},
                                         {"max_reversal_delta_deg", maxDeltaDeg},
                                         {"oscillation_count", follow.oscillationCount}});
                                }
                                // A damped follow legitimately steps by roughly
                                // jumpDeg * appliedBlend. Only a step that
                                // exceeds that expectation is an undamped snap.
                                const float expectedStepDeg = jumpDeg * appliedBlend;
                                const float snapBudgetDeg = std::max(
                                    kArmSnapFloorDeg,
                                    expectedStepDeg + kArmSnapFloorDeg);
                                // Arm solve trace (diagnostic): distinguishes a target
                                // that flips between two orientations from an aim solve
                                // that re-derives a large correction from the clip pose
                                // every tick. Bounded to one sample per second per actor.
                                if (oscGate && stepDeg > kArmSnapFloorDeg &&
                                    nowMs() - follow.lastSolveTraceMs >= 1000) {
                                    follow.lastSolveTraceMs = nowMs();
                                    const float curDot = glm::clamp(
                                        glm::dot(currentDir, targetDir), -1.0f, 1.0f);
                                    const float curToTargetDeg =
                                        glm::degrees(std::acos(curDot));
                                    const float aimDeltaDeg = follow.aimStepDeg;
                                    StructuredLogger::instance().writeEvent(
                                        StructuredCategory::Animation,
                                        StructuredLevel::Important,
                                        "anim.arm.solve.trace", username,
                                        "arm aim correction geometry on an over-budget step",
                                        static_cast<std::uint32_t>(movementSimulationTick),
                                        {{"actor", username},
                                         {"avatar", avatarName()},
                                         {"arm", isLeft ? "left" : "right"},
                                         {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                                         {"step_deg", stepDeg},
                                         {"expected_step_deg", expectedStepDeg},
                                         {"applied_blend", appliedBlend},
                                         {"target_jump_deg", jumpDeg},
                                         {"current_to_target_deg", curToTargetDeg},
                                         {"aim_dir_delta_deg", aimDeltaDeg},
                                         {"hand_pivot_distance_m", glm::length(solveHand - pivot)},
                                         {"hand_below_pivot", solveHand.z < pivot.z},
                                         {"hand", {solveHand.x, solveHand.y, solveHand.z}},
                                         {"pivot", {pivot.x, pivot.y, pivot.z}},
                                         {"target_dir", {targetDir.x, targetDir.y, targetDir.z}}});
                                }
                                if (oscGate && stepDeg > snapBudgetDeg &&
                                    nowMs() - follow.lastArmSnapMs >= 1000) {
                                    follow.lastArmSnapMs = nowMs();
                                    ++follow.armSnapCount;
                                    StructuredLogger::instance().writeEvent(
                                        StructuredCategory::Animation,
                                        StructuredLevel::Important,
                                        "anim.arm.snap", username,
                                        "applied arm correction step exceeded its budget",
                                        static_cast<std::uint32_t>(movementSimulationTick),
                                        {{"actor", username},
                                         {"avatar", avatarName()},
                                         {"arm", isLeft ? "left" : "right"},
                                         {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                                         {"step_deg", stepDeg},
                                         {"budget_deg", snapBudgetDeg},
                                         {"camera_step_deg", follow.lastCameraStepDeg},
                                         {"response_s", response},
                                         {"arm_snap_count", follow.armSnapCount}});
                                }
                            }
                        }
                        const glm::quat worldApplied = glm::normalize(
                            restQuat * qApplied * glm::inverse(restQuat));
                        const glm::vec3 correctedDir = glm::normalize(
                            worldApplied * currentDir);
                        const float cameraError = glm::degrees(std::acos(
                            glm::clamp(glm::dot(correctedDir, targetDir),
                                       -1.0f, 1.0f)));
                        if (absoluteHead)
                            follow.headCameraErrorDeg = cameraError;
                        else if (isLeft)
                            follow.leftCameraErrorDeg = cameraError;
                        else
                            follow.rightCameraErrorDeg = cameraError;
                        const glm::vec4 pivotBefore = poseM[3];
                        poseM = glm::mat4_cast(qAim) * poseM;
                        poseM[3] = pivotBefore;
                        const float pivotDeltaM = glm::length(
                            glm::vec3(poseM[3] - pivotBefore));
                        if (absoluteHead)
                            follow.headPivotDeltaM = pivotDeltaM;
                        else if (isLeft)
                            follow.leftPivotDeltaM = pivotDeltaM;
                        else
                            follow.rightPivotDeltaM = pivotDeltaM;
                    }
                }
                aimBodyConfig.setApplied(aimBodyPitch);
            } else if (selectedClipAllowsAim && aimBodyConfig.enabled() &&
                       hasAimData &&
                       (hasLimbGain || partYawWeight > 0.001f ||
                        partPitchWeight > 0.001f)) {
                glm::mat4 q(1.0f);
                if (hasLimbGain) {
                    q = glm::rotate(q, glm::radians(aimBodyPitch * limb->pitch), glm::vec3(1, 0, 0));
                    q = glm::rotate(q, glm::radians(aimBodyPitch * limb->yaw),   glm::vec3(0, 1, 0));
                    q = glm::rotate(q, glm::radians(aimBodyPitch * limb->roll),  glm::vec3(0, 0, -1));
                }
                // Normal-movement aim: the look yaw is relative to the body yaw,
                // so the arms/head/torso follow where the camera looks even when
                // the actor is moving and not aiming down sights.
                if (partYawWeight > 0.001f) {
                    q = glm::rotate(q, glm::radians(lookYawRelDeg * partYawWeight),
                                    glm::vec3(0, 1, 0));
                }
                if (partPitchWeight > 0.001f) {
                    const float limit = aimCfg.headPitchLimitDeg;
                    const float pitch = std::clamp(aimBodyPitch, -limit, limit);
                    q = glm::rotate(q, glm::radians(pitch * partPitchWeight),
                                    glm::vec3(1, 0, 0));
                }
                restM = restM * q;
                aimBodyConfig.setApplied(aimBodyPitch);
            }
        }
        perfectPoseSkeleton.nodes[part.nodeIndex].localTransform = restM * poseM;

        for (BodyPart& legacyPart : bodyParts)
        {
            if (legacyPart.nodeIndex != part.nodeIndex)
                continue;
            legacyPart.pose = part.pose;
            legacyPart.translationSpring = part.translationSpring;
            legacyPart.rotationSpring = part.rotationSpring;
            break;
        }
    }

    // ADS pose evidence: one event at each state change and a bounded steady
    // heartbeat while blending in/out. Distances are diagnostics only; the
    // damage authority is unchanged.
    {
        const uint64_t nowEmitMs = nowMs();
        const bool stateChanged = adsWanted != adsPose.lastWanted ||
            std::fabs(adsPose.blend - adsPose.lastEmitBlend) > 0.05f ||
            adsPose.lastWeapon != weaponId;
        if ((adsPose.blend > 0.001f || adsPose.lastWanted) &&
            (stateChanged || nowEmitMs - adsPose.lastEmitMs >= 500)) {
            glm::vec3 muzzleWorld = glm::vec3(
                weaponModelTransform * glm::vec4(weaponMuzzleLocal, 1.0f));
            const glm::vec3 gripWorld = glm::vec3(
                weaponModelTransform * glm::vec4(weaponGripLocal, 1.0f));
            const glm::vec3 rightHand = bodyPartHandWorld(*this, "rightArm");
            const glm::vec3 leftHand = bodyPartHandWorld(*this, "leftArm");
            float sightAlignment = -1.0f;
            const glm::vec3 camForwardN = glm::length(camForward) > 1e-5f
                ? glm::normalize(camForward) : glm::vec3(0.0f);
            if (glm::length(weaponMuzzleLocal) > 1e-4f &&
                glm::length(camForwardN) > 0.5f) {
                const glm::vec3 toMuzzle = muzzleWorld - camPos;
                const float along = glm::max(0.0f, glm::dot(toMuzzle, camForwardN));
                const glm::vec3 closest = camPos + camForwardN * along;
                sightAlignment = glm::length(muzzleWorld - closest);
            }
            const float rightGrip = glm::length(rightHand - gripWorld);
            const float leftForegrip = pointSegmentDistance(
                leftHand, gripWorld, muzzleWorld);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.ads.pose", username,
                "ADS body gesture blend and sight/arm alignment", 0,
                nlohmann::json{
                    {"actor", username}, {"avatar", avatarName()},
                    {"weapon", weaponId}, {"ads_requested", adsWanted},
                    {"blend", adsPose.blend},
                    {"blend_seconds", adsBlendSeconds},
                    {"blend_rate", adsRate},
                    {"sight_alignment_m", sightAlignment},
                    {"right_hand_grip_m", rightGrip},
                    {"left_hand_foregrip_m", leftForegrip},
                    {"torso_yaw_deg", adsTorsoYaw},
                    {"torso_pitch_deg", adsTorsoPitch},
                    {"head_tilt_deg", adsHeadTilt},
                    {"bodycam_smoothing", true}});
            adsPose.lastEmitMs = nowEmitMs;
            adsPose.lastEmitBlend = adsPose.blend;
            adsPose.lastWanted = adsWanted;
            adsPose.lastWeapon = weaponId;
        }
    }

    // Render-only rig parts (wings/stinger/tail): animated by the same clip
    // overlay, drawn by the renderer, never simulated.
    for (PhysicalBodyPart& part : physicalBody.extraParts)
    {
        if (part.nodeIndex < 0 || part.nodeIndex >= (int)perfectPoseSkeleton.nodes.size())
            continue;

        ProceduralPose target;
        if (const AnimOverlayResult* overlay = animOverlay.find(part.name)) {
            target.translation = overlay->translation;
            target.rotationEuler = overlay->rotation;
            target.scale = overlay->scale;
        }
        if (tetherActive || (activeClip && activeClip->rootTranslationMode == 2)) {
            const float budget = animationTetherBudget(part.name);
            const float rawLen = glm::length(target.translation);
            target.translation = softTetherTranslation(target.translation, budget);
            const float outLen = glm::length(target.translation);
            if (tetherDiag) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "anim.tether", username,
                    "render-only limb translation tethered to the body", 0,
                    nlohmann::json{
                        {"actor", username}, {"part", part.name},
                        {"raw_len", rawLen}, {"out_len", outLen},
                        {"budget", budget},
                        {"engaged", rawLen > budget * 1.05f},
                        {"mode", 2}, {"render_only", true}});
                tetherMaxOut = std::max(tetherMaxOut,
                                        static_cast<double>(outLen));
                tetherMaxBudget = std::max(tetherMaxBudget,
                                           static_cast<double>(budget));
                if (outLen > budget * 1.05f) ++tetherOverBudget;
            }
        }
        part.perfectPose = target;
        part.pose.translation =
            springVec3(part.translationSpring, target.translation, 90.0f, 16.0f, dt);
        part.pose.rotationEuler =
            springVec3(part.rotationSpring, target.rotationEuler, 80.0f, 14.0f, dt);
        part.pose.scale = target.scale;

        const glm::mat4 restM = perfectPoseSkeleton.restLocalTransforms[part.nodeIndex];
        perfectPoseSkeleton.nodes[part.nodeIndex].localTransform =
            restM * poseMatrix(part.pose);
    }

    if (tetherDiag) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "anim.tether.verdict", username,
            "limb tether budget verdict", 0,
            nlohmann::json{
                {"actor", username}, {"mode", 2},
                {"max_out_len", tetherMaxOut},
                {"max_budget", tetherMaxBudget},
                {"over_budget_count", tetherOverBudget},
                {"matches", tetherOverBudget == 0 &&
                            tetherMaxOut <= tetherMaxBudget * 1.05}});
    }

    // Foot IK, aim follow, and weapon clearance diagnostics are sampled at 1 Hz
    // for the bounded arm-detector actor set (the configured diagnostic actor
    // plus a few recently active actors), so a busy scene stays bounded while an
    // NPC or remote row is still covered.
    if (armDetectorSelected(username, animationTetherDiagnosticActor()) && !dead) {
        static std::unordered_map<const Player*, std::uint64_t> lastProcDiagMs;
        const std::uint64_t nowProc = nowMs();
        const std::uint64_t last = lastProcDiagMs[this];
        if (last == 0 || nowProc - last >= 1000) {
            lastProcDiagMs[this] = nowProc;
            if (!footIk.valid) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.ik.skip", username,
                    "gait foot solve skipped", 0,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"reason", footIk.skipReason},
                     {"on_ground", ground.onGround},
                     {"foot_ik_enabled", proceduralProfile.footIk.enabled}});
            }
            if (footIk.valid) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.ik.foot", username,
                    "gait foot solve verdict", 0,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"left_valid", footIk.left.valid},
                     {"left_grounded", footIk.left.grounded},
                     {"left_planted", footIk.left.planted},
                     {"left_foot_z", footIk.left.footZ},
                     {"left_ground_z", footIk.left.groundZ},
                     {"left_target_z", footIk.left.targetZ},
                     {"left_delta_deg", footIk.left.deltaDeg},
                     {"left_behind_m", footIk.left.behindM},
                     {"left_slip_m", footIk.left.slipM},
                     {"left_blocked_m", footIk.left.residualM},
                     {"left_reach_limited", footIk.left.reachLimited},
                     {"right_valid", footIk.right.valid},
                     {"right_grounded", footIk.right.grounded},
                     {"right_planted", footIk.right.planted},
                     {"right_foot_z", footIk.right.footZ},
                     {"right_ground_z", footIk.right.groundZ},
                     {"right_target_z", footIk.right.targetZ},
                     {"right_delta_deg", footIk.right.deltaDeg},
                     {"right_behind_m", footIk.right.behindM},
                     {"right_slip_m", footIk.right.slipM},
                     {"right_blocked_m", footIk.right.residualM},
                     {"right_reach_limited", footIk.right.reachLimited},
                     {"max_hip_deg", proceduralProfile.footIk.maxHipAngleDeg}});
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.gait", username,
                    "distance-phased gait phase and foot targets", 0,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"moving", footIk.moving},
                     {"phase", footIk.phase},
                     {"stride_m", footIk.strideM},
                     {"max_horizontal_reach_m", footIk.maxHorizontalReachM},
                     {"required_lead_m", footIk.requiredLeadM},
                     {"left_lead_m", footIk.leftLeadM},
                     {"right_lead_m", footIk.rightLeadM},
                     {"lead_satisfied", footIk.leadSatisfied},
                     {"lead_clamped", footIk.leadClamped},
                     {"rig_gap_m", footIk.rigGapM},
                     {"root_offset_m", footIk.rootOffsetZ},
                     {"left_planted", footIk.left.planted},
                     {"left_target_z", footIk.left.targetZ},
                     {"left_actual_z", footIk.left.footZ},
                     {"left_slip_m", footIk.left.slipM},
                     {"right_planted", footIk.right.planted},
                     {"right_target_z", footIk.right.targetZ},
                     {"right_actual_z", footIk.right.footZ},
                     {"right_slip_m", footIk.right.slipM}});
            }
            if (proceduralProfile.aim.enabled) {
                const ArmAimFollowState* follow = nullptr;
                const auto followIt = gArmAimFollow.find(this);
                if (followIt != gArmAimFollow.end())
                    follow = &followIt->second;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Important,
                    "anim.pose.aim", username,
                    "normal-movement aim layer applied", 0,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"clip", activeAnim},
                     {"camera_yaw_deg", flatYawDeg},
                     {"look_yaw_rel_deg", lookYawRelDeg},
                     {"look_pitch_deg", aimBodyPitch},
                     {"arm_weight", proceduralProfile.aim.armWeight},
                     {"head_weight", proceduralProfile.aim.headWeight},
                      {"camera_pose_weight", 0.99f},
                     {"torso_yaw_weight", proceduralProfile.aim.torsoYawWeight},
                     {"torso_pitch_weight", proceduralProfile.aim.torsoPitchWeight},
                     {"head_pitch_limit_deg",
                      proceduralProfile.aim.headPitchLimitDeg},
                     {"ads_requested", adsWanted},
                     {"ads_blend", adsPose.blend},
                     {"arm_aim_follow_response_s",
                      animationRuntimeSettings().armAimFollowResponseSeconds},
                     {"ads_arm_aim_follow_response_s",
                      animationRuntimeSettings().adsArmAimFollowResponseSeconds},
                     {"left_arm_follow_response_s",
                      follow ? follow->leftResponseSeconds : 0.0f},
                     {"right_arm_follow_response_s",
                      follow ? follow->rightResponseSeconds : 0.0f},
                     {"left_arm_step_deg", follow ? follow->leftStepDeg : 0.0f},
                     {"right_arm_step_deg", follow ? follow->rightStepDeg : 0.0f},
                     {"left_arm_target_error_deg",
                      follow ? follow->leftErrorDeg : 0.0f},
                     {"right_arm_target_error_deg",
                      follow ? follow->rightErrorDeg : 0.0f},
                      {"head_camera_error_deg",
                       follow ? follow->headCameraErrorDeg : 0.0f},
                      {"left_arm_camera_error_deg",
                       follow ? follow->leftCameraErrorDeg : 0.0f},
                      {"right_arm_camera_error_deg",
                       follow ? follow->rightCameraErrorDeg : 0.0f},
                      {"head_pivot_delta_m",
                       follow ? follow->headPivotDeltaM : 0.0f},
                      {"left_arm_pivot_delta_m",
                       follow ? follow->leftPivotDeltaM : 0.0f},
                      {"right_arm_pivot_delta_m",
                       follow ? follow->rightPivotDeltaM : 0.0f},
                     {"left_arm_follow_blend",
                      follow ? follow->leftBlend : 1.0f},
                     {"right_arm_follow_blend",
                      follow ? follow->rightBlend : 1.0f},
                     {"camera_still", follow ? follow->cameraStill : false},
                     {"camera_step_deg",
                      follow ? follow->lastCameraStepDeg : 0.0f},
                     {"ragdoll", ragdollModeActive},
                     {"dead", dead},
                     {"pose_tick",
                      static_cast<std::uint32_t>(movementSimulationTick)},
                     {"gait_phase", footIk.valid ? footIk.phase : -1.0f}});
            }
            if (proceduralWorld != nullptr &&
                proceduralProfile.clearance.enabled &&
                hasValidWeapon && equippedSlot >= 1) {
                const auto clearance = AnimationProc::checkWeaponClearance(
                    *this, *proceduralWorld, proceduralProfile,
                    glm::length(aimDirection) > 1e-5f ? aimDirection
                                                      : camForward);
                if (clearance.checked) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Important,
                        "anim.pose.clearance", username,
                        clearance.blocked ? "muzzle clearance blocked"
                                          : "muzzle clearance clear",
                        0,
                        {{"actor", username}, {"weapon", equippedWeaponId},
                         {"blocked", clearance.blocked},
                         {"clearance_m", clearance.clearanceM},
                         {"min_m", proceduralProfile.clearance.minMuzzleClearanceM},
                         {"muzzle", {clearance.muzzle.x, clearance.muzzle.y,
                                     clearance.muzzle.z}}});
                }
            }
        }
    }

    if (DebugConfig::DEBUG_ANIMATION) {
        static float poseDebugTimer2 = 0.0f;
        poseDebugTimer2 -= dt;
        if (poseDebugTimer2 <= 0.0f) {
            poseDebugTimer2 = 1.0f;
            const PhysicalBodyPart* leftArm = nullptr;
            const PhysicalBodyPart* rightArm = nullptr;
            const PhysicalBodyPart* head = nullptr;
            const PhysicalBodyPart* torso = nullptr;
            const PhysicalBodyPart* leftLeg = nullptr;
            const PhysicalBodyPart* rightLeg = nullptr;
            for (const PhysicalBodyPart& part : physicalBody.parts) {
                if (part.name == "leftArm") leftArm = &part;
                if (part.name == "rightArm") rightArm = &part;
                if (part.name == "head") head = &part;
                if (part.name == "torso") torso = &part;
                if (part.name == "leftLeg") leftLeg = &part;
                if (part.name == "rightLeg") rightLeg = &part;
            }
            Debug::log(Debug::Category::Animation,
                "[ANIM] state=%s weapon=%s usePose=%d equipped=%d skeleton=%zu nodes move01=%.2f\n",
                activeAnim.c_str(), weaponId.c_str(), (int)hasWeaponPose, (int)weaponEquipped,
                perfectPoseSkeleton.nodes.size(), move01);
            if (head)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] head perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    head->perfectPose.translation.x, head->perfectPose.translation.y, head->perfectPose.translation.z,
                    head->perfectPose.rotationEuler.x, head->perfectPose.rotationEuler.y, head->perfectPose.rotationEuler.z);
            if (torso)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] torso perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    torso->perfectPose.translation.x, torso->perfectPose.translation.y, torso->perfectPose.translation.z,
                    torso->perfectPose.rotationEuler.x, torso->perfectPose.rotationEuler.y, torso->perfectPose.rotationEuler.z);
            if (leftArm)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] leftArm perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)  physicalPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    leftArm->perfectPose.translation.x, leftArm->perfectPose.translation.y, leftArm->perfectPose.translation.z,
                    leftArm->perfectPose.rotationEuler.x, leftArm->perfectPose.rotationEuler.y, leftArm->perfectPose.rotationEuler.z,
                    leftArm->pose.translation.x, leftArm->pose.translation.y, leftArm->pose.translation.z,
                    leftArm->pose.rotationEuler.x, leftArm->pose.rotationEuler.y, leftArm->pose.rotationEuler.z);
            if (rightArm)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] rightArm perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)  physicalPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    rightArm->perfectPose.translation.x, rightArm->perfectPose.translation.y, rightArm->perfectPose.translation.z,
                    rightArm->perfectPose.rotationEuler.x, rightArm->perfectPose.rotationEuler.y, rightArm->perfectPose.rotationEuler.z,
                    rightArm->pose.translation.x, rightArm->pose.translation.y, rightArm->pose.translation.z,
                    rightArm->pose.rotationEuler.x, rightArm->pose.rotationEuler.y, rightArm->pose.rotationEuler.z);
            if (leftLeg)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] leftLeg perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    leftLeg->perfectPose.translation.x, leftLeg->perfectPose.translation.y, leftLeg->perfectPose.translation.z,
                    leftLeg->perfectPose.rotationEuler.x, leftLeg->perfectPose.rotationEuler.y, leftLeg->perfectPose.rotationEuler.z);
            if (rightLeg)
                Debug::log(Debug::Category::Animation,
                    "[ANIM] rightLeg perfectPose trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                    rightLeg->perfectPose.translation.x, rightLeg->perfectPose.translation.y, rightLeg->perfectPose.translation.z,
                    rightLeg->perfectPose.rotationEuler.x, rightLeg->perfectPose.rotationEuler.y, rightLeg->perfectPose.rotationEuler.z);
        }
    }

    if (DebugConfig::DEBUG_ANIM_ARMS) {
        static float armDebugTimer = 0.0f;
        armDebugTimer -= dt;
        if (armDebugTimer <= 0.0f) {
            armDebugTimer = 0.5f;
            printf("[ANIM_ARMS] state=%s weaponEquipped=%d hasWeaponPose=%d weapon=%s\n",
                   activeAnim.c_str(), (int)weaponEquipped, (int)hasWeaponPose, weaponId.c_str());
            for (const PhysicalBodyPart& part : physicalBody.parts) {
                if (part.name != "leftArm" && part.name != "rightArm") continue;
                printf("[ANIM_ARMS]   %s:\n", part.name.c_str());
                glm::vec3 animTrans(0.0f);
                glm::vec3 animRot(0.0f);
                if (const AnimOverlayResult* overlay =
                        animOverlay.find(part.name)) {
                    animTrans = overlay->translation;
                    animRot = overlay->rotation;
                }
                printf("[ANIM_ARMS]     animKeyframes trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       animTrans.x, animTrans.y, animTrans.z,
                       animRot.x, animRot.y, animRot.z);
                glm::vec3 wpTrans(0.0f);
                glm::vec3 wpRot(0.0f);
                if (hasWeaponPose && weaponPoseCfg) {
                    if (part.name == "leftArm") {
                        wpTrans = weaponPoseCfg->leftArm.translation;
                        wpRot = weaponPoseCfg->leftArm.rotation;
                    } else {
                        wpTrans = weaponPoseCfg->rightArm.translation;
                        wpRot = weaponPoseCfg->rightArm.rotation;
                    }
                }
                printf("[ANIM_ARMS]     weaponPose    trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       wpTrans.x, wpTrans.y, wpTrans.z,
                       wpRot.x, wpRot.y, wpRot.z);
                printf("[ANIM_ARMS]     perfectPose   trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       part.perfectPose.translation.x, part.perfectPose.translation.y, part.perfectPose.translation.z,
                       part.perfectPose.rotationEuler.x, part.perfectPose.rotationEuler.y, part.perfectPose.rotationEuler.z);
                printf("[ANIM_ARMS]     physicalPose  trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       part.pose.translation.x, part.pose.translation.y, part.pose.translation.z,
                       part.pose.rotationEuler.x, part.pose.rotationEuler.y, part.pose.rotationEuler.z);
            }
            const PhysicalBodyPart* leftArm = nullptr;
            const PhysicalBodyPart* rightArm = nullptr;
            for (const PhysicalBodyPart& part : physicalBody.parts) {
                if (part.name == "leftArm") leftArm = &part;
                if (part.name == "rightArm") rightArm = &part;
            }
            if (leftArm && rightArm) {
                printf("[ANIM_ARMS]   symmetry check:\n");
                printf("[ANIM_ARMS]     leftArm.translation.y  = %.3f  rightArm.translation.y  = %.3f  (should be negated)\n",
                       leftArm->perfectPose.translation.y, rightArm->perfectPose.translation.y);
                printf("[ANIM_ARMS]     leftArm.rotationEuler  = (%.1f %.1f %.1f)  rightArm.rotationEuler = (%.1f %.1f %.1f)\n",
                       leftArm->perfectPose.rotationEuler.x, leftArm->perfectPose.rotationEuler.y, leftArm->perfectPose.rotationEuler.z,
                       rightArm->perfectPose.rotationEuler.x, rightArm->perfectPose.rotationEuler.y, rightArm->perfectPose.rotationEuler.z);
            }
        }
    }

    if (DebugConfig::DEBUG_ANIMATION) {
        static float debugTimer = 0.0f;
        debugTimer -= dt;
        if (debugTimer <= 0.0f) {
            debugTimer = 1.0f;
            float tickTime = AnimTick::secondsToAuthoredTicks(animStateTime);
            printf("[ANIM] state=%s tick=%.2f move01=%.2f keyframes=%zu\n",
                   activeAnim.c_str(), tickTime, move01,
                   activeClip ? activeClip->keyframes.size() : 0);
            for (const PhysicalBodyPart& part : physicalBody.parts) {
                printf("[ANIM]   perfectPose %s trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       part.name.c_str(),
                       part.perfectPose.translation.x, part.perfectPose.translation.y, part.perfectPose.translation.z,
                       part.perfectPose.rotationEuler.x, part.perfectPose.rotationEuler.y, part.perfectPose.rotationEuler.z);
                printf("[ANIM]   physical  %s trans=(%.3f %.3f %.3f) rot=(%.1f %.1f %.1f)\n",
                       part.name.c_str(),
                       part.pose.translation.x, part.pose.translation.y, part.pose.translation.z,
                       part.pose.rotationEuler.x, part.pose.rotationEuler.y, part.pose.rotationEuler.z);
            }
        }
    }

    updateModelWorldTransforms();

    // Post-pose lead proof: sample the visible/hit pose, not the pre-correction
    // foot transform used by the solver.
    if (animationTetherDiagnosticActor() == username && !dead && footIk.valid &&
        proceduralProfile.gait.enabled) {
        static std::unordered_map<const Player*, std::uint64_t> lastLeadDiagMs;
        const std::uint64_t nowLead = nowMs();
        const std::uint64_t last = lastLeadDiagMs[this];
        if (last == 0 || nowLead - last >= 1000) {
            lastLeadDiagMs[this] = nowLead;
            const float yawRad = glm::radians(yaw);
            const glm::vec3 leadForward(std::cos(yawRad), std::sin(yawRad),
                                        0.0f);
            AnimationProc::FootLeadSample leftLead;
            AnimationProc::FootLeadSample rightLead;
            AnimationProc::measureFootLead(*this, leadForward, leftLead,
                                           rightLead);
            const float forwardMost = std::max(
                leftLead.valid ? leftLead.aheadM : -1e9f,
                rightLead.valid ? rightLead.aheadM : -1e9f);
            constexpr float kLeadToleranceM = 0.02f;
            constexpr float kContactToleranceM = 0.05f;
            auto contactOkFor = [&](const AnimationProc::FootLeadSample& sample,
                                    const AnimationProc::FootIkLegResult& leg) {
                if (!sample.valid || !leg.planted)
                    return true;
                const float error = sample.footZ - leg.groundZ -
                    proceduralProfile.footIk.groundOffsetM;
                return std::fabs(error) <= kContactToleranceM;
            };
            const bool contactOk =
                contactOkFor(leftLead, footIk.left) &&
                contactOkFor(rightLead, footIk.right);
            const bool satisfied = footIk.leadSatisfied && contactOk &&
                forwardMost + kLeadToleranceM >= footIk.requiredLeadM;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                satisfied ? "anim.gait.lead" : "anim.gait.lead_violation",
                username,
                satisfied ? "grounded lead-foot policy sample"
                          : "grounded lead-foot policy violation",
                (uint32_t)movementSimulationTick,
                {{"actor", username}, {"avatar", avatarName()},
                 {"moving", footIk.moving}, {"phase", footIk.phase},
                 {"speed_mps", speed},
                 {"required_m", footIk.requiredLeadM},
                 {"left_lead_m", footIk.leftLeadM},
                 {"right_lead_m", footIk.rightLeadM},
                 {"forward_most_m", forwardMost},
                 {"left_actual_lead_m", leftLead.valid ? leftLead.aheadM : 0.0f},
                 {"right_actual_lead_m", rightLead.valid ? rightLead.aheadM : 0.0f},
                 {"left_planted", footIk.left.planted},
                 {"right_planted", footIk.right.planted},
                 {"left_actual_foot_z", leftLead.footZ},
                 {"right_actual_foot_z", rightLead.footZ},
                 {"left_ground_z", footIk.left.groundZ},
                 {"right_ground_z", footIk.right.groundZ},
                 {"left_contact_m", leftLead.valid
                      ? leftLead.footZ - footIk.left.groundZ : 0.0f},
                 {"right_contact_m", rightLead.valid
                      ? rightLead.footZ - footIk.right.groundZ : 0.0f},
                 {"contact_ok", contactOk},
                 {"lead_satisfied", satisfied},
                 {"lead_clamped", footIk.leadClamped}});
        }
    }
}
