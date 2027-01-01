#include "combat/player-weapon-runtime.h"
#include "physics/physics-config.h"
#include <nlohmann/json.hpp>
#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "entities/actor-part-transforms.h"
#include "entities/avatar-rig.h"
#include "entities/luau-animation-authoring.h"
#include "entities/luau-rig-replication.h"
#include "gamemode/map-config.h"
#include "ragdoll/ragdoll-replication.h"
#include "player.h"
#include <cstring>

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
#include "animation-gait.h"
#include "animation-tick-rate.h"
#include "animation-movement-state.h"
#include "motion/motion-policy.h"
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
    // R-ARM-AIM-02 independent presentation layer runtime.
    float leftPresentationWeight = -1.0f;
    float rightPresentationWeight = -1.0f;
    float headPresentationWeight = -1.0f;
    glm::quat leftRequestedWorld{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat rightRequestedWorld{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat headRequestedWorld{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasRequestedWorld = false;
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
    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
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

// Per-actor Luau animation composition state. Bounded static table avoids a
// player.h fan-out; entries are cleared when the table grows too large.
struct ScriptAnimPartValue {
    glm::vec3 rotation{0.0f};
    glm::vec3 translation{0.0f};
    glm::vec3 scale{1.0f};
};
struct ScriptAnimLayerTrack {
    std::string clip;
    float time = 0.0f;
    float weight = 0.0f;
};
struct ScriptAnimRuntime {
    std::uint64_t revision = 0;
    std::string stateKey;
    bool hasFrom = false;
    bool hasComposed = false;
    float blendElapsed = 0.0f;
    float blendDuration = 0.0f;
    std::unordered_map<std::string, ScriptAnimPartValue> composed;
    std::unordered_map<std::string, ScriptAnimPartValue> from;
    std::vector<ScriptAnimLayerTrack> layers;
    std::uint32_t lastLogTick = 0;
    std::string lastLogState;
    std::uint64_t lastRejectMs = 0;

    // R-ANIM-LUA-02 procedural runtime state (per actor).
    bool procInitialized = false;
    std::uint64_t procRevision = 0;
    float procPitch[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float procYaw[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    std::uint32_t procLastLogTick = 0;
    std::uint64_t procLastLogRevision = 0;
    AnimationProc::ScriptFootIkState procFootState;
    AnimationProc::ScriptFootIkResult procFootResult;
    bool procFootNeedsAnchor = false;
};
static std::unordered_map<const Player*, ScriptAnimRuntime> gScriptAnimRuntimes;

static int scriptPartIndex(const std::string& name)
{
    if (name == "head") return 0;
    if (name == "torso") return 1;
    if (name == "leftArm") return 2;
    if (name == "rightArm") return 3;
    if (name == "leftLeg") return 4;
    if (name == "rightLeg") return 5;
    return -1;
}

static ScriptAnimPartValue scriptPartFromOverlay(const AnimSampling::OverlayResult& o)
{
    return ScriptAnimPartValue{o.rotation, o.translation, o.scale};
}

static ScriptAnimPartValue scriptBlendPart(const ScriptAnimPartValue& a,
                                           const ScriptAnimPartValue& b,
                                           float t)
{
    ScriptAnimPartValue out;
    out.translation = glm::mix(a.translation, b.translation, t);
    out.scale = glm::mix(a.scale, b.scale, t);
    const glm::quat qa = AnimRotation::eulerXyzDegreesToQuat(a.rotation);
    const glm::quat qb = AnimRotation::eulerXyzDegreesToQuat(b.rotation);
    const glm::quat q = AnimRotation::safeNormalize(
        AnimRotation::slerpShortest(qa, qb, t));
    out.rotation = AnimRotation::eulerXyzDegreesFromQuat(q);
    return out;
}

static glm::mat4 poseMatrix(const ProceduralPose& pose)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), pose.translation);
    m = glm::rotate(m, glm::radians(pose.rotationEuler.x), glm::vec3(1, 0, 0));
    m = glm::rotate(m, glm::radians(pose.rotationEuler.y), glm::vec3(0, 1, 0));
    m = glm::rotate(m, glm::radians(pose.rotationEuler.z), glm::vec3(0, 0, 1));
    m = glm::scale(m, pose.scale);
    return m;
}

// ── R-ANIM-LUA-03: full Luau skeleton ownership ───────────────────────────
namespace LuauAnim {
namespace {

struct OwnedActor
{
    bool active = false;
    std::uint32_t actorId = 0;
    std::string actorKind;
    std::string actorName;
    Player* player = nullptr;
    std::string scriptId;
    std::string sourceHash;
    std::string rigHash;
    std::uint64_t revision = 0;
    std::uint64_t acceptedTick = 0;
    bool hasPose = false;
    std::uint64_t lastSubmittedTick = 0;
    std::uint64_t poseRevision = 0;
    std::string intentId;
    bool primitiveRig = false;
    std::vector<std::string> rigNodes;
    std::vector<std::string> ownedNodes; // empty = full skeleton
    std::uint32_t ownedMask = 0x3fu;
    std::vector<PartPose> neutral;
    std::vector<PartPose> pose;
    std::vector<PartPose> heldParts;      // last valid final pose
    std::vector<PartPose> blendFromParts;
    std::uint64_t blendStartTick = 0;
    int blendTicks = 0;
    bool holdingPrevious = false;
    bool samplePending = true;
    std::uint64_t sampleTick = 0;
    bool scriptClosed = false;
    std::uint64_t lastRenderedRevision = 0;
    bool lastRenderedHadPose = false;
};

std::unordered_map<std::uint32_t, OwnedActor> gOwned;
std::uint64_t gNextRevision = 0;
std::uint64_t gNextIntent = 0;
std::unordered_map<const Player*, std::uint32_t> gPointerActor;

struct ReplicatedOwner
{
    std::uint32_t generation = 0;
    bool full = false;
    bool localPlayer = false;
    std::uint32_t ownedMask = 0;
    std::uint32_t ownershipRevision = 0;
    RagdollReplicationPose lastPose;
};
std::unordered_map<const Player*, ReplicatedOwner> gReplicatedOwners;
bool gLocalReplicatedActive = false;
std::uint32_t gLocalReplicatedMask = 0;
std::uint32_t gLocalReplicatedCount = 0;

bool hasLocalReplicatedFullOwnership()
{
    if (!gLocalReplicatedActive || gLocalReplicatedMask == 0 ||
        gLocalReplicatedCount == 0)
        return false;
    int bits = 0;
    for (std::uint32_t m = gLocalReplicatedMask; m; m &= (m - 1)) ++bits;
    return bits >= static_cast<int>(gLocalReplicatedCount);
}

ReplicatedOwner* findReplicatedOwner(const Player& player)
{
    auto it = gReplicatedOwners.find(&player);
    // A local player replacement can change the Player object while the
    // server-owned claim (actor id) remains active. Reuse the local owner
    // record so legacy cannot run between replacement and the next packet.
    if (it == gReplicatedOwners.end() &&
        mimita::game::playerPtr() == &player) {
        for (auto& entry : gReplicatedOwners) {
            if (entry.second.localPlayer && entry.second.ownedMask != 0) {
                it = gReplicatedOwners.find(entry.first);
                break;
            }
        }
    }
    if (it == gReplicatedOwners.end()) return nullptr;
    // The actor id ownership persists across a respawn generation change;
    // updating generation here avoids a legacy fallback frame between respawn
    // and the next pose packet.
    if (it->second.generation != player.spawnGeneration) {
        if (it->second.ownedMask != 0) {
            it->second.generation = player.spawnGeneration;
        } else {
            gReplicatedOwners.erase(it);
            return nullptr;
        }
    }
    return &it->second;
}

OwnedActor* findByPlayer(const Player* player)
{
    if (!player) return nullptr;
    const auto ptr = gPointerActor.find(player);
    if (ptr == gPointerActor.end()) return nullptr;
    const auto it = gOwned.find(ptr->second);
    return it == gOwned.end() || !it->second.active ? nullptr : &it->second;
}

void hashBytes(std::uint64_t& h, const void* data, std::size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i)
    {
        h ^= bytes[i];
        h *= 1099511628211ull;
    }
}

constexpr const char* kVirtualRigHash = "virtual-canonical-6";
constexpr const char* kCanonicalLimbs[kRagdollLimbCount] = {
    "torso", "head", "leftArm", "rightArm", "leftLeg", "rightLeg"
};

bool isCanonicalLimbName(const std::string& name)
{
    for (const char* limb : kCanonicalLimbs)
        if (name == limb) return true;
    return false;
}

void applyPartChannels(ProceduralPose& target, const PartPose& part);

bool isFullOwnership(const OwnedActor& state)
{
    return state.ownedNodes.empty();
}

bool ownsNodeName(const OwnedActor& state, const std::string& name)
{
    if (isFullOwnership(state)) return true;
    return std::find(state.ownedNodes.begin(), state.ownedNodes.end(), name) !=
           state.ownedNodes.end();
}

std::uint32_t computeOwnedMask(const OwnedActor& state)
{
    std::uint32_t mask = 0;
    if (state.primitiveRig) {
        for (std::size_t i = 0; i < state.rigNodes.size() && i < kMaxLuauRigParts; ++i)
            if (ownsNodeName(state, state.rigNodes[i])) mask |= (1u << i);
        return mask;
    }
    for (int i = 0; i < kRagdollLimbCount; ++i)
        if (ownsNodeName(state, kCanonicalLimbs[i])) mask |= (1u << i);
    return mask;
}

bool primitiveCharacterLayout(ActorParts::PrimitiveRigLayout& layout)
{
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    const AuthoredActor* actor = ActorParts::findPlayerCharacterPrimitive(map);
    return actor && ActorParts::primitiveRigLayout(*actor, map.attachments,
                                                   layout);
}

std::vector<PartPose> resolveFinalParts(const OwnedActor& state)
{
    struct Entry {
        int nodeIndex = -1;
        bool has = false;
        ProceduralPose pose;
    };
    std::unordered_map<std::string, Entry> entries;
    auto apply = [&](const PartPose& part) {
        Entry& e = entries[part.name];
        if (!e.has) {
            e.has = true;
            e.nodeIndex = part.nodeIndex;
        } else if (e.nodeIndex < 0) {
            e.nodeIndex = part.nodeIndex;
        }
        applyPartChannels(e.pose, part);
    };
    const std::vector<PartPose>& source =
        state.holdingPrevious ? state.heldParts : state.neutral;
    for (const PartPose& part : source) apply(part);
    if (!state.holdingPrevious)
        for (const PartPose& part : state.pose) apply(part);
    std::vector<PartPose> out;
    out.reserve(entries.size());
    for (const auto& kv : entries) {
        const Entry& e = kv.second;
        if (!ownsNodeName(state, kv.first)) continue;
        PartPose p;
        p.name = kv.first;
        p.nodeIndex = e.nodeIndex;
        p.hasRotation = true;
        p.hasTranslation = true;
        p.hasScale = true;
        p.rotation = e.pose.rotationEuler;
        p.translation = e.pose.translation;
        p.scale = e.pose.scale;
        out.push_back(std::move(p));
    }
    return out;
}

std::unordered_map<std::string, ProceduralPose> partsToPoseMap(
    const std::vector<PartPose>& parts)
{
    std::unordered_map<std::string, ProceduralPose> out;
    for (const PartPose& part : parts) {
        ProceduralPose p;
        applyPartChannels(p, part);
        out[part.name] = p;
    }
    return out;
}

ProceduralPose blendedPose(const ProceduralPose& a, const ProceduralPose& b,
                           float alpha)
{
    ProceduralPose out;
    out.translation = glm::mix(a.translation, b.translation, alpha);
    const glm::quat qa = AnimRotation::eulerXyzDegreesToQuat(a.rotationEuler);
    const glm::quat qb = AnimRotation::eulerXyzDegreesToQuat(b.rotationEuler);
    out.rotationEuler = AnimRotation::eulerXyzDegreesFromQuat(
        AnimRotation::safeNormalize(AnimRotation::slerpShortest(qa, qb, alpha)));
    out.scale = glm::mix(a.scale, b.scale, alpha);
    return out;
}

std::string computeRigHash(const Player& player)
{
    std::uint64_t h = 1469598103934665603ull;
    const auto& nodes = player.geometry().perfectPoseSkeleton.nodes;
    if (nodes.empty())
        return kVirtualRigHash;
    const auto& rests = player.geometry().perfectPoseSkeleton.restLocalTransforms;
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        hashBytes(h, nodes[i].name.data(), nodes[i].name.size());
        hashBytes(h, &nodes[i].parent, sizeof(nodes[i].parent));
        if (i < rests.size())
            hashBytes(h, &rests[i], sizeof(glm::mat4));
    }
    char text[32]{};
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(h));
    return text;
}

int resolveNode(const Player& player, const std::string& name)
{
    const auto& nodes = player.geometry().perfectPoseSkeleton.nodes;
    for (std::size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].name == name)
            return static_cast<int>(i);
    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts)
        if (part.name == name && part.nodeIndex >= 0 &&
            part.nodeIndex < static_cast<int>(nodes.size()))
            return part.nodeIndex;
    for (const PhysicalBodyPart& part : player.geometry().physicalBody.extraParts)
        if (part.name == name && part.nodeIndex >= 0 &&
            part.nodeIndex < static_cast<int>(nodes.size()))
            return part.nodeIndex;
    return -1;
}

bool validateParts(const Player* player, std::vector<PartPose>& parts,
                   std::string& error,
                   const std::vector<std::string>* namedRig = nullptr)
{
    if (parts.size() > 64)
    {
        error = "pose exceeds 64 parts";
        return false;
    }
    const bool named = namedRig != nullptr && !namedRig->empty();
    const bool virtualRig = !named &&
        (!player || player->geometry().perfectPoseSkeleton.nodes.empty());
    for (PartPose& part : parts)
    {
        if (part.name.empty() || part.name.size() > 96)
        {
            error = "invalid rig node name";
            return false;
        }
        if (part.space != "local")
        {
            error = "unsupported coordinate space: " + part.space;
            return false;
        }
        if (!part.hasRotation && !part.hasTranslation && !part.hasScale)
        {
            error = "part has no authored channel: " + part.name;
            return false;
        }
        const glm::vec3 r = part.rotation;
        const glm::vec3 t = part.translation;
        const glm::vec3 s = part.scale;
        if (!std::isfinite(r.x) || !std::isfinite(r.y) || !std::isfinite(r.z) ||
            !std::isfinite(t.x) || !std::isfinite(t.y) || !std::isfinite(t.z) ||
            !std::isfinite(s.x) || !std::isfinite(s.y) || !std::isfinite(s.z))
        {
            error = "non-finite pose value: " + part.name;
            return false;
        }
        if (std::fabs(r.x) > 3600.0f || std::fabs(r.y) > 3600.0f ||
            std::fabs(r.z) > 3600.0f)
        {
            error = "rotation exceeds authored range: " + part.name;
            return false;
        }
        if (glm::length(t) > 20.0f)
        {
            error = "translation exceeds authored range: " + part.name;
            return false;
        }
        if (s.x < 0.01f || s.y < 0.01f || s.z < 0.01f ||
            s.x > 100.0f || s.y > 100.0f || s.z > 100.0f)
        {
            error = "scale outside 0.01..100: " + part.name;
            return false;
        }
        if (named)
        {
            const auto found = std::find(namedRig->begin(), namedRig->end(),
                                         part.name);
            if (found == namedRig->end())
            {
                error = "unknown rig node: " + part.name;
                return false;
            }
            // Primitive rig nodes are stored as skeleton indices 1..N in
            // rig_info.nodes order; index 0 is __primitive_root.
            part.nodeIndex = static_cast<int>(found - namedRig->begin()) + 1;
            continue;
        }
        if (virtualRig)
        {
            if (!isCanonicalLimbName(part.name))
            {
                error = "unknown rig node: " + part.name;
                return false;
            }
            // Dedicated-server actors have no render skeleton; the canonical
            // six-limb rig is replicated as local rotations and applied by
            // each client's skinned presentation model.
            part.nodeIndex = -1;
            continue;
        }
        const int node = resolveNode(*player, part.name);
        if (node < 0)
        {
            error = "unknown rig node: " + part.name;
            return false;
        }
        part.nodeIndex = node;
    }
    return true;
}

void applyPartChannels(ProceduralPose& target, const PartPose& part)
{
    if (part.hasRotation) target.rotationEuler = part.rotation;
    if (part.hasTranslation) target.translation = part.translation;
    if (part.hasScale) target.scale = part.scale;
}

glm::quat quatFromMat4(const glm::mat4& m)
{
    const glm::mat3 r(m);
    const float det = glm::determinant(r);
    if (!std::isfinite(det) || std::fabs(det) < 1e-10f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    return glm::normalize(glm::quat_cast(r));
}

float quatAngleDeg(const glm::quat& a, const glm::quat& b)
{
    const float d = std::fabs(glm::clamp(glm::dot(a, b), -1.0f, 1.0f));
    return glm::degrees(2.0f * std::acos(d));
}

std::string vec3Text(const glm::vec3& v)
{
    char text[96]{};
    std::snprintf(text, sizeof(text), "%.6f,%.6f,%.6f", v.x, v.y, v.z);
    return text;
}

} // namespace

RigInfo describeRig(const Player* player)
{
    RigInfo info;
    info.accepted = true;
    if (player && ActorParts::isPrimitiveRig(*player))
    {
        info.rigHash = computeRigHash(*player);
        const auto& nodes = player->geometry().perfectPoseSkeleton.nodes;
        for (std::size_t i = 1; i < nodes.size(); ++i)
            info.nodes.push_back(nodes[i].name);
        return info;
    }
    if (!player)
    {
        // Dedicated servers have no Player body for a human actor. When the
        // map authors a playable primitive character, report its real rig
        // order/hash so claims and replicated slots match the client rig.
        ActorParts::PrimitiveRigLayout layout;
        if (primitiveCharacterLayout(layout))
        {
            info.rigHash = layout.hash;
            info.nodes = layout.nodes;
            return info;
        }
    }
    info.rigHash = kVirtualRigHash;
    for (const char* limb : kCanonicalLimbs)
        info.nodes.push_back(limb);
    return info;
}

ClaimOutcome claimActor(std::uint32_t actorId,
                        const std::string& actorKind,
                        const std::string& actorName,
                        Player* player,
                        const std::string& scriptId,
                        const std::string& sourceHash,
                        std::uint64_t tick,
                        const std::vector<PartPose>& neutral,
                        const std::vector<std::string>& ownedNodes)
{
    ClaimOutcome out;
    if (actorId == 0 || sourceHash.empty())
    {
        out.reason = "invalid claim";
        return out;
    }
    const bool primitiveRigBody = player && ActorParts::isPrimitiveRig(*player);
    bool primitiveRig = primitiveRigBody;
    std::vector<std::string> rigNodes;
    std::string rigHash = kVirtualRigHash;
    if (primitiveRigBody)
    {
        const RigInfo info = describeRig(player);
        rigNodes = info.nodes;
        rigHash = info.rigHash;
    }
    else if (!player && actorKind == "player")
    {
        ActorParts::PrimitiveRigLayout layout;
        if (primitiveCharacterLayout(layout))
        {
            primitiveRig = true;
            rigNodes = layout.nodes;
            rigHash = layout.hash;
        }
    }
    if (primitiveRig)
    {
        if (rigNodes.empty() || rigNodes.size() > kMaxLuauRigParts)
        {
            out.reason = rigNodes.empty()
                ? "empty primitive rig"
                : "primitive rig exceeds " +
                      std::to_string(kMaxLuauRigParts) +
                      " replicated parts";
            return out;
        }
    }
    std::vector<PartPose> checkedNeutral = neutral;
    std::string error;
    if (!validateParts(primitiveRig ? player : nullptr, checkedNeutral, error,
                       primitiveRig ? &rigNodes : nullptr))
    {
        out.reason = error;
        return out;
    }
    std::vector<std::string> checkedOwned = ownedNodes;
    if (!checkedOwned.empty()) {
        std::sort(checkedOwned.begin(), checkedOwned.end());
        checkedOwned.erase(std::unique(checkedOwned.begin(), checkedOwned.end()),
                           checkedOwned.end());
        for (const std::string& name : checkedOwned) {
            bool known = false;
            if (primitiveRig) {
                known = std::find(rigNodes.begin(), rigNodes.end(), name) != rigNodes.end();
            } else if (player && !player->geometry().perfectPoseSkeleton.nodes.empty()) {
                known = resolveNode(*player, name) >= 0;
            } else {
                known = isCanonicalLimbName(name);
            }
            if (!known) {
                out.reason = "unknown owned rig node: " + name;
                return out;
            }
        }
    }
    auto it = gOwned.find(actorId);
    const bool sameActivation =
        it != gOwned.end() && it->second.active &&
        it->second.scriptId == scriptId &&
        it->second.sourceHash == sourceHash &&
        it->second.rigHash == rigHash;
    std::vector<std::string> sortedOldOwned;
    if (it != gOwned.end()) sortedOldOwned = it->second.ownedNodes;
    std::sort(sortedOldOwned.begin(), sortedOldOwned.end());
    if (sameActivation && sortedOldOwned == checkedOwned)
    {
        out.accepted = true;
        out.activated = false;
        out.revision = it->second.revision;
        out.rigHash = rigHash;
        return out;
    }

    // Preserve the last valid final pose across a replacement. The new claim
    // holds it until its first pose arrives instead of flashing neutral/rest.
    std::vector<PartPose> previousFinal;
    if (it != gOwned.end() && it->second.active && it->second.hasPose)
        previousFinal = resolveFinalParts(it->second);

    OwnedActor& state = gOwned[actorId];
    state = OwnedActor{};
    state.active = true;
    state.actorId = actorId;
    state.actorKind = actorKind;
    state.actorName = actorName;
    // Never retain a server Npc/Player body pointer: NpcSystem storage can
    // reallocate during roster transitions. Poses are self-contained and
    // applied by each client's presentation Player replica.
    state.player = nullptr;
    state.scriptId = scriptId;
    state.sourceHash = sourceHash;
    state.rigHash = rigHash;
    state.primitiveRig = primitiveRig;
    state.rigNodes = std::move(rigNodes);
    state.ownedNodes = std::move(checkedOwned);
    state.revision = ++gNextRevision;
    state.acceptedTick = tick;
    state.neutral = std::move(checkedNeutral);
    state.ownedMask = computeOwnedMask(state);
    state.heldParts = std::move(previousFinal);
    state.holdingPrevious = !state.heldParts.empty();
    state.hasPose = false;
    state.pose.clear();
    state.samplePending = true;
    state.sampleTick = 0;
    out.accepted = true;
    out.activated = true;
    out.revision = state.revision;
    out.rigHash = rigHash;
    out.ownedMask = state.ownedMask;
    return out;
}

SubmitOutcome submitPose(std::uint32_t actorId,
                         const std::string& scriptId,
                         const std::string& sourceHash,
                         std::uint64_t tick,
                         std::vector<PartPose> parts,
                         double evalMs,
                         int blendTicks)
{
    SubmitOutcome out;
    auto it = gOwned.find(actorId);
    if (it == gOwned.end() || !it->second.active)
    {
        out.reason = "actor is not claimed by Luau animation";
        return out;
    }
    OwnedActor& state = it->second;
    if (state.scriptClosed || state.scriptId != scriptId ||
        state.sourceHash != sourceHash)
    {
        out.reason = "stale script revision";
        return out;
    }
    std::string error;
    if (!validateParts(nullptr, parts, error,
                       state.primitiveRig ? &state.rigNodes : nullptr))
    {
        out.reason = error;
        return out;
    }
    if (!isFullOwnership(state)) {
        for (const PartPose& part : parts) {
            if (!ownsNodeName(state, part.name)) {
                out.reason = "part is not owned by this claim: " + part.name;
                return out;
            }
        }
    }
    const std::string rigHash = state.rigHash;

    const bool firstPose = !state.hasPose;
    const std::vector<PartPose> oldFinal = resolveFinalParts(state);
    if (blendTicks > 0 && !oldFinal.empty()) {
        state.blendFromParts = oldFinal;
        state.blendStartTick = tick;
        state.blendTicks = std::clamp(blendTicks, 1, 120);
    } else {
        state.blendFromParts.clear();
        state.blendTicks = 0;
    }
    state.holdingPrevious = false;
    state.pose = std::move(parts);
    state.hasPose = true;
    state.lastSubmittedTick = tick;
    state.poseRevision += 1;
    state.intentId = "pose-" + std::to_string(++gNextIntent);
    state.heldParts = resolveFinalParts(state);
    const bool intervalSample = tick % 30 == 0;
    const bool due = state.samplePending || firstPose || intervalSample;
    if (due)
    {
        state.samplePending = true;
        state.sampleTick = tick;
    }
    out.accepted = true;
    out.sampleDue = due;
    out.revision = state.revision;
    out.poseRevision = state.poseRevision;
    out.intentId = state.intentId;
    out.rigHash = rigHash;
    (void)evalMs;
    return out;
}

void closeScript(const std::string& scriptId)
{
    for (auto& entry : gOwned)
    {
        OwnedActor& state = entry.second;
        if (!state.active || state.scriptId != scriptId) continue;
        state.scriptClosed = true;
        // Keep pose/poseRevision as the last valid final pose until the
        // replacement script claims and submits, or ownership is released.
        if (!state.heldParts.empty())
            state.holdingPrevious = true;
        state.samplePending = true;
        state.lastRenderedRevision = 0;
        state.lastRenderedHadPose = false;
    }
}

static bool applyOwnedPoseState(OwnedActor* state, Player& player,
                                std::uint64_t tickOverride)
{
    if (!state || !state->active) return false;
    auto& skeleton = player.geometry().perfectPoseSkeleton;
    const std::size_t nodeCount = skeleton.nodes.size();
    if (nodeCount == 0) return false;
    const bool full = isFullOwnership(*state);
    const std::uint32_t tick = static_cast<std::uint32_t>(
        tickOverride != 0 ? tickOverride : player.movementSimulationTick);

    const std::vector<PartPose> targetParts = resolveFinalParts(*state);
    const auto targetMap = partsToPoseMap(targetParts);
    auto fromMap = partsToPoseMap(state->blendFromParts);
    float blendAlpha = 1.0f;
    if (state->blendTicks > 0 && !fromMap.empty()) {
        const double elapsed = tick >= state->blendStartTick
            ? static_cast<double>(tick - state->blendStartTick) : 0.0;
        blendAlpha = static_cast<float>(
            std::clamp(elapsed / static_cast<double>(state->blendTicks), 0.0, 1.0));
    }

    std::vector<ProceduralPose> finalPose(nodeCount);
    std::vector<bool> ownedNode(nodeCount, full);
    for (const PartPose& part : targetParts) {
        int node = part.nodeIndex;
        if (node < 0) node = resolveNode(player, part.name);
        if (node < 0 || node >= static_cast<int>(nodeCount)) continue;
        const std::size_t index = static_cast<std::size_t>(node);
        ownedNode[index] = true;
        ProceduralPose pose = targetMap.count(part.name)
            ? targetMap.at(part.name) : ProceduralPose{};
        const auto fromIt = fromMap.find(part.name);
        if (fromIt != fromMap.end() && blendAlpha < 1.0f)
            pose = blendedPose(fromIt->second, pose, blendAlpha);
        finalPose[index] = pose;
    }
    for (const PartPose& part : state->neutral) {
        int node = part.nodeIndex;
        if (node < 0) node = resolveNode(player, part.name);
        if (node >= 0 && node < static_cast<int>(nodeCount) &&
            ownsNodeName(*state, part.name))
            ownedNode[static_cast<std::size_t>(node)] = true;
    }
    for (const PartPose& part : state->pose) {
        int node = part.nodeIndex;
        if (node < 0) node = resolveNode(player, part.name);
        if (node >= 0 && node < static_cast<int>(nodeCount) &&
            ownsNodeName(*state, part.name))
            ownedNode[static_cast<std::size_t>(node)] = true;
    }

    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        if (!ownedNode[i]) continue;
        const glm::mat4 rest = i < skeleton.restLocalTransforms.size()
            ? skeleton.restLocalTransforms[i] : glm::mat4(1.0f);
        skeleton.nodes[i].localTransform = rest * poseMatrix(finalPose[i]);
    }
    auto applyPart = [&](PhysicalBodyPart& part) {
        if (part.nodeIndex < 0 || part.nodeIndex >= static_cast<int>(nodeCount))
            return;
        if (!ownedNode[static_cast<std::size_t>(part.nodeIndex)]) return;
        const ProceduralPose& pose =
            finalPose[static_cast<std::size_t>(part.nodeIndex)];
        part.pose = pose;
        part.perfectPose = pose;
        part.translationSpring.value = pose.translation;
        part.translationSpring.velocity = glm::vec3(0.0f);
        part.rotationSpring.value = pose.rotationEuler;
        part.rotationSpring.velocity = glm::vec3(0.0f);
    };
    for (PhysicalBodyPart& part : player.geometry().physicalBody.parts) applyPart(part);
    for (PhysicalBodyPart& part : player.geometry().physicalBody.extraParts) applyPart(part);
    if (full) {
        // Full ownership includes the presentation root's animation channels.
        AnimGait::setScriptRenderRootOffset(player, 0.0f);
    }
    player.updateModelWorldTransforms();
    // Bounded: applied evidence is driven by the sample request set by the API
    // owner, never once per applied frame. Activation always samples.
    static std::unordered_map<std::uint32_t, std::uint64_t> lastEmittedTick;
    if (state->samplePending && lastEmittedTick[state->actorId] != tick)
    {
        state->samplePending = false;
        lastEmittedTick[state->actorId] = tick;
        nlohmann::json partsJson = nlohmann::json::array();
        auto addNode = [&](int nodeIndex) {
            if (nodeIndex < 0 || nodeIndex >= static_cast<int>(nodeCount)) return;
            for (const auto& existing : partsJson)
                if (existing.value("node_index", -1) == nodeIndex) return;
            const TransformNode& node = skeleton.nodes[static_cast<std::size_t>(nodeIndex)];
            const glm::mat4 rest = nodeIndex < static_cast<int>(skeleton.restLocalTransforms.size())
                ? skeleton.restLocalTransforms[static_cast<std::size_t>(nodeIndex)]
                : glm::mat4(1.0f);
            const ProceduralPose& fp = finalPose[static_cast<std::size_t>(nodeIndex)];
            const glm::mat4 expectedLocal = rest * poseMatrix(fp);
            const glm::quat expectedQ = quatFromMat4(expectedLocal);
            const glm::quat actualQ = quatFromMat4(node.localTransform);
            const glm::quat worldQ = quatFromMat4(node.worldTransform);
            const glm::vec3 worldPos(node.worldTransform[3]);
            const glm::vec3 localPos(node.localTransform[3]);
            const glm::vec3 expectedPos(expectedLocal[3]);
            const bool authored = std::any_of(
                state->pose.begin(), state->pose.end(),
                [&](const PartPose& p) { return p.nodeIndex == nodeIndex; });
            const int parent = node.parent;
            nlohmann::json parentJson = nullptr;
            if (parent >= 0 && parent < static_cast<int>(nodeCount))
            {
                const TransformNode& pn = skeleton.nodes[static_cast<std::size_t>(parent)];
                parentJson = {
                    {"node", pn.name},
                    {"index", parent},
                    {"local_translation", vec3Text(glm::vec3(pn.localTransform[3]))},
                    {"world_translation", vec3Text(glm::vec3(pn.worldTransform[3]))}};
            }
            partsJson.push_back({
                {"node", node.name},
                {"node_index", nodeIndex},
                {"parent", parent >= 0 && parent < static_cast<int>(nodeCount)
                    ? skeleton.nodes[static_cast<std::size_t>(parent)].name : std::string()},
                {"parent_index", parent},
                {"parent_transform", parentJson},
                {"space", "local"},
                {"source", authored ? "luau_pose" : "luau_neutral"},
                {"requested_rotation_deg",
                 {fp.rotationEuler.x, fp.rotationEuler.y, fp.rotationEuler.z}},
                {"requested_translation",
                 {fp.translation.x, fp.translation.y, fp.translation.z}},
                {"requested_scale", {fp.scale.x, fp.scale.y, fp.scale.z}},
                {"requested_local_quat", {expectedQ.w, expectedQ.x, expectedQ.y, expectedQ.z}},
                {"expected_local_translation", vec3Text(expectedPos)},
                {"applied_local_quat", {actualQ.w, actualQ.x, actualQ.y, actualQ.z}},
                {"applied_local_translation", vec3Text(localPos)},
                {"applied_local_euler_deg",
                 [&]() {
                     const glm::vec3 e = AnimRotation::eulerXyzDegreesFromQuat(actualQ);
                     return nlohmann::json::array({e.x, e.y, e.z});
                 }()},
                {"applied_world_quat", {worldQ.w, worldQ.x, worldQ.y, worldQ.z}},
                {"applied_world_translation", vec3Text(worldPos)},
                {"applied_actor_relative_translation", vec3Text(worldPos - player.pos)},
                {"angular_error_deg", quatAngleDeg(expectedQ, actualQ)},
                {"position_error_m", glm::length(expectedPos - localPos)},
                {"legacy_contribution", full ? 0.0f : 1.0f}});
        };
        for (const char* name : {"head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"})
            addNode(resolveNode(player, name));
        for (const PartPose& p : state->neutral) {
            int node = p.nodeIndex >= 0 ? p.nodeIndex : resolveNode(player, p.name);
            addNode(node);
        }
        for (const PartPose& p : state->pose) {
            int node = p.nodeIndex >= 0 ? p.nodeIndex : resolveNode(player, p.name);
            addNode(node);
        }
        if (partsJson.size() > 24) partsJson.erase(partsJson.begin() + 24, partsJson.end());

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "anim.script.pose_applied",
            state->actorName.empty() ? player.username : state->actorName,
            full ? "Luau-owned pose validated and applied to the final skeleton"
                 : "Luau-owned partial pose applied over legacy unowned channels",
            tick,
            {{"actor_id", state->actorId},
             {"actor", state->actorName.empty() ? player.username : state->actorName},
             {"actor_kind", state->actorKind},
             {"avatar", player.avatarName()},
             {"rig_hash", state->rigHash},
             {"owner_mode", full ? "luau_full" : "luau_partial"},
             {"owned_mask", state->ownedMask},
             {"owned_nodes", state->ownedNodes},
             {"owned_channels", full ? "all_local_rotation_translation_scale"
                                     : "selected_rig_nodes_local_rotation_translation_scale"},
             {"blend_alpha", blendAlpha},
             {"legacy_contribution", full ? 0.0f : 1.0f},
             {"script_id", state->scriptId},
             {"script_hash", state->sourceHash},
             {"revision", state->revision},
             {"pose_revision", state->poseRevision},
             {"pose_intent_id", state->intentId.empty() ? "neutral-hold" : state->intentId},
             {"tick", tick},
             {"has_pose", state->hasPose},
             {"holding_previous", state->holdingPrevious},
             {"script_closed", state->scriptClosed},
             {"parts", partsJson}});
    }
    return true;
}

bool applyOwnedPose(Player& player)
{
    if (mimita::game::playerPtr() == &player &&
        hasLocalReplicatedFullOwnership())
        return true;
    if (ReplicatedOwner* replicated = findReplicatedOwner(player)) {
        // Full replicated ownership skips legacy; the presentation pass owns
        // the skeleton write. Partial ownership returns false so legacy builds
        // the unowned base and applyOwnedPoseOverlay layers the owned nodes.
        return replicated->full;
    }
    OwnedActor* state = findByPlayer(&player);
    if (!state || !state->active) return false;
    if (!isFullOwnership(*state)) return false;
    return applyOwnedPoseState(state, player, 0);
}

void applyOwnedPoseOverlay(Player& player)
{
    if (ReplicatedOwner* replicated = findReplicatedOwner(player)) {
        if (!replicated->full && replicated->ownedMask != 0)
            applyReplicatedLocalPose(player, replicated->lastPose);
        return;
    }
    OwnedActor* state = findByPlayer(&player);
    if (state && state->active && !isFullOwnership(*state))
        applyOwnedPoseState(state, player, 0);
}

bool ownsFullPose(const Player& player)
{
    if (mimita::game::playerPtr() == &player &&
        hasLocalReplicatedFullOwnership())
        return true;
    if (const ReplicatedOwner* replicated = findReplicatedOwner(player))
        return replicated->full;
    const OwnedActor* state = findByPlayer(&player);
    return state && state->active && isFullOwnership(*state);
}

bool ownsRootPresentation(const Player& player)
{
    return ownsFullPose(player);
}

void noteReplicatedLocalOwnership(bool active, std::uint32_t ownedMask,
                                  std::uint32_t count)
{
    gLocalReplicatedActive = active;
    gLocalReplicatedMask = ownedMask;
    gLocalReplicatedCount = count;
}

void bindActor(Player& player, std::uint32_t actorId)
{
    if (actorId != 0) gPointerActor[&player] = actorId;
}

bool applyOwnedPoseForActor(std::uint32_t actorId, Player& player,
                            std::uint64_t tickOverride)
{
    auto it = gOwned.find(actorId);
    if (it == gOwned.end() || !it->second.active) return false;
    gPointerActor[&player] = actorId;
    return applyOwnedPoseState(&it->second, player, tickOverride);
}

bool replicatedRigPose(std::uint32_t actorId, LuauRigPose& out,
                       std::uint64_t tick)
{
    auto it = gOwned.find(actorId);
    if (it == gOwned.end() || !it->second.active)
        return false;
    // Never dereference the cached Player pointer here: practice/roster actors
    // can be destroyed while the claim entry is still present. The replicated
    // local transforms are self-contained in the stored pose.
    const OwnedActor& state = it->second;
    out = LuauRigPose{};
    out.active = true;
    out.sourceTick = static_cast<std::uint32_t>(state.poseRevision);
    out.serverTick = static_cast<std::uint32_t>(tick);
    out.ownershipRevision = static_cast<std::uint32_t>(state.revision);
    out.ownedMask = state.ownedMask;

    const std::vector<PartPose> targetParts = resolveFinalParts(state);
    const auto targetMap = partsToPoseMap(targetParts);
    const auto fromMap = partsToPoseMap(state.blendFromParts);
    const std::uint64_t blendTick = tick != 0 ? tick : state.lastSubmittedTick;
    float blendAlpha = 1.0f;
    if (state.blendTicks > 0 && !fromMap.empty()) {
        const double elapsed = blendTick >= state.blendStartTick
            ? static_cast<double>(blendTick - state.blendStartTick) : 0.0;
        blendAlpha = static_cast<float>(
            std::clamp(elapsed / static_cast<double>(state.blendTicks), 0.0, 1.0));
    }
    auto channelsFor = [&](const std::string& name) {
        ProceduralPose channels;
        const auto targetIt = targetMap.find(name);
        if (targetIt != targetMap.end()) channels = targetIt->second;
        const auto fromIt = fromMap.find(name);
        if (fromIt != fromMap.end() && blendAlpha < 1.0f)
            channels = blendedPose(fromIt->second, channels, blendAlpha);
        return channels;
    };

    const int slotCount = state.primitiveRig
        ? static_cast<int>(std::min<std::size_t>(state.rigNodes.size(),
                                                 kMaxLuauRigParts))
        : kRagdollLimbCount;
    out.count = static_cast<uint8_t>(slotCount);
    for (int i = 0; i < slotCount; ++i) {
        const std::string name = state.primitiveRig
            ? state.rigNodes[static_cast<std::size_t>(i)] : kCanonicalLimbs[i];
        const ProceduralPose channels = channelsFor(name);
        out.limbs[i].translation = channels.translation;
        out.limbs[i].orientation =
            AnimRotation::eulerXyzDegreesToQuat(channels.rotationEuler);
        out.limbs[i].scale = channels.scale;
    }
    return out.count > 0;
}

bool replicatedPose(std::uint32_t actorId, RagdollReplicationPose& out,
                    std::uint64_t tick)
{
    LuauRigPose full;
    if (!replicatedRigPose(actorId, full, tick))
        return false;
    out = RagdollReplicationPose{};
    out.active = true;
    out.mode = RAGDOLL_NET_LUAU;
    out.sourceTick = full.sourceTick;
    out.serverTick = full.serverTick;
    out.ownershipRevision = full.ownershipRevision;
    out.ownedMask = full.ownedMask;
    out.rootPosition = glm::vec3(0.0f);
    out.rootYaw = 0.0f;
    const int slotCount = std::min<int>(full.count, kRagdollLimbCount);
    out.count = static_cast<uint8_t>(slotCount);
    for (int i = 0; i < slotCount; ++i) {
        out.limbs[i].position = full.limbs[i].translation;
        out.limbs[i].orientation = full.limbs[i].orientation;
        out.limbs[i].hitCenter = full.limbs[i].scale;
        out.limbs[i].hitHalf = glm::vec3(0.0f);
    }
    return out.count > 0;
}

bool applyReplicatedLocalPose(Player& player, const RagdollReplicationPose& pose)
{
    if (pose.mode != RAGDOLL_NET_LUAU)
        return false;
    auto& owner = gReplicatedOwners[&player];
    owner.generation = player.spawnGeneration;
    owner.localPlayer = mimita::game::playerPtr() == &player;
    if (!pose.active) {
        owner.full = false;
        owner.ownedMask = 0;
        owner.lastPose = pose;
        return false;
    }
    auto& skeleton = player.geometry().perfectPoseSkeleton;
    if (skeleton.nodes.empty())
        return false;
    const std::uint32_t mask = pose.ownedMask != 0
        ? pose.ownedMask : ((pose.count >= kRagdollLimbCount)
            ? 0x3fu : ((1u << pose.count) - 1u));
    int bitCount = 0;
    for (std::uint32_t bits = mask; bits; bits &= (bits - 1)) ++bitCount;
    owner.ownedMask = mask;
    owner.ownershipRevision = pose.ownershipRevision;
    owner.full = pose.count > 0 && bitCount >= static_cast<int>(pose.count);
    owner.lastPose = pose;
    owner.lastPose.ownedMask = mask;
    if (pose.count == 0)
        return false;

    if (owner.full) {
        for (std::size_t i = 0; i < skeleton.nodes.size(); ++i)
            skeleton.nodes[i].localTransform = i < skeleton.restLocalTransforms.size()
                ? skeleton.restLocalTransforms[i] : glm::mat4(1.0f);
    }
    const bool primitive = ActorParts::isPrimitiveRig(player);
    bool any = false;
    for (int i = 0; i < pose.count && i < kRagdollLimbCount; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        const int node = primitive ? i + 1 : resolveNode(player, kCanonicalLimbs[i]);
        if (node < 0 || node >= static_cast<int>(skeleton.nodes.size()))
            continue;
        const glm::quat q = AnimRotation::safeNormalize(pose.limbs[i].orientation);
        const glm::vec3 t = pose.limbs[i].position;
        glm::vec3 s = pose.limbs[i].hitCenter;
        if (!std::isfinite(s.x) || !std::isfinite(s.y) ||
            !std::isfinite(s.z) || s.x <= 0.0f || s.y <= 0.0f ||
            s.z <= 0.0f)
            s = glm::vec3(1.0f);
        const glm::mat4 rest =
            node < static_cast<int>(skeleton.restLocalTransforms.size())
                ? skeleton.restLocalTransforms[static_cast<std::size_t>(node)]
                : glm::mat4(1.0f);
        skeleton.nodes[static_cast<std::size_t>(node)].localTransform =
            rest * glm::translate(glm::mat4(1.0f), t) *
            glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), s);
        any = true;
    }
    if (any) {
        if (owner.full) {
            // Full ownership includes the presentation root's animation channels.
            AnimGait::setScriptRenderRootOffset(player, 0.0f);
        }
        player.updateModelWorldTransforms();
    }
    if (!primitive && any) {
        // Bounded presentation sample for canonical rigs (about 2 Hz per actor)
        // so client continuity and ownership can be measured after apply.
        const std::uint64_t sampleTick = pose.serverTick != 0
            ? static_cast<std::uint64_t>(pose.serverTick)
            : static_cast<std::uint64_t>(player.movementSimulationTick);
        static std::unordered_map<const Player*, std::uint64_t> lastCanonicalSample;
        if (lastCanonicalSample.size() > 256) lastCanonicalSample.clear();
        std::uint64_t& last = lastCanonicalSample[&player];
        if (last == 0 || sampleTick == 0 || sampleTick >= last + 30) {
            last = sampleTick == 0 ? 1 : sampleTick;
            nlohmann::json parts = nlohmann::json::array();
            for (int i = 0; i < pose.count && i < kRagdollLimbCount; ++i) {
                if ((mask & (1u << i)) == 0) continue;
                const int node = resolveNode(player, kCanonicalLimbs[i]);
                if (node < 0 || node >= static_cast<int>(skeleton.nodes.size()))
                    continue;
                const TransformNode& n = skeleton.nodes[static_cast<std::size_t>(node)];
                const glm::quat localQ = quatFromMat4(n.localTransform);
                const glm::vec3 localEuler =
                    AnimRotation::eulerXyzDegreesFromQuat(localQ);
                parts.push_back({
                    {"node", n.name},
                    {"node_index", node},
                    {"local_euler_deg", {localEuler.x, localEuler.y, localEuler.z}},
                    {"local_translation",
                     {n.localTransform[3].x, n.localTransform[3].y,
                      n.localTransform[3].z}}});
            }
            const char* actorClass = player.remotePresentationReplica
                ? (player.isNpcActor ? "npc_replica" : "remote_human")
                : (mimita::game::playerPtr() == &player ? "local_player"
                                                        : "local_actor");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.script.replicated_applied",
                player.username.empty() ? "actor" : player.username,
                "client applied server-stamped Luau pose",
                static_cast<std::uint32_t>(sampleTick),
                {{"actor", player.username},
                 {"actor_class", actorClass},
                 {"is_local_player", mimita::game::playerPtr() == &player},
                 {"server_tick", pose.serverTick},
                 {"source_tick", pose.sourceTick},
                 {"ownership_revision", owner.ownershipRevision},
                 {"owned_mask", mask},
                 {"owner_mode", owner.full ? "luau_full" : "luau_partial"},
                 {"legacy_contribution", owner.full ? 0.0f : 1.0f},
                 {"parts", std::move(parts)}});
        }
    }
    if (primitive && any) {
        // Bounded client presentation sample for continuity evidence.
        const std::uint64_t tick = pose.serverTick != 0
            ? static_cast<std::uint64_t>(pose.serverTick)
            : static_cast<std::uint64_t>(player.movementSimulationTick);
        static std::unordered_map<const Player*, std::uint64_t> lastSampleTick;
        if (lastSampleTick.size() > 256) lastSampleTick.clear();
        std::uint64_t& last = lastSampleTick[&player];
        if (last == 0 || tick == 0 || tick >= last + 2) {
            last = tick == 0 ? (last == 0 ? 1 : last + 1) : tick;
            nlohmann::json parts = nlohmann::json::array();
            for (int i = 0; i < pose.count && i < kRagdollLimbCount; ++i) {
                if ((mask & (1u << i)) == 0) continue;
                const int node = i + 1;
                if (node >= static_cast<int>(skeleton.nodes.size()))
                    break;
                const TransformNode& n = skeleton.nodes[static_cast<std::size_t>(node)];
                const glm::quat localQ = quatFromMat4(n.localTransform);
                const glm::quat worldQ = quatFromMat4(n.worldTransform);
                parts.push_back({
                    {"node", n.name},
                    {"node_index", node},
                    {"local_translation",
                     {n.localTransform[3].x, n.localTransform[3].y,
                      n.localTransform[3].z}},
                    {"local_quat",
                     {localQ.w, localQ.x, localQ.y, localQ.z}},
                    {"world_translation",
                     {n.worldTransform[3].x, n.worldTransform[3].y,
                      n.worldTransform[3].z}},
                    {"world_quat",
                     {worldQ.w, worldQ.x, worldQ.y, worldQ.z}}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.primitive.pose.applied",
                player.username.empty() ? "primitive" : player.username,
                "client applied interpolated primitive-part Luau pose",
                static_cast<std::uint32_t>(tick),
                {{"actor", player.username},
                 {"tick", tick},
                 {"server_tick", pose.serverTick},
                 {"source_tick", pose.sourceTick},
                 {"owned_mask", mask},
                 {"owner_mode", owner.full ? "luau_full" : "luau_partial"},
                 {"part_count", pose.count},
                 {"parts", std::move(parts)}});
        }
    }
    return any;
}

bool applyReplicatedRigPose(Player& player, const LuauRigPose& pose)
{
    if (!pose.active || pose.count == 0)
        return false;
    auto& skeleton = player.geometry().perfectPoseSkeleton;
    if (skeleton.nodes.empty())
        return false;
    const bool primitive = ActorParts::isPrimitiveRig(player);
    const int count = std::min<int>(pose.count, kMaxLuauRigParts);
    bool any = false;
    for (int i = 0; i < count; ++i) {
        const int node = primitive
            ? i + 1
            : (i < kRagdollLimbCount ? resolveNode(player, kCanonicalLimbs[i]) : -1);
        if (node < 0 || node >= static_cast<int>(skeleton.nodes.size()))
            continue;
        const LuauRigLimbPose& limb = pose.limbs[i];
        glm::vec3 scale = limb.scale;
        if (!std::isfinite(scale.x) || !std::isfinite(scale.y) ||
            !std::isfinite(scale.z) || scale.x <= 0.0f || scale.y <= 0.0f ||
            scale.z <= 0.0f)
            scale = glm::vec3(1.0f);
        glm::vec3 translation = limb.translation;
        if (!std::isfinite(translation.x) || !std::isfinite(translation.y) ||
            !std::isfinite(translation.z))
            translation = glm::vec3(0.0f);
        const glm::quat q = AnimRotation::safeNormalize(limb.orientation);
        const glm::mat4 rest =
            node < static_cast<int>(skeleton.restLocalTransforms.size())
                ? skeleton.restLocalTransforms[static_cast<std::size_t>(node)]
                : glm::mat4(1.0f);
        skeleton.nodes[static_cast<std::size_t>(node)].localTransform =
            rest * glm::translate(glm::mat4(1.0f), translation) *
            glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), scale);
        any = true;
    }
    if (!any) return false;
    player.updateModelWorldTransforms();
    if (primitive && count > kRagdollLimbCount) {
        const std::uint64_t tick = pose.serverTick != 0
            ? static_cast<std::uint64_t>(pose.serverTick)
            : static_cast<std::uint64_t>(player.movementSimulationTick);
        static std::unordered_map<const Player*, std::uint64_t> lastWideSample;
        if (lastWideSample.size() > 256) lastWideSample.clear();
        std::uint64_t& last = lastWideSample[&player];
        if (last == 0 || tick == 0 || tick >= last + 30) {
            last = tick == 0 ? (last == 0 ? 1 : last + 1) : tick;
            nlohmann::json parts = nlohmann::json::array();
            for (int i = 0; i < count; ++i) {
                const int node = i + 1;
                if (node >= static_cast<int>(skeleton.nodes.size())) break;
                const TransformNode& n = skeleton.nodes[static_cast<std::size_t>(node)];
                const glm::quat localQ = quatFromMat4(n.localTransform);
                parts.push_back({
                    {"node", n.name},
                    {"node_index", node},
                    {"local_translation",
                     {n.localTransform[3].x, n.localTransform[3].y,
                      n.localTransform[3].z}},
                    {"local_quat", {localQ.w, localQ.x, localQ.y, localQ.z}}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.primitive.rig.pose.applied",
                player.username.empty() ? "primitive" : player.username,
                "client applied extended primitive-part Luau pose",
                static_cast<std::uint32_t>(tick),
                {{"actor", player.username},
                 {"tick", tick},
                 {"server_tick", pose.serverTick},
                 {"source_tick", pose.sourceTick},
                 {"ownership_revision", pose.ownershipRevision},
                 {"owned_mask", pose.ownedMask},
                 {"part_count", count},
                 {"parts", std::move(parts)}});
        }
    }
    return true;
}

void noteRendered(const Player& player, std::uint64_t frameId)
{
    OwnedActor* state = findByPlayer(&player);
    if (!state)
    {
        // The presentation copy of the local player is a distinct Player
        // instance from the authoritative owner that applied the pose.
        for (auto& entry : gOwned)
        {
            OwnedActor& candidate = entry.second;
            if (candidate.active && candidate.actorKind == "player" &&
                candidate.player && candidate.player->username == player.username)
            {
                state = &candidate;
                break;
            }
        }
    }
    if (!state) return;
    if (state->lastRenderedRevision == state->revision &&
        state->lastRenderedHadPose == state->hasPose)
        return;
    state->lastRenderedRevision = state->revision;
    state->lastRenderedHadPose = state->hasPose;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "anim.script.render_consumed",
        state->actorName.empty() ? player.username : state->actorName,
        "renderer consumed the applied Luau-owned skeleton pose",
        static_cast<std::uint32_t>(player.movementSimulationTick),
        {{"run_seed", "anim.script"},
         {"render_frame_id", frameId},
         {"actor_id", state->actorId},
         {"actor", state->actorName.empty() ? player.username : state->actorName},
         {"actor_kind", state->actorKind},
         {"rig_hash", state->rigHash},
         {"script_hash", state->sourceHash},
         {"revision", state->revision},
         {"pose_revision", state->poseRevision},
         {"pose_intent_id", state->intentId.empty() ? "neutral-hold" : state->intentId},
         {"tick", static_cast<std::uint32_t>(player.movementSimulationTick)},
         {"source", "Player::renderCurrentPose"},
         {"has_pose", state->hasPose}});
}

} // namespace LuauAnim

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

void Player::updateProceduralAnimation(float dt, const glm::vec3& camForward,
                                       const glm::vec3& camPos,
                                       bool movementPressed)
{
    if (LuauAnim::applyOwnedPose(*this))
        return;
    updateProceduralAnimationLegacy(dt, camForward, camPos, movementPressed);
    LuauAnim::applyOwnedPoseOverlay(*this);
}

void Player::updateProceduralAnimationLegacy(float dt, const glm::vec3& camForward, const glm::vec3& camPos, bool movementPressed)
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
                 {"runtime_count", weaponRuntimeState().runtimes.size()},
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
    const auto scriptMotionPolicy = LuauMotionPolicy::active();
    const bool scriptProceduralActive =
        scriptMotionPolicy && scriptMotionPolicy->active &&
        scriptMotionPolicy->animation.enabled &&
        scriptMotionPolicy->animation.procedural.enabled &&
        !meleeExclusivePose && !collisionPoseOnly;
    const MotionProceduralPolicy* scriptProcPolicy =
        scriptProceduralActive
            ? &scriptMotionPolicy->animation.procedural : nullptr;
    // R-ARM-AIM-02 / R-ANIM-LUA-01: layer mode keeps the normal clip state
    // machine and applies procedural neutral/look only to the selected parts.
    const bool scriptProcLayerMode =
        scriptProcPolicy && scriptProcPolicy->mode == "layer";
    const bool scriptProcReplacesAll =
        scriptProceduralActive && !scriptProcLayerMode;
    const MotionAnimationPolicy* scriptAnimPolicy =
        (scriptMotionPolicy && scriptMotionPolicy->active &&
         scriptMotionPolicy->animation.enabled &&
         (!scriptProceduralActive || scriptProcLayerMode) &&
         !meleeExclusivePose && !collisionPoseOnly)
            ? &scriptMotionPolicy->animation : nullptr;

    if (geometry().perfectPoseSkeleton.nodes.empty() ||
        geometry().perfectPoseSkeleton.restLocalTransforms.size() != geometry().perfectPoseSkeleton.nodes.size())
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
                geometry().perfectPoseSkeleton.nodes.size(),
                geometry().perfectPoseSkeleton.restLocalTransforms.size(),
                geometry().physicalBody.parts.size(),
                (int)movementPressed);
            lastAnimEarlySkelLogMs = nowSkel;
        }
        return;
    }
    if (ActorParts::isPrimitiveRig(*this)) {
        // Primitive-part actors are fully posed by authored parts and Luau;
        // legacy avatar procedural/clip layers must not write their skeleton.
        updateModelWorldTransforms();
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
            username.c_str(), geometry().perfectPoseSkeleton.nodes.size(), geometry().physicalBody.parts.size());
        for (const PhysicalBodyPart& bp : geometry().physicalBody.parts) {
            Debug::log(Debug::Category::Animation,
                "[ANIM BONE] %s -> nodeIndex=%d name=%s\n",
                bp.name.c_str(), bp.nodeIndex,
                bp.nodeIndex >= 0 && bp.nodeIndex < (int)geometry().perfectPoseSkeleton.nodes.size()
                    ? geometry().perfectPoseSkeleton.nodes[bp.nodeIndex].name.c_str() : "INVALID");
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
    ScriptAnimRuntime* procRt = nullptr;
    if (scriptProceduralActive) {
        if (gScriptAnimRuntimes.size() > 512)
            gScriptAnimRuntimes.clear();
        procRt = &gScriptAnimRuntimes[this];
        if (!procRt->procInitialized ||
            procRt->procRevision != scriptMotionPolicy->revision) {
            procRt->procInitialized = true;
            procRt->procRevision = scriptMotionPolicy->revision;
            for (int i = 0; i < 6; ++i) {
                procRt->procPitch[i] = 0.0f;
                procRt->procYaw[i] = 0.0f;
            }
            procRt->procFootState = AnimationProc::ScriptFootIkState{};
            procRt->procFootResult = AnimationProc::ScriptFootIkResult{};
            procRt->procFootNeedsAnchor = true;
        }
    }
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
        clearAvatarRig();
        if (!mResolvedAnimAvatar.empty()) {
            animationSet = AvatarAnimationRegistry::instance()
                               .getAnimationSet(mResolvedAnimAvatar,
                                                (std::uint32_t)movementSimulationTick);
            const AvatarRig* r = AvatarAnimationRegistry::instance()
                                     .getRig(mResolvedAnimAvatar);
            if (r) setAvatarRig(*r);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "anim.set.bound", mResolvedAnimAvatar,
            "player bound to avatar animation set",
            (uint32_t)movementSimulationTick,
            {{"avatar", mResolvedAnimAvatar},
             {"set_valid", animationSet && animationSet->valid},
             {"clip_count", animationSet ? animationSet->clips.size() : 0},
             {"has_rig", avatarRig().present},
             {"rig_parts", avatarRig().parts.size()},
             {"movement_mode", avatarRig().movement.mode}},
            __FILE__, __LINE__, __FUNCTION__);
    } else if (!mResolvedAnimAvatar.empty()) {
        // pollReload marks changed entries stale; asking again parses and swaps
        // the set while keeping the cache address held by this Player valid.
        animationSet = AvatarAnimationRegistry::instance()
                           .getAnimationSet(mResolvedAnimAvatar,
                                            (std::uint32_t)movementSimulationTick);
    }

    const AvatarRig& rig = avatarRig();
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
    const std::string assignedNpcClip =
        isNpcActor ? npcAssignedAnimationClip(*this) : std::string();
    auto defaultClip = [&]() -> std::string {
        // R-ANIM-EDITOR-CLIP-01: a replicated NPC whose map preset assigns an
        // authored animation uses it as its idle clip when the avatar animation
        // set contains the clip. Locomotion/reaction/one-shot priorities stay
        // owned by the existing state selection above.
        if (isNpcActor && !assignedNpcClip.empty()) {
            if (animationSet && animationSet->valid &&
                animationSet->clips.count(assignedNpcClip))
                return assignedNpcClip;
            static std::unordered_map<std::string, uint64_t> lastMissingMs;
            const std::string missingKey =
                username + "|" + avatarName() + "|" + assignedNpcClip;
            const uint64_t nowMissing = nowMs();
            auto missingIt = lastMissingMs.find(missingKey);
            if (missingIt == lastMissingMs.end() ||
                nowMissing - missingIt->second >= 1000) {
                if (lastMissingMs.size() > 512)
                    lastMissingMs.clear();
                lastMissingMs[missingKey] = nowMissing;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Animation, StructuredLevel::Errors,
                    "anim.editor.clip_missing", avatarName(),
                    "assigned NPC template animation missing on avatar rig; default idle retained",
                    (uint32_t)movementSimulationTick,
                    {{"actor", username}, {"avatar", avatarName()},
                     {"clip", assignedNpcClip},
                     {"fallback_clip", sm ? sm->def : std::string("idle")},
                     {"source", "map_preset_animation"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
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
    auto preRuntimeIt = weaponRuntimeState().runtimes.find(equippedWeaponId);
    if (preRuntimeIt != weaponRuntimeState().runtimes.end())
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
    std::string scriptStateKey;
    const MotionAnimationStatePolicy* scriptStateCfg = nullptr;
    bool scriptAnimActive = false;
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

    // Luau-authored state/clip policy (R-LUA-MOTION-03). Movement presentation
    // states are owned by the script; locked actions and transient combat
    // reactions keep their shared one-shot clips.
    if (scriptAnimPolicy && lockedClip.empty())
    {
        const bool scriptPreservesReaction =
            selectedState == "hurt" || selectedState == "freeze" ||
            selectedState == "downDash" || selectedState == "dash" ||
            selectedState == "knockback" || selectedState == "respawn";
        if (!scriptPreservesReaction)
        {
            std::string state;
            if (dead)
                state = "dead";
            else if (!ground.stableOnGround)
                state = vel.z > 0.5f ? "jump" : "fall";
            else if (crouching)
                state = nowMoving ? "crouch_walk" : "crouch";
            else if (!nowMoving && (ground.didLand || landAnimTimer > 0.0f) &&
                     scriptAnimPolicy->states.count("land") != 0)
                state = "land";
            else if (nowMoving)
            {
                state = "walk";
                if (glm::length(planarVel) > 0.05f &&
                    glm::length(glm::vec2(camForward)) > 0.01f)
                {
                    const glm::vec2 velDir = glm::normalize(planarVel);
                    const glm::vec2 fwd = glm::normalize(
                        glm::vec2(camForward.x, camForward.y));
                    const float fwdDot = glm::dot(velDir, fwd);
                    const float sideDot = velDir.x * (-fwd.y) + velDir.y * fwd.x;
                    if (std::fabs(sideDot) > std::fabs(fwdDot) * 1.15f &&
                        std::fabs(sideDot) > 0.35f)
                        state = sideDot > 0.0f ? "strafe_right" : "strafe_left";
                    else if (move01 > 1.02f && scriptAnimPolicy->states.count("run") != 0)
                        state = "run";
                }
            }
            else
                state = "idle";

            auto findStatePolicy = [&](const std::string& name)
                -> const MotionAnimationStatePolicy*
            {
                const auto it = scriptAnimPolicy->states.find(name);
                if (it != scriptAnimPolicy->states.end() && it->second.present)
                    return &it->second;
                return nullptr;
            };
            const MotionAnimationStatePolicy* chosen = findStatePolicy(state);
            std::string chosenState = state;
            if (!chosen && (state == "strafe_left" || state == "strafe_right" ||
                            state == "run" || state == "crouch_walk"))
            {
                const char* fallback = state == "crouch_walk" ? "crouch" : "walk";
                chosen = findStatePolicy(fallback);
                chosenState = fallback;
            }
            if (!chosen && (state == "jump" || state == "fall"))
            {
                chosen = findStatePolicy("jump");
                if (!chosen) chosen = findStatePolicy("fall");
                chosenState = chosen ? "jump" : state;
            }
            if (!chosen && state == "land")
            {
                chosen = findStatePolicy("idle");
                chosenState = "idle";
            }
            if (!chosen && !scriptAnimPolicy->layers.empty())
            {
                selectedState = "script:" + state;
                scriptStateKey = state;
                scriptAnimActive = true;
            }
            if (chosen)
            {
                if (findClip(chosen->clip))
                {
                    activeAnim = chosen->clip;
                    selectedState = "script:" + chosenState;
                    selectedPriority = 1000;
                    scriptStateKey = chosenState;
                    scriptStateCfg = chosen;
                    scriptAnimActive = true;
                }
                else
                {
                    const std::uint64_t nowReject = nowMs();
                    static std::uint64_t lastScriptClipRejectMs = 0;
                    if (nowReject - lastScriptClipRejectMs >= 1000)
                    {
                        lastScriptClipRejectMs = nowReject;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Avatar, StructuredLevel::Errors,
                            "anim.script.rejected", avatarName(),
                            "scripted animation clip missing on avatar rig; legacy fallback retained",
                            static_cast<std::uint32_t>(movementSimulationTick),
                            {{"actor", username}, {"avatar", avatarName()},
                             {"script_hash", scriptMotionPolicy->sourceHash},
                             {"revision", scriptMotionPolicy->revision},
                             {"state", chosenState}, {"clip", chosen->clip},
                             {"reason", "clip_missing_on_rig"},
                             {"fallback", "legacy_locomotion"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
    }

    if (scriptProcReplacesAll) {
        // R-ANIM-LUA-02: procedural pose owns every part; legacy clips and
        // their state candidates are bypassed completely.
        activeAnim = "procedural";
        selectedState = "script:procedural";
        selectedPriority = 1000;
        scriptAnimActive = false;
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
             {"assigned_clip", assignedNpcClip},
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
    if (scriptAnimActive || scriptProcReplacesAll) {
        dashWeight = 0.0f;
        freezeWeight = 0.0f;
    }

    // === COMPUTE JSON KEYFRAME ANIMATION ===
    const AnimClip* activeClip = scriptProcReplacesAll
        ? nullptr : findClip(activeAnim);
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
        if (scriptAnimActive && scriptStateCfg)
            animSpeedScale = std::max(0.05f, scriptStateCfg->speed);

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

    // Luau-authored layer composition and transition blending. One pose owner:
    // the composed result is written into the same animOverlay buffer that
    // feeds the shared part loop, then rendered/interpolated as before.
    if (scriptAnimActive && scriptAnimPolicy && scriptMotionPolicy)
    {
        if (gScriptAnimRuntimes.size() > 512)
            gScriptAnimRuntimes.clear();
        ScriptAnimRuntime& rt = gScriptAnimRuntimes[this];
        const std::string key =
            std::to_string(scriptMotionPolicy->revision) + ":" + scriptStateKey;
        const float stateBlend = scriptStateCfg
            ? scriptStateCfg->blendSeconds
            : scriptAnimPolicy->defaultBlendSeconds;
        if (rt.stateKey != key)
        {
            rt.from = rt.composed;
            rt.hasFrom = rt.hasComposed && !rt.from.empty();
            rt.blendElapsed = 0.0f;
            rt.blendDuration = stateBlend;
            rt.stateKey = key;
            rt.revision = scriptMotionPolicy->revision;
        }
        rt.layers.resize(scriptAnimPolicy->layers.size());
        for (size_t li = 0; li < scriptAnimPolicy->layers.size(); ++li)
        {
            const auto& layer = scriptAnimPolicy->layers[li];
            auto& track = rt.layers[li];
            if (track.clip != layer.clip)
            {
                track.clip = layer.clip;
                track.time = 0.0f;
                track.weight = 0.0f;
            }
            track.time += dt * std::max(0.05f, layer.speed);
            const float targetWeight = layer.weight;
            if (layer.blendSeconds <= 0.0001f)
                track.weight = targetWeight;
            else
            {
                const float step = std::max(0.0f, dt) / layer.blendSeconds;
                track.weight += glm::clamp(targetWeight - track.weight,
                                           -step, step);
            }
        }

        static const std::string kScriptParts[6] = {
            "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"};
        std::unordered_map<std::string, ScriptAnimPartValue> toParts;
        toParts.reserve(6);
        for (const std::string& partName : kScriptParts)
        {
            ScriptAnimPartValue value;
            if (const AnimOverlayResult* base = animOverlay.find(partName))
                value = scriptPartFromOverlay(*base);
            for (size_t li = 0; li < scriptAnimPolicy->layers.size(); ++li)
            {
                const auto& layer = scriptAnimPolicy->layers[li];
                if (std::find(layer.parts.begin(), layer.parts.end(), partName) ==
                    layer.parts.end())
                    continue;
                if (rt.layers[li].weight <= 0.0001f)
                    continue;
                const AnimClip* layerClip = findClip(layer.clip);
                if (!layerClip)
                {
                    const std::uint64_t nowReject = nowMs();
                    if (nowReject - rt.lastRejectMs >= 1000)
                    {
                        rt.lastRejectMs = nowReject;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Avatar, StructuredLevel::Errors,
                            "anim.script.rejected", avatarName(),
                            "scripted animation layer clip missing; layer skipped",
                            static_cast<std::uint32_t>(movementSimulationTick),
                            {{"actor", username}, {"avatar", avatarName()},
                             {"script_hash", scriptMotionPolicy->sourceHash},
                             {"revision", scriptMotionPolicy->revision},
                             {"layer", static_cast<int>(li)},
                             {"clip", layer.clip},
                             {"reason", "layer_clip_missing"},
                             {"retained_hash", scriptMotionPolicy->sourceHash}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                    continue;
                }
                float sampleAt = AnimSampling::sampleTick(
                    *layerClip, rt.layers[li].time, 1.0f) +
                    layer.phaseOffsetTicks;
                const float duration =
                    static_cast<float>(std::max(1, layerClip->durationTicks));
                if (layerClip->loop)
                {
                    sampleAt = std::fmod(sampleAt, duration);
                    if (sampleAt < 0.0f) sampleAt += duration;
                }
                else
                {
                    sampleAt = std::clamp(sampleAt, 0.0f,
                                          std::max(0.0f, duration - 1.0f));
                }
                AnimSampling::Sample sample;
                if (!AnimSampling::samplePart(*layerClip, partName,
                                              sampleAt, sample))
                    continue;
                const ScriptAnimPartValue layerValue{
                    AnimRotation::eulerXyzDegreesFromQuat(sample.rotation),
                    sample.translation, sample.scale};
                const float weight = glm::clamp(rt.layers[li].weight, 0.0f, 1.0f);
                value = scriptBlendPart(value, layerValue, weight);
            }
            toParts[partName] = value;
        }

        float blendT = 1.0f;
        if (rt.hasFrom && rt.blendDuration > 0.0001f)
        {
            blendT = glm::clamp(rt.blendElapsed / rt.blendDuration, 0.0f, 1.0f);
            blendT = blendT * blendT * (3.0f - 2.0f * blendT);
        }
        for (const std::string& partName : kScriptParts)
        {
            const ScriptAnimPartValue& targetValue = toParts[partName];
            ScriptAnimPartValue finalValue = targetValue;
            if (rt.hasFrom && blendT < 0.9999f)
            {
                const auto fromIt = rt.from.find(partName);
                if (fromIt != rt.from.end())
                    finalValue = scriptBlendPart(fromIt->second, targetValue,
                                                 blendT);
            }
            rt.composed[partName] = finalValue;
            AnimOverlayResult* overlayValue = animOverlay.findMutable(partName);
            if (overlayValue == nullptr)
            {
                animOverlay.add(partName, AnimOverlayResult{});
                overlayValue = animOverlay.findMutable(partName);
            }
            if (overlayValue)
            {
                overlayValue->rotation = finalValue.rotation;
                overlayValue->translation = finalValue.translation;
                overlayValue->scale = finalValue.scale;
            }
        }
        rt.hasComposed = true;
        if (rt.blendElapsed < rt.blendDuration)
            rt.blendElapsed = std::min(rt.blendDuration,
                                       rt.blendElapsed + std::max(0.0f, dt));

        const std::uint32_t tickNow =
            static_cast<std::uint32_t>(movementSimulationTick);
        if (tickNow % 30 == 1 || rt.lastLogState != rt.stateKey)
        {
            rt.lastLogState = rt.stateKey;
            nlohmann::json layersJson = nlohmann::json::array();
            nlohmann::json masksJson = nlohmann::json::array();
            nlohmann::json weightsJson = nlohmann::json::array();
            for (size_t li = 0; li < scriptAnimPolicy->layers.size(); ++li)
            {
                const auto& layer = scriptAnimPolicy->layers[li];
                layersJson.push_back(layer.clip);
                masksJson.push_back(layer.parts);
                weightsJson.push_back(rt.layers[li].weight);
            }
            nlohmann::json poseJson = nlohmann::json::object();
            for (const std::string& partName : kScriptParts)
            {
                const auto& pv = rt.composed[partName];
                poseJson[partName] = {
                    {"rotation", {pv.rotation.x, pv.rotation.y, pv.rotation.z}},
                    {"translation",
                     {pv.translation.x, pv.translation.y, pv.translation.z}},
                    {"scale", {pv.scale.x, pv.scale.y, pv.scale.z}}};
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.script.pose_applied", avatarName().empty() ? username : avatarName(),
                "scripted animation state/layers applied to pose",
                tickNow,
                {{"actor", username},
                 {"avatar", avatarName()},
                 {"script_hash", scriptMotionPolicy->sourceHash},
                 {"revision", scriptMotionPolicy->revision},
                 {"tick", tickNow},
                 {"state", scriptStateKey},
                 {"clip", activeAnim},
                 {"layers", layersJson},
                 {"masks", masksJson},
                 {"weights", weightsJson},
                 {"blend_seconds", rt.blendDuration},
                 {"blend_alpha", blendT},
                 {"coordinate_space", "actor"},
                 {"applied_pose", poseJson}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Weapon state
    bool weaponEquipped = !dead && hasValidWeapon && (equippedSlot >= 1);
    std::string weaponId = equippedWeaponId;
    std::string poseLookupId = weaponId;
    const WeaponRuntime* currentWeaponRuntime = nullptr;
    auto runtimeIt = weaponRuntimeState().runtimes.find(weaponId);
    if (runtimeIt != weaponRuntimeState().runtimes.end())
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
    // Script animation composition owns the rendered pose; do not let the
    // legacy weapon pose silently overwrite scripted arm layers.
    if (scriptAnimActive || scriptProcReplacesAll) {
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

    // R-ANIM-LUA-02 procedural neutral + look tracking. Luau owns the values,
    // weights, limits and smoothing; this pose owner composes them into the
    // same per-part target used by the shared final pose application. Computed
    // before foot IK so the solver sees the same torso parent pose that will
    // render this tick.
    ScriptAnimPartValue procTargets[6];
    if (scriptProceduralActive && scriptProcPolicy && procRt) {
        for (int i = 0; i < 6; ++i) {
            const auto& n = scriptProcPolicy->neutral[i];
            procTargets[i].rotation = n.present ? n.rotation : glm::vec3(0.0f);
            procTargets[i].translation =
                n.present ? n.translation : glm::vec3(0.0f);
            procTargets[i].scale = n.present ? n.scale : glm::vec3(1.0f);
        }
        const bool lookActive = scriptProcPolicy->lookEnabled &&
            glm::length(camForward) > 0.001f;
        for (int i = 0; i < 4; ++i) {
            const auto& rule = scriptProcPolicy->look[i];
            if (!lookActive || !rule.present) continue;
            const float targetPitch = glm::clamp(
                desiredLookPitch * rule.pitchWeight,
                -rule.pitchLimitDeg, rule.pitchLimitDeg);
            const float targetYaw = glm::clamp(
                lookYawRelDeg * rule.yawWeight,
                -rule.yawLimitDeg, rule.yawLimitDeg);
            const float alpha = rule.smoothingSeconds <= 0.0001f
                ? 1.0f
                : 1.0f - std::exp(-std::max(0.0f, dt) /
                                  rule.smoothingSeconds);
            procRt->procPitch[i] +=
                (targetPitch - procRt->procPitch[i]) * alpha;
            procRt->procYaw[i] +=
                (targetYaw - procRt->procYaw[i]) * alpha;
            const auto& n = scriptProcPolicy->neutral[i];
            const glm::vec3 neutralRotation =
                n.present ? n.rotation : glm::vec3(0.0f);
            const glm::quat qNeutral =
                AnimRotation::eulerXyzDegreesToQuat(neutralRotation);
            const glm::quat qYaw = glm::angleAxis(
                glm::radians(procRt->procYaw[i]), glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::quat qPitch = glm::angleAxis(
                glm::radians(procRt->procPitch[i]), glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::quat q = AnimRotation::safeNormalize(
                qNeutral * qYaw * qPitch);
            procTargets[i].rotation =
                AnimRotation::eulerXyzDegreesFromQuat(q);
        }
        // Ragdoll writeback may have replaced torso/limb local transforms with
        // physical poses after the previous animation tick. Restore the script
        // frame (torso with this tick's look pose, legs with the previous
        // script pose) before the solver samples parent world transforms.
        for (PhysicalBodyPart& part : geometry().physicalBody.parts) {
            if (part.nodeIndex < 0 ||
                part.nodeIndex >= (int)geometry().perfectPoseSkeleton.nodes.size())
                continue;
            if (part.name == "torso") {
                part.pose.rotationEuler = procTargets[1].rotation;
                part.pose.translation = procTargets[1].translation;
                part.pose.scale = procTargets[1].scale;
            }
            const glm::mat4 restM =
                geometry().perfectPoseSkeleton.restLocalTransforms[part.nodeIndex];
            geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform =
                restM * poseMatrix(part.pose);
        }
    }

    // Foot IK is solved from the actor's current world transforms once per
    // fixed tick; the per-leg pitch delta is applied in the part loop before
    // the tether clamp so tether remains the final translation constraint.
    AnimationProc::FootIkResult footIk;
    const bool localProceduralActor = mimita::game::playerPtr() == this;
    const bool nearCameraForIk = localProceduralActor ||
        glm::distance(pos, camPos) < 60.0f;
    if (proceduralWorld != nullptr && !dead && !ragdollModeActive &&
        nearCameraForIk) {
        if (scriptProceduralActive && procRt && scriptProcPolicy &&
            scriptProcPolicy->footIk.enabled) {
            if (procRt->procFootNeedsAnchor) {
                // First tick of a revision: apply the authored neutral pose
                // before sampling foot anchors so legacy-pose feet do not
                // become anchors that exceed the hip-angle budget.
                procRt->procFootNeedsAnchor = false;
                procRt->procFootResult = AnimationProc::ScriptFootIkResult{};
                procRt->procFootResult.ik.skipReason = 6;
                footIk = procRt->procFootResult.ik;
            } else {
                AnimationProc::ScriptFootIkParams params;
                params.stepDistanceM = scriptProcPolicy->footIk.stepDistanceM;
                params.liftHeightM = scriptProcPolicy->footIk.liftHeightM;
                params.stepSeconds = scriptProcPolicy->footIk.stepSeconds;
                params.maxReachM = scriptProcPolicy->footIk.maxReachM;
                params.groundOffsetM = scriptProcPolicy->footIk.groundOffsetM;
                params.maxStepHeightM = scriptProcPolicy->footIk.maxStepHeightM;
                params.responseSeconds = scriptProcPolicy->footIk.responseSeconds;
                params.maxHipAngleDeg = scriptProcPolicy->footIk.maxHipAngleDeg;
                params.basePoseLeft = AnimRotation::eulerXyzDegreesToQuat(
                    procTargets[4].rotation);
                params.basePoseRight = AnimRotation::eulerXyzDegreesToQuat(
                    procTargets[5].rotation);
                procRt->procFootResult = AnimationProc::solveScriptFootIk(
                    *this, *proceduralWorld, params, procRt->procFootState, dt);
                footIk = procRt->procFootResult.ik;
            }
        } else if (!scriptProceduralActive &&
                   proceduralProfile.footIk.enabled && !scriptAnimActive) {
            footIk = AnimationProc::solveFootIk(
                *this, *proceduralWorld, proceduralProfile, dt);
        }
    }

    // === PERFECT POSE GENERATION ===
    for (PhysicalBodyPart& part : geometry().physicalBody.parts)
    {
        if (part.nodeIndex < 0 || part.nodeIndex >= (int)geometry().perfectPoseSkeleton.nodes.size())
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

        if (activeAnim == "idle" && !scriptAnimActive) {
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

        if (adsPose.blend > 0.001f && !meleeExclusivePose && !scriptAnimActive) {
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

        // R-ANIM-LUA-02: procedural target replaces every legacy overlay
        // (clip, idle sway, weapon, ADS, melee) for this part. In R-ARM-AIM-02
        // layer mode only the selected parts are replaced; the normal clip
        // continues to own legs, torso and all unselected parts.
        const int scriptProcPart = scriptPartIndex(part.name);
        const bool partOwnedByProcedure = scriptProceduralActive &&
            (scriptProcReplacesAll ||
             (scriptProcLayerMode && scriptProcPolicy &&
              scriptProcPart >= 0 && scriptProcPolicy->layerParts[scriptProcPart]));
        if (partOwnedByProcedure && scriptProcPart >= 0) {
            target.rotationEuler = procTargets[scriptProcPart].rotation;
            target.translation = procTargets[scriptProcPart].translation;
            target.scale = procTargets[scriptProcPart].scale;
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
                glm::quat local(1.0f, 0.0f, 0.0f, 0.0f);
                bool applyCorrection = true;
                if (leg->correctionIsLocal) {
                    // Scripted foot IK returns an absolute local pose rotation
                    // (already clamped relative to the authored neutral pose).
                    local = leg->correction;
                    const glm::quat posed = glm::normalize(local);
                    if (std::isfinite(posed.w) && std::isfinite(posed.x) &&
                        std::isfinite(posed.y) && std::isfinite(posed.z))
                        target.rotationEuler =
                            AnimRotation::eulerXyzDegreesFromQuat(posed);
                    applyCorrection = false;
                } else {
                    // Legacy gait correction is world-space; conjugate it into
                    // the leg's rest frame and pre-multiply the base pose.
                    const glm::quat prevPose =
                        AnimRotation::eulerXyzDegreesToQuat(part.pose.rotationEuler);
                    const glm::mat3 poseRot = glm::mat3_cast(prevPose);
                    const glm::mat3 worldRot(part.worldTransform);
                    glm::mat3 rest = worldRot;
                    if (std::fabs(glm::determinant(poseRot)) > 1e-8f)
                        rest = worldRot * glm::inverse(poseRot);
                    applyCorrection = std::isfinite(glm::determinant(rest)) &&
                        std::fabs(glm::determinant(rest)) > 1e-8f;
                    if (applyCorrection) {
                        const glm::quat restQuat = glm::quat_cast(rest);
                        local = glm::normalize(
                            glm::inverse(restQuat) * leg->correction * restQuat);
                    }
                }
                if (applyCorrection) {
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

        if (meleeExclusivePose || partOwnedByProcedure) {
            // Exclusive authored pose or Luau procedural pose: use the target
            // exactly; Luau's smoothing is the only temporal smoothing.
            part.pose = target;
            part.translationSpring.value = target.translation;
            part.translationSpring.velocity = glm::vec3(0.0f);
            part.rotationSpring.value = target.rotationEuler;
            part.rotationSpring.velocity = glm::vec3(0.0f);
        } else {
            // Physical body follows perfect pose with spring smoothing
            part.pose.translation =
                springVec3(part.translationSpring, target.translation, 90.0f, 16.0f, dt);
            part.pose.rotationEuler =
                springVec3(part.rotationSpring, target.rotationEuler, 80.0f, 14.0f, dt);
            part.pose.scale = target.scale;
        }

        // Apply to skeleton for rendering
        glm::mat4 restM = geometry().perfectPoseSkeleton.restLocalTransforms[part.nodeIndex];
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
            const LimbPresentation* presentationRule =
                (aimBodyConfig.presentationEnabled() && !partOwnedByProcedure &&
                 (part.name == "leftArm" || part.name == "rightArm" ||
                  part.name == "head"))
                    ? aimBodyConfig.presentation(part.name) : nullptr;
            const bool selectedClipAllowsAim =
                (scriptProcReplacesAll || scriptAnimActive || partOwnedByProcedure)
                    ? false
                    : (activeClip ? activeClip->aimLayer : !meleeExclusivePose);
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
                // R-ARM-AIM-02: configurable camera look direction for this
                // part. Pitch/yaw weights scale look relative to actor facing
                // and are clamped independently; legacy path keeps camera aim.
                glm::vec3 presentationTargetDir = aimDirection;
                if (presentationRule) {
                    const float yawDeg = yaw + glm::clamp(
                        lookYawRelDeg * presentationRule->yawWeight,
                        -presentationRule->yawLimitDeg,
                        presentationRule->yawLimitDeg);
                    const float pitchDeg = glm::clamp(
                        aimBodyPitch * presentationRule->pitchWeight,
                        -presentationRule->pitchLimitDeg,
                        presentationRule->pitchLimitDeg);
                    const float yawRad = glm::radians(yawDeg);
                    const float pitchRad = glm::radians(pitchDeg);
                    presentationTargetDir = glm::vec3(
                        std::cos(pitchRad) * std::cos(yawRad),
                        std::cos(pitchRad) * std::sin(yawRad),
                        std::sin(pitchRad));
                }
                if (gArmAimFollow.size() > 512)
                    gArmAimFollow.clear();
                ArmAimFollowState& layerFollow = gArmAimFollow[this];
                float& presentationWeightState = absoluteHead
                    ? layerFollow.headPresentationWeight
                    : (isLeft ? layerFollow.leftPresentationWeight
                              : layerFollow.rightPresentationWeight);
                float cameraWeight = cameraPoseWeight;
                if (presentationRule) {
                    if (presentationWeightState < 0.0f)
                        presentationWeightState = 0.0f;
                    const float layerBlend = presentationRule->blendSeconds <= 0.0001f
                        ? 1.0f
                        : 1.0f - std::exp(-std::max(0.0f, dt) /
                                          presentationRule->blendSeconds);
                    presentationWeightState +=
                        (presentationRule->locomotionWeight -
                         presentationWeightState) * layerBlend;
                    cameraWeight = glm::clamp(presentationWeightState, 0.0f, 1.0f);
                } else {
                    presentationWeightState = -1.0f;
                }
                glm::vec3 currentDir;
                glm::vec3 targetDir;
                glm::vec3 solveHand{0.0f};
                if (absoluteHead) {
                    // Project character forward is local +X. Head direction is
                    // aimed directly along camera forward from the neck pivot.
                    currentDir = glm::vec3(part.worldTransform[0]);
                    targetDir = presentationTargetDir;
                } else {
                    const glm::vec3 hand =
                        bodyPartHandWorld(*this, part.name.c_str());
                    solveHand = hand;
                    currentDir = hand - pivot;
                    targetDir = presentationTargetDir;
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
                        const glm::quat requestedWorldNow = glm::normalize(
                            (restQuat * qLocal * glm::inverse(restQuat)) *
                            glm::normalize(glm::quat_cast(
                                glm::mat3(part.worldTransform))));
                        glm::quat qAim = glm::slerp(
                            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), qLocal,
                            cameraWeight);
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
                        ArmAimFollowState& follow = layerFollow;
                        if (absoluteHead)
                            follow.headRequestedWorld = requestedWorldNow;
                        else if (isLeft)
                            follow.leftRequestedWorld = requestedWorldNow;
                        else
                            follow.rightRequestedWorld = requestedWorldNow;
                        follow.hasRequestedWorld = true;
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
        geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform = restM * poseM;

        for (BodyPart& legacyPart : geometry().bodyParts)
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
                weaponCollisionState().weaponModelTransform * glm::vec4(weaponCollisionState().weaponMuzzleLocal, 1.0f));
            const glm::vec3 gripWorld = glm::vec3(
                weaponCollisionState().weaponModelTransform * glm::vec4(weaponCollisionState().weaponGripLocal, 1.0f));
            const glm::vec3 rightHand = bodyPartHandWorld(*this, "rightArm");
            const glm::vec3 leftHand = bodyPartHandWorld(*this, "leftArm");
            float sightAlignment = -1.0f;
            const glm::vec3 camForwardN = glm::length(camForward) > 1e-5f
                ? glm::normalize(camForward) : glm::vec3(0.0f);
            if (glm::length(weaponCollisionState().weaponMuzzleLocal) > 1e-4f &&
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
    for (PhysicalBodyPart& part : geometry().physicalBody.extraParts)
    {
        if (part.nodeIndex < 0 || part.nodeIndex >= (int)geometry().perfectPoseSkeleton.nodes.size())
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

        const glm::mat4 restM = geometry().perfectPoseSkeleton.restLocalTransforms[part.nodeIndex];
        geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform =
            restM * poseMatrix(part.pose);
    }

    // R-ANIM-EDITOR-TARGET-01: arbitrary rig/joint nodes not bound to a
    // physical or render part still accept authored overlay tracks. Nodes with
    // no overlay entry keep their rest transform unchanged.
    {
        std::vector<bool> handled(geometry().perfectPoseSkeleton.nodes.size(), false);
        for (const PhysicalBodyPart& part : geometry().physicalBody.parts)
            if (part.nodeIndex >= 0 && part.nodeIndex < (int)handled.size())
                handled[(size_t)part.nodeIndex] = true;
        for (const PhysicalBodyPart& part : geometry().physicalBody.extraParts)
            if (part.nodeIndex >= 0 && part.nodeIndex < (int)handled.size())
                handled[(size_t)part.nodeIndex] = true;
        for (int i = 0; i < (int)geometry().perfectPoseSkeleton.nodes.size(); ++i) {
            if (handled[(size_t)i]) continue;
            if (i >= (int)geometry().perfectPoseSkeleton.restLocalTransforms.size()) break;
            std::string base;
            if (i < (int)geometry().nodes.size()) base = playerBodyPartBaseName(geometry().nodes[(size_t)i].name);
            if (base.empty()) continue;
            const AnimOverlayResult* overlay = animOverlay.find(base);
            if (overlay == nullptr) continue;
            ProceduralPose pose;
            pose.translation = overlay->translation;
            pose.rotationEuler = overlay->rotation;
            pose.scale = overlay->scale;
            const glm::mat4 restM = geometry().perfectPoseSkeleton.restLocalTransforms[(size_t)i];
            geometry().perfectPoseSkeleton.nodes[(size_t)i].localTransform =
                restM * poseMatrix(pose);
        }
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
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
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
                geometry().perfectPoseSkeleton.nodes.size(), move01);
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
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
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
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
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
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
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

    // R-ARM-AIM-02 bounded presentation evidence: camera orientation, active
    // animation state, requested and applied upper-body orientation and error.
    if (aimBodyConfig.enabled() && hasAimData) {
        const std::uint32_t tickNow =
            static_cast<std::uint32_t>(movementSimulationTick);
        const std::uint32_t interval =
            (mimita::game::playerPtr() == this) ? 10u : 30u;
        const auto followIt = gArmAimFollow.find(this);
        const ArmAimFollowState* follow =
            followIt != gArmAimFollow.end() ? &followIt->second : nullptr;
        static std::unordered_map<const Player*, std::uint32_t> gLastPresTick;
        if (gLastPresTick.size() > 512) gLastPresTick.clear();
        std::uint32_t& lastPresTick = gLastPresTick[this];
        if (lastPresTick == 0 || tickNow < lastPresTick ||
            tickNow - lastPresTick >= interval) {
            lastPresTick = tickNow;
            auto quatArray = [](const glm::quat& q) {
                const glm::quat n = glm::normalize(q);
                return nlohmann::json{n.w, n.x, n.y, n.z};
            };
            nlohmann::json partsJson = nlohmann::json::object();
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
                if (part.name != "leftArm" && part.name != "rightArm" &&
                    part.name != "head")
                    continue;
                const glm::quat applied = glm::normalize(
                    glm::quat_cast(glm::mat3(part.worldTransform)));
                glm::quat requested{1.0f, 0.0f, 0.0f, 0.0f};
                float pivotDelta = 0.0f;
                if (follow) {
                    if (part.name == "head") {
                        requested = follow->headRequestedWorld;
                        pivotDelta = follow->headPivotDeltaM;
                    } else if (part.name == "leftArm") {
                        requested = follow->leftRequestedWorld;
                        pivotDelta = follow->leftPivotDeltaM;
                    } else {
                        requested = follow->rightRequestedWorld;
                        pivotDelta = follow->rightPivotDeltaM;
                    }
                }
                const LimbPresentation* rule = aimBodyConfig.presentation(part.name);
                partsJson[part.name] = {
                    {"requested_quaternion_wxyz", quatArray(requested)},
                    {"applied_quaternion_wxyz", quatArray(applied)},
                    {"angular_error_deg", quatAngleDeg(requested, applied)},
                    {"pivot_delta_m", pivotDelta},
                    {"pitch_weight", rule ? rule->pitchWeight : 0.0f},
                    {"yaw_weight", rule ? rule->yawWeight : 0.0f},
                    {"locomotion_weight", rule ? rule->locomotionWeight : 0.0f}};
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.presentation.applied", username,
                "independent camera-follow upper-body presentation sample",
                tickNow,
                {{"actor", username}, {"avatar", avatarName()},
                 {"clip", activeAnim}, {"state", selectedState},
                 {"camera_forward",
                  {aimDirection.x, aimDirection.y, aimDirection.z}},
                 {"camera_yaw_deg", flatYawDeg},
                 {"camera_pitch_deg", desiredLookPitch},
                 {"look_yaw_rel_deg", lookYawRelDeg},
                 {"look_pitch_deg", aimBodyPitch},
                 {"presentation_enabled", aimBodyConfig.presentationEnabled()},
                 {"mode", aimBodyConfig.mode()},
                 {"parts", partsJson}});
        }
    }

    // R-ANIM-LUA-02 bounded procedural pose/foot/ragdoll evidence. The local
    // player is sampled at 6 Hz and NPCs at 2 Hz so look response and foot
    // contact can be measured without flooding the journal.
    if (scriptProceduralActive && procRt && scriptProcPolicy &&
        scriptMotionPolicy) {
        const std::uint32_t tickNow =
            static_cast<std::uint32_t>(movementSimulationTick);
        const std::uint32_t interval = localProceduralActor ? 10u : 30u;
        if (procRt->procLastLogTick == 0 ||
            tickNow < procRt->procLastLogTick ||
            tickNow - procRt->procLastLogTick >= interval ||
            procRt->procLastLogRevision != scriptMotionPolicy->revision) {
            procRt->procLastLogTick = tickNow;
            procRt->procLastLogRevision = scriptMotionPolicy->revision;
            bool finite = true;
            float torsoForwardZ = 0.0f;
            float headForwardZ = 0.0f;
            glm::vec3 torsoWorld(0.0f);
            glm::vec3 headWorld(0.0f);
            glm::vec3 leftPoseRot(0.0f);
            glm::vec3 rightPoseRot(0.0f);
            glm::vec3 leftWorldFoot(0.0f);
            glm::vec3 rightWorldFoot(0.0f);
            glm::vec3 leftWorldHip(0.0f);
            glm::vec3 rightWorldHip(0.0f);
            for (const PhysicalBodyPart& part : geometry().physicalBody.parts) {
                const glm::vec3& p = part.pose.translation;
                const glm::vec3& r = part.pose.rotationEuler;
                const glm::vec3& s = part.pose.scale;
                if (!std::isfinite(p.x) || !std::isfinite(p.y) ||
                    !std::isfinite(p.z) || !std::isfinite(r.x) ||
                    !std::isfinite(r.y) || !std::isfinite(r.z) ||
                    !std::isfinite(s.x) || !std::isfinite(s.y) ||
                    !std::isfinite(s.z))
                    finite = false;
                if (part.name == "torso") {
                    torsoForwardZ = part.worldTransform[0].z;
                    torsoWorld = glm::vec3(part.worldTransform[3]);
                } else if (part.name == "head") {
                    headForwardZ = part.worldTransform[0].z;
                    headWorld = glm::vec3(part.worldTransform[3]);
                } else if (part.name == "leftLeg") {
                    leftPoseRot = part.pose.rotationEuler;
                    leftWorldHip = glm::vec3(part.worldTransform[3]);
                    const glm::vec3 lf =
                        procRt->procFootState.legs[0].hasLocalFoot
                            ? procRt->procFootState.legs[0].localFoot
                            : glm::vec3(0.0f);
                    leftWorldFoot = glm::vec3(
                        part.worldTransform * glm::vec4(lf, 1.0f));
                } else if (part.name == "rightLeg") {
                    rightPoseRot = part.pose.rotationEuler;
                    rightWorldHip = glm::vec3(part.worldTransform[3]);
                    const glm::vec3 rf =
                        procRt->procFootState.legs[1].hasLocalFoot
                            ? procRt->procFootState.legs[1].localFoot
                            : glm::vec3(0.0f);
                    rightWorldFoot = glm::vec3(
                        part.worldTransform * glm::vec4(rf, 1.0f));
                }
            }
            const auto& fr = procRt->procFootResult;
            nlohmann::json fields = {
                {"actor", username},
                {"actor_kind", isNpcActor ? "npc" : "player"},
                {"avatar", avatarName()},
                {"script_hash", scriptMotionPolicy->sourceHash},
                {"revision", scriptMotionPolicy->revision},
                {"tick", tickNow},
                {"state", "procedural"},
                {"neutral_mode", true},
                {"legacy_clip_active", false},
                {"look_pitch_deg", desiredLookPitch},
                {"look_yaw_deg", lookYawRelDeg},
                {"torso_pitch_deg", procRt->procPitch[1]},
                {"torso_yaw_deg", procRt->procYaw[1]},
                {"head_pitch_deg", procRt->procPitch[0]},
                {"head_yaw_deg", procRt->procYaw[0]},
                {"left_arm_pitch_deg", procRt->procPitch[2]},
                {"right_arm_pitch_deg", procRt->procPitch[3]},
                {"left_arm_yaw_deg", procRt->procYaw[2]},
                {"right_arm_yaw_deg", procRt->procYaw[3]},
                {"torso_forward_z", torsoForwardZ},
                {"head_forward_z", headForwardZ},
                {"torso_world",
                 {torsoWorld.x, torsoWorld.y, torsoWorld.z}},
                {"head_world", {headWorld.x, headWorld.y, headWorld.z}},
                {"finite", finite},
                {"foot_ik_enabled", scriptProcPolicy->footIk.enabled},
                {"foot_ik_valid", fr.ik.valid},
                {"foot_ik_skip_reason", fr.ik.skipReason},
                {"ragdoll_active", ragdollModeActive},
                {"grounded", ground.onGround},
                {"world_available", proceduralWorld != nullptr},
                {"left_planted", fr.ik.left.planted},
                {"right_planted", fr.ik.right.planted},
                {"left_stepping", fr.stepping[0]},
                {"right_stepping", fr.stepping[1]},
                {"left_step_progress", fr.stepProgress[0]},
                {"right_step_progress", fr.stepProgress[1]},
                {"left_step_time", fr.stepTime[0]},
                {"right_step_time", fr.stepTime[1]},
                {"foot_state_initialized", procRt->procFootState.initialized},
                {"foot_state_step_count", procRt->procFootState.stepCount},
                {"player_pos", {pos.x, pos.y, pos.z}},
                {"root_offset_z", AnimGait::renderRootOffsetZ(*this)},
                {"root_offset_before", fr.rootOffsetBefore},
                {"root_offset_desired", fr.rootOffsetDesired},
                {"left_sample_valid", fr.sampleValid[0]},
                {"right_sample_valid", fr.sampleValid[1]},
                {"left_anchor_status", fr.anchorStatus[0]},
                {"right_anchor_status", fr.anchorStatus[1]},
                {"left_sample_foot",
                 {fr.sampleFoot[0].x, fr.sampleFoot[0].y, fr.sampleFoot[0].z}},
                {"right_sample_foot",
                 {fr.sampleFoot[1].x, fr.sampleFoot[1].y, fr.sampleFoot[1].z}},
                {"left_sample_hip",
                 {fr.sampleHip[0].x, fr.sampleHip[0].y, fr.sampleHip[0].z}},
                {"right_sample_hip",
                 {fr.sampleHip[1].x, fr.sampleHip[1].y, fr.sampleHip[1].z}},
                {"left_sample_ground_z", fr.sampleGroundZ[0]},
                {"right_sample_ground_z", fr.sampleGroundZ[1]},
                {"left_safe_ground_z", fr.safeGroundZ[0]},
                {"right_safe_ground_z", fr.safeGroundZ[1]},
                {"left_slip_m", fr.slipM[0]},
                {"right_slip_m", fr.slipM[1]},
                {"left_lift_m", fr.groundClearanceM[0]},
                {"right_lift_m", fr.groundClearanceM[1]},
                {"left_clearance_m",
                 fr.ik.left.valid
                     ? (fr.ik.left.foot.z - fr.ik.left.groundZ) * 0.5f : 0.0f},
                {"right_clearance_m",
                 fr.ik.right.valid
                     ? (fr.ik.right.foot.z - fr.ik.right.groundZ) * 0.5f : 0.0f},
                {"left_residual_m", fr.ik.left.residualM},
                {"right_residual_m", fr.ik.right.residualM},
                {"left_delta_deg", fr.ik.left.deltaDeg},
                {"right_delta_deg", fr.ik.right.deltaDeg},
                {"left_incremental_deg", fr.ik.left.incrementalDeg},
                {"right_incremental_deg", fr.ik.right.incrementalDeg},
                {"left_pose_rot",
                 {leftPoseRot.x, leftPoseRot.y, leftPoseRot.z}},
                {"right_pose_rot",
                 {rightPoseRot.x, rightPoseRot.y, rightPoseRot.z}},
                {"left_world_foot",
                 {leftWorldFoot.x, leftWorldFoot.y, leftWorldFoot.z}},
                {"right_world_foot",
                 {rightWorldFoot.x, rightWorldFoot.y, rightWorldFoot.z}},
                {"left_world_hip",
                 {leftWorldHip.x, leftWorldHip.y, leftWorldHip.z}},
                {"right_world_hip",
                 {rightWorldHip.x, rightWorldHip.y, rightWorldHip.z}},
                {"left_correction_q",
                 {fr.ik.left.correction.w, fr.ik.left.correction.x,
                  fr.ik.left.correction.y, fr.ik.left.correction.z}},
                {"right_correction_q",
                 {fr.ik.right.correction.w, fr.ik.right.correction.x,
                  fr.ik.right.correction.y, fr.ik.right.correction.z}},
                {"left_reach_limited", fr.ik.left.reachLimited},
                {"right_reach_limited", fr.ik.right.reachLimited},
                {"left_foot", {fr.ik.left.foot.x, fr.ik.left.foot.y,
                               fr.ik.left.foot.z}},
                {"right_foot", {fr.ik.right.foot.x, fr.ik.right.foot.y,
                                fr.ik.right.foot.z}},
                {"left_target", {fr.ik.left.target.x, fr.ik.left.target.y,
                                 fr.ik.left.target.z}},
                {"right_target", {fr.ik.right.target.x, fr.ik.right.target.y,
                                  fr.ik.right.target.z}},
                {"left_ground_z", fr.ik.left.groundZ},
                {"right_ground_z", fr.ik.right.groundZ},
                {"step_count", fr.stepCount},
                {"ragdoll_enabled", scriptProcPolicy->ragdoll.enabled},
                {"ragdoll_mode", scriptProcPolicy->ragdoll.mode}};
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.procedural.pose",
                avatarName().empty() ? username : avatarName(),
                "Luau procedural pose, look tracking and planted-foot sample",
                tickNow, fields, __FILE__, __LINE__, __FUNCTION__);
            if (!finite) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Errors,
                    "anim.procedural.invalid",
                    avatarName().empty() ? username : avatarName(),
                    "procedural pose produced a non-finite value",
                    tickNow,
                    {{"actor", username},
                     {"actor_kind", isNpcActor ? "npc" : "player"},
                     {"revision", scriptMotionPolicy->revision},
                     {"tick", tickNow}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            const bool footViolation =
                (fr.ik.left.planted && fr.slipM[0] > 0.08f) ||
                (fr.ik.right.planted && fr.slipM[1] > 0.08f) ||
                (fr.stepping[0] && fr.stepProgress[0] > 0.05f &&
                 fr.stepProgress[0] < 0.95f && fr.groundClearanceM[0] < 0.02f) ||
                (fr.stepping[1] && fr.stepProgress[1] > 0.05f &&
                 fr.stepProgress[1] < 0.95f && fr.groundClearanceM[1] < 0.02f);
            if (footViolation) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Errors,
                    "anim.procedural.foot_violation",
                    avatarName().empty() ? username : avatarName(),
                    "planted-foot slip or step clearance exceeded budget",
                    tickNow,
                    {{"actor", username},
                     {"actor_kind", isNpcActor ? "npc" : "player"},
                     {"revision", scriptMotionPolicy->revision},
                     {"tick", tickNow},
                     {"left_slip_m", fr.slipM[0]},
                     {"right_slip_m", fr.slipM[1]},
                     {"left_lift_m", fr.groundClearanceM[0]},
                     {"right_lift_m", fr.groundClearanceM[1]}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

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
