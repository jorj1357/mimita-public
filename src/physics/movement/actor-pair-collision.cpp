// 2026-10-20
/* purpose
* Implement the first shared actor-pair collision slice: broadphase grid,
* swept capsule contact, flat-top support/carry, and impact-angle push.
* One path for every actor pairing; no player/NPC/monster special cases.
* Does NOT own world collision, damage, rendering, or network transport.
*/
// Crouch anchor geometry owner: docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01.
#include "physics/collision-primitives.h"
#include "physics/movement/actor-pair-collision.h"
// Owner spec: docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01
#include "physics/movement/crouch-capsule.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/actor-contact-policy-api.h"

// Shared so visibility/debug rendering shows the same shape the solver uses.
// A zero dead_capsule_length_m means "derive from the standing capsule height".
Capsule actorPairCapsuleFor(const ActorCollisionProfile& profile,
                            const glm::vec3& pos, float yaw,
                            float sizeScale, bool dead, float heightScale,
                            int crouchAnchorMode)
{
    const float scale = std::max(sizeScale, 0.001f);
    const float radius = std::max(profile.capsuleRadiusM * scale, 0.01f);
    const float height = std::max(profile.capsuleHeightM * scale *
        std::clamp(heightScale, 0.1f, 1.0f), radius * 2.0f);

    if (dead)
    {
        const float feetZ = pos.z - height * 0.5f;
        const float centerZ = feetZ + radius;
        const float authoredLength = profile.deadCapsuleLengthM > 0.0f
            ? profile.deadCapsuleLengthM * scale : height;
        const float length = std::max(authoredLength, radius * 2.0f);
        const float halfAxis = std::max(0.0f, length * 0.5f - radius);
        const glm::vec3 axis(std::cos(yaw) * halfAxis,
                             std::sin(yaw) * halfAxis,
                             0.0f);
        const glm::vec3 center(pos.x, pos.y, centerZ);
        Capsule cap;
        cap.a = center - axis;
        cap.b = center + axis;
        cap.r = radius;
        return cap;
    }

    return makeCrouchAnchoredCapsule(
        pos, profile.capsuleHeightM * scale, radius, heightScale,
        crouchAnchorMode);
}

namespace {

constexpr float kContactMargin = 0.002f;
constexpr float kSupportUpwardTolerance = 0.5f;
constexpr float kVelocityEpsilon = 1e-5f;

struct CellEntry
{
    std::uint64_t key = 0;
    std::uint32_t rank = 0;
};

struct PairEntry
{
    std::uint32_t a = 0;
    std::uint32_t b = 0;
};

struct ContactLogThrottleEntry
{
    std::uint64_t actorA = 0;
    std::uint64_t actorB = 0;
    std::chrono::steady_clock::time_point lastLogged{};
    bool occupied = false;
};

bool shouldLogActorPairContact(const ActorPairCollisionActor& a,
                               const ActorPairCollisionActor& b)
{
    static thread_local std::array<ContactLogThrottleEntry, 128> entries{};
    static thread_local std::size_t nextEntry = 0;
    static thread_local auto lastAnyContactLog =
        std::chrono::steady_clock::time_point::min();
    const auto now = std::chrono::steady_clock::now();
    std::uint64_t keyA = actorPairKey(a.kind, a.id);
    std::uint64_t keyB = actorPairKey(b.kind, b.id);
    if (keyB < keyA)
        std::swap(keyA, keyB);

    ContactLogThrottleEntry* matching = nullptr;
    for (ContactLogThrottleEntry& entry : entries)
    {
        if (entry.occupied && entry.actorA == keyA && entry.actorB == keyB)
        {
            matching = &entry;
            break;
        }
    }
    if (matching && now - matching->lastLogged < std::chrono::seconds(1))
        return false;
    if (lastAnyContactLog != std::chrono::steady_clock::time_point::min() &&
        now - lastAnyContactLog < std::chrono::milliseconds(100))
        return false;

    ContactLogThrottleEntry& slot = matching
        ? *matching : entries[nextEntry++ % entries.size()];
    slot = {keyA, keyB, now, true};
    lastAnyContactLog = now;
    return true;
}

const char* actorKindName(ActorPairKind kind)
{
    return kind == ActorPairKind::Player ? "player" : "npc";
}

struct Scratch
{
    std::vector<std::uint32_t> order;
    std::vector<std::uint64_t> keys;
    std::vector<CellEntry> cells;
    std::vector<PairEntry> pairs;
    std::unordered_set<std::uint64_t> pairKeys;
};

Scratch& scratch()
{
    static thread_local Scratch s;
    return s;
}

std::uint64_t makeCellKey(int x, int y, int z)
{
    constexpr std::uint64_t mask = (1ull << 21) - 1ull;
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) & mask) |
           ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) & mask) << 21) |
           ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(z)) & mask) << 42);
}

int clampedCellCoord(float value, float cellSize)
{
    const double raw = std::floor(static_cast<double>(value) / static_cast<double>(cellSize));
    if (!std::isfinite(raw))
        return 0;
    constexpr int limit = (1 << 20) - 1;
    return std::clamp(static_cast<int>(raw), -limit, limit);
}

Capsule makeActorCapsule(const ActorPairCollisionActor& actor,
                         const glm::vec3& pos)
{
    if (!actor.profile)
        return Capsule{pos, pos, 0.7f};
    return actorPairCapsuleFor(*actor.profile, pos, actor.yaw,
                               actor.sizeScale, actor.dead, actor.heightScale,
                               actor.crouchAnchorMode);
}

Capsule translated(const Capsule& cap, const glm::vec3& move)
{
    Capsule out = cap;
    out.a += move;
    out.b += move;
    return out;
}

float capsuleBottom(const Capsule& cap)
{
    return std::min(cap.a.z, cap.b.z) - cap.r;
}

float capsuleTop(const Capsule& cap)
{
    return std::max(cap.a.z, cap.b.z) + cap.r;
}

glm::vec2 capsuleCenterXY(const Capsule& cap)
{
    return glm::vec2((cap.a.x + cap.b.x) * 0.5f,
                     (cap.a.y + cap.b.y) * 0.5f);
}

float horizontalDistanceToCapsule(const glm::vec2& point, const Capsule& cap)
{
    const glm::vec2 a(cap.a.x, cap.a.y);
    const glm::vec2 b(cap.b.x, cap.b.y);
    const glm::vec2 ab = b - a;
    const float length2 = glm::dot(ab, ab);
    if (length2 <= 1e-10f)
        return glm::length(point - a);
    const float t = glm::clamp(glm::dot(point - a, ab) / length2, 0.0f, 1.0f);
    return glm::length(point - (a + ab * t));
}

void closestSegmentSegment(const glm::vec3& p1, const glm::vec3& q1,
                           const glm::vec3& p2, const glm::vec3& q2,
                           glm::vec3& c1, glm::vec3& c2)
{
    const glm::vec3 d1 = q1 - p1;
    const glm::vec3 d2 = q2 - p2;
    const glm::vec3 r = p1 - p2;
    const float a = glm::dot(d1, d1);
    const float e = glm::dot(d2, d2);
    const float f = glm::dot(d2, r);

    float s = 0.0f;
    float t = 0.0f;

    if (a <= 1e-12f && e <= 1e-12f)
    {
        c1 = p1;
        c2 = p2;
        return;
    }
    if (a <= 1e-12f)
    {
        s = 0.0f;
        t = glm::clamp(f / e, 0.0f, 1.0f);
    }
    else
    {
        const float c = glm::dot(d1, r);
        if (e <= 1e-12f)
        {
            t = 0.0f;
            s = glm::clamp(-c / a, 0.0f, 1.0f);
        }
        else
        {
            const float b = glm::dot(d1, d2);
            const float denom = a * e - b * b;
            if (denom != 0.0f)
                s = glm::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
            else
                s = 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f)
            {
                t = 0.0f;
                s = glm::clamp(-c / a, 0.0f, 1.0f);
            }
            else if (t > 1.0f)
            {
                t = 1.0f;
                s = glm::clamp((b - c) / a, 0.0f, 1.0f);
            }
        }
    }

    c1 = p1 + d1 * s;
    c2 = p2 + d2 * t;
}

float capsuleDistance(const Capsule& a, const Capsule& b,
                      glm::vec3* outA = nullptr, glm::vec3* outB = nullptr)
{
    glm::vec3 ca;
    glm::vec3 cb;
    closestSegmentSegment(a.a, a.b, b.a, b.b, ca, cb);
    if (outA) *outA = ca;
    if (outB) *outB = cb;
    return glm::length(ca - cb);
}

bool sweepCapsulePair(const Capsule& startA, const Capsule& startB,
                      const glm::vec3& relativeMove, float combinedRadius,
                      float& outT)
{
    const float startDistance = capsuleDistance(startA, startB);
    if (startDistance <= combinedRadius)
    {
        outT = 0.0f;
        return true;
    }

    const float moveLength = glm::length(relativeMove);
    if (moveLength <= kVelocityEpsilon)
        return false;

    const float stepLength = std::max(
        0.02f, std::min(combinedRadius * 0.5f, 0.25f));
    const int steps = std::clamp(
        static_cast<int>(std::ceil(moveLength / stepLength)), 1, 128);

    float previousT = 0.0f;
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        if (capsuleDistance(translated(startA, relativeMove * t), startB) <=
            combinedRadius)
        {
            float lo = previousT;
            float hi = t;
            for (int iteration = 0; iteration < 8; ++iteration)
            {
                const float mid = (lo + hi) * 0.5f;
                if (capsuleDistance(translated(startA, relativeMove * mid),
                                    startB) <= combinedRadius)
                    hi = mid;
                else
                    lo = mid;
            }
            outT = hi;
            return true;
        }
        previousT = t;
    }
    return false;
}

glm::vec3 fallbackNormal(const Capsule& a, const Capsule& b,
                         const glm::vec3& relativeMove)
{
    const glm::vec3 delta = (a.a + a.b) * 0.5f - (b.a + b.b) * 0.5f;
    const float deltaLength2 = glm::dot(delta, delta);
    if (deltaLength2 > 1e-10f)
        return delta / std::sqrt(deltaLength2);
    const float moveLength2 = glm::dot(relativeMove, relativeMove);
    if (moveLength2 > 1e-10f)
        return relativeMove / std::sqrt(moveLength2);
    return glm::vec3(0.0f, 0.0f, 1.0f);
}

float pushSpeedFor(const ActorCollisionPushTuning& p, float impactSpeed,
                   float directness)
{
    mimita_collision_policy::ActorPairPolicyV1 request{};
    request.version = mimita_collision_policy::ABI_VERSION;
    request.structSize = sizeof(request);
    request.weakHitDistanceM = p.weakHitDistanceM;
    request.weakHitMotionSeconds = p.weakHitMotionSeconds;
    request.minImpactSpeedMps = p.minImpactSpeedMps;
    request.maxImpactSpeedMps = p.maxImpactSpeedMps;
    request.impactSpeedCurveExponent = p.impactSpeedCurveExponent;
    request.impactAngleMinScale = p.impactAngleMinScale;
    request.impactAngleCurveExponent = p.impactAngleCurveExponent;
    request.maxKnockbackSpeedMps = p.maxKnockbackSpeedMps;
    request.impactSpeed = impactSpeed;
    request.directness = directness;
    if (ModuleHost::instance().collisionActorPairPolicy(&request))
        return request.outPushSpeed;

    const float weakSpeed = p.weakHitDistanceM /
        std::max(0.01f, p.weakHitMotionSeconds);
    const float denominator = std::max(1e-6f, p.maxImpactSpeedMps - p.minImpactSpeedMps);
    const float u = glm::clamp((impactSpeed - p.minImpactSpeedMps) / denominator,
                               0.0f, 1.0f);
    const float speedCurve = std::pow(u, std::max(0.01f, p.impactSpeedCurveExponent));
    const float angleScale = p.impactAngleMinScale +
        (1.0f - p.impactAngleMinScale) *
            std::pow(glm::clamp(directness, 0.0f, 1.0f),
                     std::max(0.01f, p.impactAngleCurveExponent));
    const float knockback = std::max(weakSpeed, p.maxKnockbackSpeedMps * speedCurve) *
                            angleScale;
    return std::min(knockback, p.maxKnockbackSpeedMps);
}

bool addPush(ActorPairCollisionOutput& target,
             const ActorPairCollisionActor& targetActor,
             const glm::vec3& direction, float impactSpeed, float directness)
{
    if (targetActor.staticCollider || targetActor.dead || !targetActor.profile)
        return false;
    const float speed = pushSpeedFor(targetActor.profile->push,
                                     impactSpeed, directness);
    if (speed <= kVelocityEpsilon)
        return false;
    target.externalImpulse += direction * speed;
    target.pushed = true;
    return true;
}

bool trySetSupport(std::uint32_t upperRank, std::uint32_t lowerRank,
                   const Capsule& upper, const Capsule& lower,
                   const ActorPairCollisionActor& upperActor,
                   const ActorPairCollisionActor& lowerActor,
                   ActorPairCollisionOutput& upperOutput,
                   ActorPairCollisionOutput& lowerOutput)
{
    if (upperActor.staticCollider || upperActor.dead || !upperActor.profile)
        return false;
    const std::uint64_t supportKey = actorPairKey(lowerActor.kind, lowerActor.id);
    const bool continuingSupport = upperActor.previousSupportKey == supportKey;
    if (upperOutput.onGround && !continuingSupport)
        return false;

    const float upperBottom = capsuleBottom(upper);
    const float lowerTop = capsuleTop(lower);
    if (upperBottom <= capsuleBottom(lower))
        return false;

    const glm::vec2 upperCenter = capsuleCenterXY(upper);
    if (horizontalDistanceToCapsule(upperCenter, lower) >= upper.r + lower.r)
        return false;

    const float relativeVertical = upperOutput.vel.z - lowerOutput.vel.z;
    const float approachSpeed = std::max(0.0f, -relativeVertical);

    mimita_collision_policy::ActorPairPolicyV1 request{};
    request.version = mimita_collision_policy::ABI_VERSION;
    request.structSize = sizeof(request);
    if (continuingSupport)
        request.flags |= mimita_collision_policy::ACTOR_PAIR_CONTINUING_SUPPORT;
    if (upperOutput.onGround)
        request.flags |= mimita_collision_policy::ACTOR_PAIR_UPPER_ON_GROUND;
    const ActorCollisionPushTuning& push = upperActor.profile->push;
    request.supportTopToleranceM = push.supportTopToleranceM;
    request.supportSnapMaxM = push.supportSnapMaxM;
    request.supportMaxImpactSpeedMps = push.supportMaxImpactSpeedMps;
    request.upperBottom = upperBottom;
    request.lowerTop = lowerTop;
    request.relativeVertical = relativeVertical;
    request.approachSpeed = approachSpeed;

    float supportDelta = lowerTop - upperBottom;
    bool supported = false;
    if (ModuleHost::instance().collisionActorPairPolicy(&request)) {
        supported = request.outSupport != 0;
        supportDelta = request.outSupportDeltaZ;
    } else {
        const bool withinTopBand =
            upperBottom >= lowerTop - push.supportTopToleranceM &&
            upperBottom <= lowerTop + push.supportSnapMaxM;
        supported = withinTopBand &&
            relativeVertical <= kSupportUpwardTolerance &&
            approachSpeed <= push.supportMaxImpactSpeedMps;
    }
    if (!supported)
        return false;

    upperOutput.pos.z += supportDelta;
    upperOutput.vel.z = std::max(upperOutput.vel.z, 0.0f) +
                        std::max(lowerOutput.vel.z, 0.0f);
    upperOutput.onGround = true;
    upperOutput.stableOnGround = true;
    upperOutput.supportKey = supportKey;
    upperOutput.supportVelocity = lowerOutput.vel;
    upperOutput.corrected = true;
    (void)upperRank;
    (void)lowerRank;
    return true;
}

void resolvePair(std::uint32_t rankA, std::uint32_t rankB,
                 const ActorPairCollisionActor* actors,
                 const std::vector<std::uint32_t>& order,
                 ActorPairCollisionOutput* outputs,
                 ActorPairCollisionStats& stats,
                 const char* source,
                 std::uint32_t tick)
{
    const std::uint32_t indexA = order[rankA];
    const std::uint32_t indexB = order[rankB];
    const ActorPairCollisionActor& actorA = actors[indexA];
    const ActorPairCollisionActor& actorB = actors[indexB];
    if (actorA.staticCollider && actorB.staticCollider)
        return;

    ++stats.narrowPairs;

    const Capsule startA = makeActorCapsule(actorA, actorA.prevPos);
    const Capsule startB = makeActorCapsule(actorB, actorB.prevPos);
    const glm::vec3 endMoveA = outputs[indexA].pos - actorA.prevPos;
    const glm::vec3 endMoveB = outputs[indexB].pos - actorB.prevPos;
    const glm::vec3 requestedEndA = outputs[indexA].pos;
    const glm::vec3 requestedEndB = outputs[indexB].pos;
    const glm::vec3 relativeMove = endMoveA - endMoveB;
    const float combinedRadius = startA.r + startB.r;

    float t = 0.0f;
    if (!sweepCapsulePair(startA, startB, relativeMove, combinedRadius, t))
        return;

    ++stats.contacts;
    const bool aPlayer = actorA.kind == ActorPairKind::Player;
    const bool bPlayer = actorB.kind == ActorPairKind::Player;
    if (aPlayer && bPlayer)
        ++stats.playerPlayerContacts;
    else if (!aPlayer && !bPlayer)
        ++stats.npcNpcContacts;
    else
        ++stats.playerNpcContacts;

    glm::vec3 contactPosA = actorA.prevPos + endMoveA * t;
    glm::vec3 contactPosB = actorB.prevPos + endMoveB * t;
    Capsule capA = makeActorCapsule(actorA, contactPosA);
    Capsule capB = makeActorCapsule(actorB, contactPosB);
    outputs[indexA].pos = contactPosA;
    outputs[indexB].pos = contactPosB;

    const glm::vec3 diagnosticNormal = fallbackNormal(capA, capB, relativeMove);
    const auto logContact = [&](const char* response,
                                const glm::vec3& normal,
                                float penetration,
                                const glm::vec3& tangentMoveA,
                                const glm::vec3& tangentMoveB) {
        if (!shouldLogActorPairContact(actorA, actorB))
            return;
        const std::string pairId = std::string(actorKindName(actorA.kind)) + ":" +
            std::to_string(actorA.id) + "|" + actorKindName(actorB.kind) + ":" +
            std::to_string(actorB.id);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision, StructuredLevel::Important,
            "actor.collision.contact", pairId, response, tick,
            nlohmann::json{
                {"source", source ? source : "unknown"},
                {"response", response},
                {"actor_a_id", actorA.id},
                {"actor_a_kind", actorKindName(actorA.kind)},
                {"actor_a_dead", actorA.dead},
                {"actor_a_static", actorA.staticCollider},
                {"actor_b_id", actorB.id},
                {"actor_b_kind", actorKindName(actorB.kind)},
                {"actor_b_dead", actorB.dead},
                {"actor_b_static", actorB.staticCollider},
                {"contact_fraction", t},
                {"penetration_m", penetration},
                {"normal_a_from_b", {normal.x, normal.y, normal.z}},
                {"relative_move", {relativeMove.x, relativeMove.y, relativeMove.z}},
                {"requested_end_a", {requestedEndA.x, requestedEndA.y, requestedEndA.z}},
                {"requested_end_b", {requestedEndB.x, requestedEndB.y, requestedEndB.z}},
                {"tangent_remainder_a", {tangentMoveA.x, tangentMoveA.y, tangentMoveA.z}},
                {"tangent_remainder_b", {tangentMoveB.x, tangentMoveB.y, tangentMoveB.z}},
                {"result_position_a", {outputs[indexA].pos.x, outputs[indexA].pos.y,
                                         outputs[indexA].pos.z}},
                {"result_position_b", {outputs[indexB].pos.x, outputs[indexB].pos.y,
                                         outputs[indexB].pos.z}},
                {"velocity_a_before", {actorA.vel.x, actorA.vel.y, actorA.vel.z}},
                {"velocity_b_before", {actorB.vel.x, actorB.vel.y, actorB.vel.z}},
                {"velocity_a_after", {outputs[indexA].vel.x, outputs[indexA].vel.y,
                                        outputs[indexA].vel.z}},
                {"velocity_b_after", {outputs[indexB].vel.x, outputs[indexB].vel.y,
                                        outputs[indexB].vel.z}},
                {"pushed_a", outputs[indexA].pushed},
                {"pushed_b", outputs[indexB].pushed},
                {"supported_a", outputs[indexA].supportKey != 0},
                {"supported_b", outputs[indexB].supportKey != 0}},
            __FILE__, __LINE__, __FUNCTION__);
    };

    if (trySetSupport(rankA, rankB, capA, capB, actorA, actorB,
                      outputs[indexA], outputs[indexB]))
    {
        ++stats.supports;
        glm::vec3 upperRemainder = requestedEndA - contactPosA;
        upperRemainder.z = std::max(0.0f, upperRemainder.z);
        outputs[indexA].pos += upperRemainder;
        outputs[indexB].pos = requestedEndB;
        logContact("support", diagnosticNormal, 0.0f, upperRemainder,
                   requestedEndB - contactPosB);
        return;
    }
    if (trySetSupport(rankB, rankA, capB, capA, actorB, actorA,
                      outputs[indexB], outputs[indexA]))
    {
        ++stats.supports;
        glm::vec3 upperRemainder = requestedEndB - contactPosB;
        upperRemainder.z = std::max(0.0f, upperRemainder.z);
        outputs[indexB].pos += upperRemainder;
        outputs[indexA].pos = requestedEndA;
        logContact("support", diagnosticNormal, 0.0f,
                   requestedEndA - contactPosA, upperRemainder);
        return;
    }

    // A corpse may support an actor from above, but it must not act as a fixed
    // horizontal wall. Keep the requested movement and let actors pass it.
    if (actorA.dead || actorB.dead)
    {
        outputs[indexA].pos = requestedEndA;
        outputs[indexB].pos = requestedEndB;
        logContact("corpse_pass_through", diagnosticNormal, 0.0f,
                   requestedEndA - contactPosA, requestedEndB - contactPosB);
        return;
    }

    glm::vec3 closestA;
    glm::vec3 closestB;
    const float distance = capsuleDistance(capA, capB, &closestA, &closestB);
    glm::vec3 normal = distance > kVelocityEpsilon
        ? (closestA - closestB) / distance
        : fallbackNormal(capA, capB, relativeMove);

    const float penetration = std::max(0.0f, combinedRadius - distance);

    const glm::vec3 velocityA = outputs[indexA].vel;
    const glm::vec3 velocityB = outputs[indexB].vel;
    const glm::vec3 relativeVelocity = velocityA - velocityB;

    const bool mutableA = !actorA.staticCollider;
    const bool mutableB = !actorB.staticCollider;
    const float shareA = mutableA ? (mutableB ? 0.5f : 1.0f) : 0.0f;
    const float shareB = mutableB ? (mutableA ? 0.5f : 1.0f) : 0.0f;

    // Keep the unused part of this tick, but remove only motion into the
    // contact plane. The old response stopped both actors at contact time and
    // discarded their entire remaining movement, which made actor capsules
    // feel like sticky walls.
    glm::vec3 tangentMoveA = requestedEndA - contactPosA;
    glm::vec3 tangentMoveB = requestedEndB - contactPosB;
    if (mutableA)
    {
        const float into = glm::dot(tangentMoveA, normal);
        if (into < 0.0f)
            tangentMoveA -= normal * into;
    }
    if (mutableB)
    {
        const float into = glm::dot(tangentMoveB, -normal);
        if (into < 0.0f)
            tangentMoveB += normal * into;
    }
    outputs[indexA].pos = contactPosA + tangentMoveA;
    outputs[indexB].pos = contactPosB + tangentMoveB;

    const float correction = penetration + kContactMargin;
    outputs[indexA].pos += normal * (correction * shareA);
    outputs[indexB].pos -= normal * (correction * shareB);

    // Sliding around a rounded capsule can create a small new overlap at the
    // end of the projected remainder. Resolve that final pose once along its
    // actual contact normal; no extra movement tick or substep is introduced.
    const Capsule finalA = makeActorCapsule(actorA, outputs[indexA].pos);
    const Capsule finalB = makeActorCapsule(actorB, outputs[indexB].pos);
    glm::vec3 finalClosestA;
    glm::vec3 finalClosestB;
    const float finalDistance = capsuleDistance(finalA, finalB,
                                                &finalClosestA, &finalClosestB);
    const float finalPenetration = std::max(0.0f, combinedRadius - finalDistance);
    if (finalPenetration > kContactMargin && finalDistance > kVelocityEpsilon)
    {
        const glm::vec3 finalNormal = (finalClosestA - finalClosestB) / finalDistance;
        const float finalCorrection = finalPenetration + kContactMargin;
        outputs[indexA].pos += finalNormal * (finalCorrection * shareA);
        outputs[indexB].pos -= finalNormal * (finalCorrection * shareB);
        normal = finalNormal;
    }

    outputs[indexA].corrected = outputs[indexA].corrected || shareA > 0.0f;
    outputs[indexB].corrected = outputs[indexB].corrected || shareB > 0.0f;

    if (mutableA)
    {
        const float into = glm::dot(outputs[indexA].vel, normal);
        if (into < 0.0f)
            outputs[indexA].vel -= normal * into;
    }
    if (mutableB)
    {
        const float into = glm::dot(outputs[indexB].vel, -normal);
        if (into < 0.0f)
            outputs[indexB].vel += normal * into;
    }

    const float normalSpeedA = std::max(0.0f, -glm::dot(relativeVelocity, normal));
    const float normalSpeedB = std::max(0.0f, glm::dot(relativeVelocity, normal));
    const float impactSpeed = glm::length(relativeVelocity);
    if (impactSpeed > kVelocityEpsilon)
    {
        const float directnessA = glm::clamp(normalSpeedA / impactSpeed, 0.0f, 1.0f);
        const float directnessB = glm::clamp(normalSpeedB / impactSpeed, 0.0f, 1.0f);

        if (normalSpeedA > 0.0f &&
            addPush(outputs[indexB], actorB, -normal, impactSpeed, directnessA))
            ++stats.pushes;
        if (normalSpeedB > 0.0f &&
            addPush(outputs[indexA], actorA, normal, impactSpeed, directnessB))
            ++stats.pushes;
    }

    const float tangentDistanceA = glm::length(tangentMoveA);
    const float tangentDistanceB = glm::length(tangentMoveB);
    const char* response = (tangentDistanceA > 0.001f || tangentDistanceB > 0.001f)
        ? "slide" : "normal_block";
    logContact(response, normal, std::max(penetration, finalPenetration),
               tangentMoveA, tangentMoveB);
}

} // namespace

void resolveActorPairCollisions(
    const ActorPairCollisionActor* actors,
    std::size_t count,
    float dt,
    const ActorCollisionData& data,
    ActorPairCollisionOutput* outputs,
    ActorPairCollisionStats* outStats,
    const char* source,
    std::uint32_t tick)
{
    // Behavior-neutral one-shot diagnostic: proves the reloaded gameplay DLL
    // executed the active actor-pair pass in the running process.
    static std::atomic<bool> reloadProbeLogged{false};
    if (!reloadProbeLogged.exchange(true, std::memory_order_relaxed)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "diagnostic.cpp.reload_probe", "cpp-reload-probe",
            "behavior-neutral probe for gameplay DLL reload proof",
            tick,
            nlohmann::json{{"probe", "actor-pair-reload-probe-v1"},
                           {"source", "src/physics/movement/actor-pair-collision.cpp"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    (void)dt;
    ActorPairCollisionStats stats;
    stats.actorCount = static_cast<std::uint32_t>(count);

    const auto startTime = std::chrono::steady_clock::now();

    if (!actors || !outputs || count == 0)
    {
        if (outStats) *outStats = stats;
        return;
    }

    for (std::size_t i = 0; i < count; ++i)
    {
        outputs[i] = ActorPairCollisionOutput{};
        outputs[i].pos = actors[i].pos;
        outputs[i].vel = actors[i].vel;
        outputs[i].externalImpulse = actors[i].externalImpulse;
        // Only static-world contact survives into the pair pass. Actor support
        // is re-established below and must never masquerade as a map floor.
        outputs[i].hasWorldContact = actors[i].hasWorldContact;
        outputs[i].onGround = actors[i].onGround && actors[i].hasWorldContact;
        outputs[i].stableOnGround =
            actors[i].stableOnGround && actors[i].hasWorldContact;
    }

    Scratch& s = scratch();
    s.order.resize(count);
    s.keys.resize(count);
    for (std::size_t i = 0; i < count; ++i)
        s.order[i] = static_cast<std::uint32_t>(i);
    std::sort(s.order.begin(), s.order.end(),
        [&](std::uint32_t a, std::uint32_t b) {
            const std::uint64_t keyA = actorPairKey(actors[a].kind, actors[a].id);
            const std::uint64_t keyB = actorPairKey(actors[b].kind, actors[b].id);
            if (keyA != keyB)
                return keyA < keyB;
            return a < b;
        });
    for (std::size_t rank = 0; rank < count; ++rank)
        s.keys[rank] = actorPairKey(actors[s.order[rank]].kind,
                                    actors[s.order[rank]].id);

    const float cellSize = std::max(data.broadphaseCellSizeM, 0.25f);
    s.cells.clear();

    // A respawn/teleport must not be treated as a swept collision across the
    // whole map. Without this clamp one teleport generated ~56k broadphase cell
    // entries and stalled the fixed tick for tens of milliseconds.
    constexpr float kMaxPairSweepMeters = 8.0f;
    for (std::size_t rank = 0; rank < count; ++rank)
    {
        const ActorPairCollisionActor& actor = actors[s.order[rank]];
        glm::vec3 sweepStart = actor.prevPos;
        if (glm::length(actor.pos - sweepStart) > kMaxPairSweepMeters)
            sweepStart = actor.pos;
        const Capsule start = makeActorCapsule(actor, sweepStart);
        const Capsule end = makeActorCapsule(actor, outputs[s.order[rank]].pos);

        glm::vec3 min = glm::min(start.a, start.b) - glm::vec3(start.r);
        glm::vec3 max = glm::max(start.a, start.b) + glm::vec3(start.r);
        min = glm::min(min, glm::min(end.a, end.b) - glm::vec3(end.r));
        max = glm::max(max, glm::max(end.a, end.b) + glm::vec3(end.r));

        const int minX = clampedCellCoord(min.x, cellSize);
        const int minY = clampedCellCoord(min.y, cellSize);
        const int minZ = clampedCellCoord(min.z, cellSize);
        const int maxX = clampedCellCoord(max.x, cellSize);
        const int maxY = clampedCellCoord(max.y, cellSize);
        const int maxZ = clampedCellCoord(max.z, cellSize);

        for (int z = minZ; z <= maxZ; ++z)
            for (int y = minY; y <= maxY; ++y)
                for (int x = minX; x <= maxX; ++x)
                    s.cells.push_back({makeCellKey(x, y, z),
                                       static_cast<std::uint32_t>(rank)});
    }
    stats.cellEntries = static_cast<std::uint32_t>(s.cells.size());

    std::sort(s.cells.begin(), s.cells.end(),
        [](const CellEntry& a, const CellEntry& b) {
            if (a.key != b.key) return a.key < b.key;
            return a.rank < b.rank;
        });

    s.pairs.clear();
    s.pairKeys.clear();
    if (s.pairKeys.bucket_count() <
        static_cast<std::size_t>(std::max(0, data.maxCandidatePairs)))
        s.pairKeys.reserve(static_cast<std::size_t>(
            std::max(0, data.maxCandidatePairs)));
    for (std::size_t begin = 0; begin < s.cells.size(); )
    {
        std::size_t end = begin + 1;
        while (end < s.cells.size() && s.cells[end].key == s.cells[begin].key)
            ++end;

        for (std::size_t i = begin; i < end; ++i)
        {
            const std::uint32_t rankA = s.cells[i].rank;
            for (std::size_t j = i + 1; j < end; ++j)
            {
                const std::uint32_t rankB = s.cells[j].rank;
                if (rankA == rankB)
                    continue;
                const std::uint32_t pairA = std::min(rankA, rankB);
                const std::uint32_t pairB = std::max(rankA, rankB);
                const std::uint64_t pairKey =
                    (static_cast<std::uint64_t>(pairA) << 32) | pairB;
                if (s.pairKeys.find(pairKey) != s.pairKeys.end())
                    continue;
                if (s.pairs.size() >= static_cast<std::size_t>(
                        std::max(0, data.maxCandidatePairs)))
                {
                    stats.truncated = true;
                    break;
                }
                s.pairKeys.insert(pairKey);
                s.pairs.push_back({pairA, pairB});
            }
            if (stats.truncated)
                break;
        }
        if (stats.truncated)
            break;
        begin = end;
    }

    std::sort(s.pairs.begin(), s.pairs.end(),
        [](const PairEntry& a, const PairEntry& b) {
            if (a.a != b.a) return a.a < b.a;
            return a.b < b.b;
        });
    s.pairs.erase(std::unique(s.pairs.begin(), s.pairs.end(),
        [](const PairEntry& a, const PairEntry& b) {
            return a.a == b.a && a.b == b.b;
        }), s.pairs.end());
    stats.candidatePairs = static_cast<std::uint32_t>(s.pairs.size());
    for (const PairEntry& pair : s.pairs)
    {
        const bool aPlayer = actors[s.order[pair.a]].kind == ActorPairKind::Player;
        const bool bPlayer = actors[s.order[pair.b]].kind == ActorPairKind::Player;
        if (aPlayer && bPlayer)
            ++stats.playerPlayerCandidates;
        else if (!aPlayer && !bPlayer)
            ++stats.npcNpcCandidates;
        else
            ++stats.playerNpcCandidates;
    }

    const auto broadphaseEnd = std::chrono::steady_clock::now();
    stats.broadphaseMs = std::chrono::duration<float, std::milli>(
        broadphaseEnd - startTime).count();

    for (const PairEntry& pair : s.pairs)
        resolvePair(pair.a, pair.b, actors, s.order, outputs, stats,
                    source, tick);

    // Carry supported actors by the actual displacement of their support this
    // tick. This is additive to their own movement and does not add the support
    // velocity again while support is continuous.
    for (std::size_t rank = 0; rank < count; ++rank)
    {
        const std::uint32_t index = s.order[rank];
        const ActorPairCollisionActor& actor = actors[index];
        ActorPairCollisionOutput& out = outputs[index];
        if (actor.staticCollider)
            continue;

        if (out.supportKey != 0)
        {
            auto keyIt = std::lower_bound(s.keys.begin(), s.keys.end(), out.supportKey);
            if (keyIt == s.keys.end() || *keyIt != out.supportKey)
            {
                out.supportKey = 0;
                out.supportVelocity = glm::vec3(0.0f);
            }
            else
            {
                const std::size_t supportRank =
                    static_cast<std::size_t>(keyIt - s.keys.begin());
                const std::uint32_t supportIndex = s.order[supportRank];
                out.pos += outputs[supportIndex].pos - actors[supportIndex].prevPos;
                out.supportVelocity = outputs[supportIndex].vel;
                out.onGround = true;
                out.stableOnGround = true;
            }
        }

        if (out.supportKey == 0 && actor.previousSupportKey != 0)
            out.vel += actor.previousSupportVelocity;
    }

    const auto endTime = std::chrono::steady_clock::now();
    stats.narrowphaseMs = std::chrono::duration<float, std::milli>(
        endTime - broadphaseEnd).count();
    stats.totalMs = std::chrono::duration<float, std::milli>(
        endTime - startTime).count();

    if (outStats)
        *outStats = stats;
}

bool actorPairSupportSelfTest(std::string* summary)
{
    ActorCollisionData data;
    ActorCollisionProfile profile;
    profile.id = "default";
    profile.capsuleRadiusM = 0.7f;
    profile.capsuleHeightM = 3.6f;
    profile.push.supportTopToleranceM = 0.2f;
    profile.push.supportSnapMaxM = 0.35f;
    data.profiles.emplace(profile.id, profile);
    data.broadphaseCellSizeM = 4.0f;
    data.maxCandidatePairs = 64;

    bool ok = true;
    std::string report;
    const auto expect = [&](bool condition, const char* label) {
        report += std::string(condition ? "PASS " : "FAIL ") + label + "\n";
        ok = ok && condition;
    };

    ActorPairCollisionActor actors[2];
    actors[0].id = 1;
    actors[0].kind = ActorPairKind::Player;
    actors[0].pos = glm::vec3(0.0f, 0.0f, -0.2f);
    actors[0].prevPos = actors[0].pos;
    actors[0].onGround = true;
    actors[0].hasWorldContact = true;
    actors[0].profile = &data.profiles.at("default");

    actors[1].id = 2;
    actors[1].kind = ActorPairKind::Npc;
    actors[1].pos = glm::vec3(0.4f, 0.0f, 3.3f);
    actors[1].prevPos = actors[1].pos;
    actors[1].onGround = false;
    actors[1].hasWorldContact = false;
    actors[1].profile = &data.profiles.at("default");

    ActorPairCollisionOutput outputs[2];
    ActorPairCollisionStats stats;
    {
        const Capsule lowerCap = actorPairCapsuleFor(*actors[0].profile,
            actors[0].prevPos, 0.0f, 1.0f, false);
        const Capsule upperCap = actorPairCapsuleFor(*actors[1].profile,
            actors[1].prevPos, 0.0f, 1.0f, false);
        report += "caps lower=(" + std::to_string(lowerCap.a.z) + "," +
            std::to_string(lowerCap.b.z) + ",r=" + std::to_string(lowerCap.r) +
            ") upper=(" + std::to_string(upperCap.a.z) + "," +
            std::to_string(upperCap.b.z) + ",r=" + std::to_string(upperCap.r) + ")\n";
    }
    resolveActorPairCollisions(actors, 2, 1.0f / 60.0f, data, outputs, &stats,
                               "selftest", 1);
    report += "stats pairs=" + std::to_string(stats.candidatePairs) +
        " narrow=" + std::to_string(stats.narrowPairs) +
        " contacts=" + std::to_string(stats.contacts) +
        " supports=" + std::to_string(stats.supports) +
        " support_key=" + std::to_string(outputs[1].supportKey) +
        " on_ground=" + std::to_string((int)outputs[1].onGround) + "\n";
    expect(stats.supports == 1, "stacked actor registers support");
    expect(outputs[1].supportKey == actorPairKey(ActorPairKind::Player, 1),
           "support key names the lower actor");
    expect(outputs[1].onGround, "supported actor is on ground");
    expect(!outputs[1].hasWorldContact,
           "actor support is not static-world contact");

    ActorPairCollisionActor falling[2];
    falling[0] = actors[0];
    falling[1] = actors[1];
    falling[1].pos = glm::vec3(0.4f, 0.0f, 20.0f);
    falling[1].prevPos = falling[1].pos;
    falling[1].onGround = true;
    falling[1].hasWorldContact = false;
    falling[1].previousSupportKey = outputs[1].supportKey;
    ActorPairCollisionOutput gone[2];
    resolveActorPairCollisions(falling, 2, 1.0f / 60.0f, data, gone, &stats,
                               "selftest", 2);
    expect(gone[1].supportKey == 0, "separated actor loses support key");
    expect(!gone[1].onGround, "lost support does not fabricate ground");
    expect(!gone[1].hasWorldContact,
           "lost support does not fabricate world contact");

    if (summary) *summary = report;
    return ok;
}
