// 07 21 2026, 21 00
/* purpose
* Implements shared generic hitscan tracing and physical-contact shape helpers.
* Keeps deterministic pellet spread, body-part damage, swept contact, and episode batching testable.
* Provides transport-neutral primitives used by authoritative server weapon execution.
* Does NOT apply health damage, mutate weapon runtime, send packets, or render presentation effects.
* Does NOT own projectile behavior, config loading, player input collection, or world triangle storage.
* Does NOT trust client target, damage, death, health, or knockback claims.
*/

#include "network/schema/packet-common.h"
#include "combat/weapon-execution.h"
#include "combat/weapon-definition.h"
#include "combat/pellet-pattern.h"
#include "entities/actor-body.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace WeaponExecution {
namespace {

static bool finiteVec3(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

static glm::vec3 safeNormalize(const glm::vec3& v, const glm::vec3& fallback)
{
    if (!finiteVec3(v) || glm::length(v) <= 0.0001f)
        return fallback;
    return glm::normalize(v);
}

static glm::vec3 closestPointOnSegment(const glm::vec3& a,
                                       const glm::vec3& b,
                                       const glm::vec3& p)
{
    const glm::vec3 ab = b - a;
    const float len2 = glm::dot(ab, ab);
    if (len2 <= 0.000001f)
        return a;
    const float t = glm::clamp(glm::dot(p - a, ab) / len2, 0.0f, 1.0f);
    return a + ab * t;
}

static bool rayAabb(const glm::vec3& origin,
                    const glm::vec3& direction,
                    const glm::vec3& bmin,
                    const glm::vec3& bmax,
                    float maxDistance,
                    float& outDistance)
{
    float tmin = 0.0f;
    float tmax = maxDistance;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (std::fabs(direction[axis]) < 0.000001f)
        {
            if (origin[axis] < bmin[axis] || origin[axis] > bmax[axis])
                return false;
            continue;
        }

        const float inv = 1.0f / direction[axis];
        float t1 = (bmin[axis] - origin[axis]) * inv;
        float t2 = (bmax[axis] - origin[axis]) * inv;
        if (t1 > t2)
            std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax)
            return false;
    }
    outDistance = tmin;
    return outDistance >= 0.0f && outDistance <= maxDistance;
}

static bool sweptPointSphere(const glm::vec3& previous,
                             const glm::vec3& current,
                             float radius,
                             const PlayerTarget& target,
                             PhysicalContactHit& outHit)
{
    if (!target.bodyParts.empty()) {
        bool found = false;
        float bestDistance = std::numeric_limits<float>::max();
        for (const auto& part : target.bodyParts) {
            const glm::vec3 low = part.center - part.half, high = part.center + part.half;
            const glm::vec3 motion = current - previous;
            if (glm::any(glm::greaterThan(glm::min(previous, current), high + glm::vec3(radius))) ||
                glm::any(glm::lessThan(glm::max(previous, current), low - glm::vec3(radius)))) continue;
            auto distanceSquared = [&](float t) {
                const glm::vec3 point = previous + motion * t;
                const glm::vec3 delta = glm::clamp(point, low, high) - point;
                return glm::dot(delta, delta);
            };
            // Squared distance to a convex box along a segment is convex.
            // Bounded minimization handles rounded edges as well as faces.
            float left = 0, right = 1;
            for (int iteration = 0; iteration < 24 && glm::dot(motion, motion) > 1e-12f; ++iteration) {
                const float a = (2 * left + right) / 3, b = (left + 2 * right) / 3;
                if (distanceSquared(a) <= distanceSquared(b)) right = b; else left = a;
            }
            const float t = (left + right) * 0.5f;
            const glm::vec3 point = previous + motion * t;
            const glm::vec3 closest = glm::clamp(point, low, high);
            const float distance = glm::length(closest - point);
            if (distance > radius || distance >= bestDistance) continue;
            found = true;
            bestDistance = distance;
            outHit.hit = true;
            outHit.targetPlayerId = target.playerId;
            outHit.targetSpawnGeneration = target.spawnGeneration;
            outHit.distance = distance;
            outHit.normal = distance > 0.00001f ? (closest - point) / distance
                : safeNormalize(part.center - point, glm::vec3(0,0,1));
            outHit.hitPosition = closest;
        }
        return found;
    }
    const glm::vec3 targetCenter = target.position;
    const float targetRadius = std::max(target.radius, 0.01f);
    const float sumRadius = radius + targetRadius;
    const glm::vec3 closest = closestPointOnSegment(previous, current, targetCenter);
    const glm::vec3 delta = targetCenter - closest;
    const float distance = glm::length(delta);
    if (distance > sumRadius)
        return false;

    outHit.hit = true;
    outHit.targetPlayerId = target.playerId;
    outHit.targetSpawnGeneration = target.spawnGeneration;
    outHit.distance = distance;
    outHit.normal = distance > 0.0001f
        ? glm::normalize(delta)
        : glm::vec3(0.0f, 0.0f, 1.0f);
    outHit.hitPosition = closest + outHit.normal * radius;
    return true;
}

} // namespace

float paramOr(const WeaponDefinition& def, const char* key, float fallback)
{
    auto it = def.customParams.find(key);
    return it != def.customParams.end() ? it->second : fallback;
}

float hitscanFalloffFactor(const WeaponDefinition& def, float distance)
{
    const float falloffStart = paramOr(def, "distanceFalloffStart", 0.0f);
    if (falloffStart <= 0.0f)
        return 1.0f;
    const float minFraction = paramOr(def, "minDamageFraction", 0.1f);
    const float exponent = std::max(0.01f, paramOr(def, "falloffExponent", 1.0f));
    float factor = std::clamp(1.0f - distance / falloffStart, minFraction, 1.0f);
    factor = std::pow(factor, exponent);
    return factor;
}

float hitscanPartMultiplier(const WeaponDefinition& def, const std::string& bodyPart)
{
    if (bodyPart == "head")
        return std::max(1.0f, def.headshotMultiplier);
    if (bodyPart.find("leg") != std::string::npos)
        return paramOr(def, "limbDamageMultiplier", 0.75f);
    return 1.0f;
}

int computeMeleeContactDamage(float minDamage, float maxDamage, float force,
                              float actionMultiplier, float revMultiplier,
                              float damageScale)
{
    const float value = glm::mix(minDamage, maxDamage,
                                 glm::clamp(force, 0.0f, 1.0f)) *
                        std::max(0.0f, actionMultiplier) *
                        std::max(0.0f, revMultiplier) *
                        std::max(0.0f, damageScale);
    return value <= 0.0f ? 0 : std::max(1, (int)std::lround(value));
}

glm::vec3 computeMeleeContactKnockback(const glm::vec3& direction,
                                       float minKnockback, float maxKnockback,
                                       float force, float forceScale)
{
    return direction * glm::mix(minKnockback, maxKnockback,
                                glm::clamp(force, 0.0f, 1.0f)) *
           std::max(0.0f, forceScale);
}
int computeHitscanDamage(const WeaponDefinition& def, const std::string& bodyPart,
                         float distance, float angleFactor)
{
    if (!def.allowedBodyParts.empty() &&
        def.allowedBodyParts.find(bodyPart) == def.allowedBodyParts.end()) {
        return 0;
    }
    // Point-blank headshots can carry an explicit execution damage so a
    // face-to-face head hit always kills regardless of the normal head
    // multiplier and falloff.
    if (bodyPart == "head") {
        const float pointBlankDamage = paramOr(def, "pointBlankHeadDamage", 0.0f);
        const float pointBlankRange = paramOr(def, "pointBlankDistanceMeters", 0.0f);
        if (pointBlankDamage > 0.0f && distance <= pointBlankRange)
            return std::max(1, (int)std::llround(pointBlankDamage));
    }
    const float damage = def.damage * std::max(0.0f, def.damageScale)
        * hitscanPartMultiplier(def, bodyPart)
        * hitscanFalloffFactor(def, distance)
        * std::clamp(angleFactor, 0.0f, 1.0f);
    // Optional two-point damage curve. It lets a weapon keep a high close
    // damage, a readable mid-range value, and a configured minimum without
    // fighting the legacy falloff math. Used by Bloodtest AK/Judgment.
    const float curveClose = paramOr(def, "damage_close", 0.0f);
    const float curveFar = paramOr(def, "damage_far", 0.0f);
    const float curveStart = paramOr(def, "damage_falloff_start_m", 0.0f);
    const float curveEnd = paramOr(def, "damage_falloff_end_m", 0.0f);
    if (curveClose > 0.0f && curveFar > 0.0f && curveEnd > curveStart) {
        const float t = std::clamp((distance - curveStart) /
                                   std::max(0.001f, curveEnd - curveStart),
                                   0.0f, 1.0f);
        const float curved = glm::mix(curveClose, curveFar, t);
        const float curedDamage = curved * std::max(0.0f, def.damageScale)
            * hitscanPartMultiplier(def, bodyPart)
            * std::clamp(angleFactor, 0.0f, 1.0f);
        return curedDamage <= 0.0f ? 0
            : std::max(1, (int)std::round(curedDamage));
    }
    return damage <= 0.0f ? 0 : std::max(1, (int)std::round(damage));
}

WeaponExecutionType executionTypeForBehavior(WeaponBehaviorType behavior)
{
    return weaponExecutionTypeForBehavior(behavior);
}

int buildPelletDirections(const WeaponDefinition& def,
                          const glm::vec3& aimDirection,
                          uint32_t seed,
                          glm::vec3* outDirections,
                          int capacity)
{
    PelletPatternConfig config;
    config.pelletCount = std::max(1, def.pelletCount);
    config.spreadDegrees = def.spread;
    auto grid = def.customParams.find("gridSpreadDegrees");
    if (grid != def.customParams.end() && grid->second > 0.0f)
        config.spreadDegrees = grid->second;
    config.squareSpread = def.squareSpread;
    config.spreadSeed = seed;
    return generatePelletDirections(
        safeNormalize(aimDirection, glm::vec3(1.0f, 0.0f, 0.0f)),
        config, outDirections, capacity);
}

bool rayPlayerTarget(const glm::vec3& origin,
                     const glm::vec3& direction,
                     const PlayerTarget& target,
                     float maxDistance,
                     float beamRadius,
                     HitscanPelletHit& outHit)
{
    if (target.dead || target.playerId == 0 || !finiteVec3(target.position))
        return false;

    const glm::vec3 dir = safeNormalize(direction, glm::vec3(1.0f, 0.0f, 0.0f));
    const float grow = std::max(beamRadius, 0.0f);

    // ── Body-part trace (matches the client's rendered hitboxes) ───────
    // The target MUST carry per-part AABBs (reconstructed at the rewound
    // pose). A target without body parts is not hittable — no invisible
    // capsule is ever used for damage. Each part is tested exactly like the
    // client's beam, so a shot that hits an arm/head/leg on the shooter's
    // screen registers the same part here. The damage model then applies the
    // same multiplier the client predicted (head = headshot, leg = limb,
    // torso/arm = 1x).
    if (target.bodyParts.empty())
        return false;
    {
        HitscanPelletHit best;
        best.distance = std::numeric_limits<float>::max();
        bool hitAny = false;
        for (const PlayerTarget::BodyPartBox& part : target.bodyParts)
        {
            const glm::vec3 ebmin = part.center - part.half - glm::vec3(grow);
            const glm::vec3 ebmax = part.center + part.half + glm::vec3(grow);
            float distance = 0.0f;
            if (!rayAabb(origin, dir, ebmin, ebmax, maxDistance, distance))
                continue;
            if (distance >= best.distance)
                continue;
            const glm::vec3 sweepCenter = origin + dir * distance;
            const glm::vec3 fromCenter = sweepCenter - part.center;
            HitscanPelletHit hit;
            hit.hit = true;
            hit.targetPlayerId = target.playerId;
            hit.targetSpawnGeneration = target.spawnGeneration;
            hit.distance = distance;
            hit.direction = dir;
            hit.hitNormal = safeNormalize(fromCenter, -dir);
            hit.hitPosition = grow > 0.0f
                ? sweepCenter - hit.hitNormal * grow
                : sweepCenter;
            hit.bodyPart = part.bodyPart;
            hit.actorPart = part.actorPart;
            hit.headshot = part.bodyPart == HitBodyPart::Head;
            best = hit;
            hitAny = true;
        }
        if (!hitAny)
            return false;
        outHit = best;
        return true;
    }
}

HitscanTraceResult traceHitscan(const WeaponDefinition& def,
                                const glm::vec3& origin,
                                const glm::vec3& direction,
                                const HitscanTraceConfig& config,
                                const std::vector<PlayerTarget>& targets)
{
    HitscanTraceResult result;
    glm::vec3 pelletDirs[MAX_PELLETS_PER_BLAST]{};
    WeaponDefinition copy = def;
    copy.pelletCount = config.pelletCount > 0 ? config.pelletCount : def.pelletCount;
    copy.spread = config.spreadDegrees >= 0.0f ? config.spreadDegrees : def.spread;
    const int pelletCount = buildPelletDirections(
        copy, direction, config.deterministicSeed, pelletDirs, MAX_PELLETS_PER_BLAST);
    result.pelletCount = pelletCount;

    const float maxRange = std::max(0.01f, config.maxRange);
    const float worldBlockDistance = std::clamp(config.worldBlockDistance, 0.0f, maxRange);
    for (int i = 0; i < pelletCount; ++i)
    {
        HitscanPelletHit closest;
        closest.distance = std::numeric_limits<float>::max();

        for (const PlayerTarget& target : targets)
        {
            HitscanPelletHit hit;
            if (!rayPlayerTarget(origin, pelletDirs[i], target, maxRange,
                                 config.beamThickness, hit))
                continue;
            if (hit.distance < closest.distance)
                closest = hit;
        }

        if (!closest.hit || closest.distance > worldBlockDistance)
            continue;

        // Damage model: base x body-part multiplier x range falloff.
        // head = headshotMultiplier, torso = 1x, limbs = limbDamageMultiplier.
        // falloff = pow(clamp(1 - distance/falloffStart, minFraction, 1), exponent).
        // The angle factor is NOT applied here: the server re-trace's AABB
        // normal is center-derived (not a surface normal), and client remote
        // prediction passes angleFactor = 1.0 too, so damage stays consistent.
        std::string bodyPart = "torso";
        if (closest.bodyPart == HitBodyPart::Head)
            bodyPart = "head";
        else if (closest.bodyPart == HitBodyPart::Leg)
            bodyPart = "leg";
        closest.damage = (float)computeHitscanDamage(def, bodyPart, closest.distance, 1.0f);
        result.pellets[i] = closest;

        auto aggregateIt = std::find_if(result.aggregates.begin(), result.aggregates.end(),
            [&](const HitscanDamageAggregate& aggregate) {
                return aggregate.targetPlayerId == closest.targetPlayerId &&
                    aggregate.targetSpawnGeneration == closest.targetSpawnGeneration;
            });
        if (aggregateIt == result.aggregates.end())
        {
            HitscanDamageAggregate aggregate;
            aggregate.targetPlayerId = closest.targetPlayerId;
            aggregate.targetSpawnGeneration = closest.targetSpawnGeneration;
            aggregate.hitPosition = closest.hitPosition;
            aggregate.hitNormal = closest.hitNormal;
            aggregate.headshot = closest.headshot;
            aggregate.actorPart = closest.actorPart;
            result.aggregates.push_back(aggregate);
            aggregateIt = result.aggregates.end() - 1;
        }

        if (closest.damage > 0.0f)
            aggregateIt->damage += std::max(1, (int)std::round(closest.damage));
        aggregateIt->pelletHits += 1;
        aggregateIt->knockback += closest.direction * (closest.damage * config.knockbackPerDamage);
        if (closest.headshot)
            aggregateIt->headshot = true;
    }

    return result;
}

glm::vec3 physicalShapeCenter(const PhysicalContactShape& shape)
{
    if (shape.kind == PhysicalShapeKind::Sphere)
        return shape.currentA;
    return (shape.currentA + shape.currentB) * 0.5f;
}

float physicalShapeTravelDistance(const PhysicalContactShape& shape)
{
    if (shape.kind == PhysicalShapeKind::Sphere)
        return glm::length(shape.currentA - shape.previousA);
    const glm::vec3 prevCenter = (shape.previousA + shape.previousB) * 0.5f;
    const glm::vec3 curCenter = (shape.currentA + shape.currentB) * 0.5f;
    return glm::length(curCenter - prevCenter);
}

bool testPhysicalContact(const PhysicalContactShape& shape,
                         const PlayerTarget& target,
                         PhysicalContactHit& outHit)
{
    if (target.dead || target.playerId == 0)
        return false;

    if (shape.kind == PhysicalShapeKind::Sphere)
        return sweptPointSphere(shape.previousA, shape.currentA, shape.radius, target, outHit);

    PhysicalContactHit best;
    best.distance = std::numeric_limits<float>::max();
    bool hit = false;
    const float bladeLength = std::max(glm::length(shape.currentB - shape.currentA),
        glm::length(shape.previousB - shape.previousA));
    const int steps = target.bodyParts.empty() ? 4 : std::clamp(
        (int)std::ceil(bladeLength / std::max(shape.radius * 0.5f, 0.005f)), 1, 256);
    const float sampleRadius = target.bodyParts.empty() ? shape.radius :
        std::sqrt(shape.radius * shape.radius + std::pow(bladeLength / steps * 0.5f, 2.0f));
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float)i / (float)steps;
        const glm::vec3 prev = shape.previousA + (shape.previousB - shape.previousA) * t;
        const glm::vec3 cur = shape.currentA + (shape.currentB - shape.currentA) * t;
        PhysicalContactHit sample;
        if (!sweptPointSphere(prev, cur, sampleRadius, target, sample))
            continue;
        if (sample.distance < best.distance)
            best = sample;
        hit = true;
    }
    if (hit)
        outHit = best;
    return hit;
}

bool episodeShouldConfirm(const PhysicalContactEpisode& episode,
                          bool ending,
                          uint8_t batchSize)
{
    if (!episode.active || episode.pendingConfirmationDamage <= 0)
        return false;
    if (ending)
        return true;
    return episode.samplesSinceConfirmation >= std::max<uint8_t>(1, batchSize);
}

} // namespace WeaponExecution
