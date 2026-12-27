// 08 17 2026, 14 20
/* purpose
* Spawns blood particles and surface decals from confirmed entity impacts.
* Owns blood spray sampling, cheap surface projection, staggering, and aging data.
* Does NOT own hit detection, damage authority, or decal rendering.
*/
#include "physics/collision-primitives.h"
#include "physics/config.h"
#include "effect-part.h"
#include "combat/actor-preset-weapons.h"
#include "gamemode/gamemode.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "audio/audio.h"
#include "effects/hit-effects.h"
#include "config/impact-decals-config.h"
#include "entities/actor-body.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "config.h"
#include "replay/replay.h"
#include "physics/movement/physics-collision.h"
#include "perf/perf-spike.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <glm/glm.hpp>

namespace {

struct BloodWorldHit {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    const char* surfaceType = "none";
    float distance = 0.0f;
};

bool rayTriangleSegment(
    const glm::vec3& origin,
    const glm::vec3& direction,
    float maxDistance,
    const CollisionTriangle& tri,
    float& distance)
{
    const glm::vec3 e1 = tri.b - tri.a;
    const glm::vec3 e2 = tri.c - tri.a;
    const glm::vec3 p = glm::cross(direction, e2);
    const float determinant = glm::dot(e1, p);
    if (std::fabs(determinant) < 0.000001f)
        return false;

    const float inverseDeterminant = 1.0f / determinant;
    const glm::vec3 offset = origin - tri.a;
    const float u = glm::dot(offset, p) * inverseDeterminant;
    if (u < 0.0f || u > 1.0f)
        return false;

    const glm::vec3 q = glm::cross(offset, e1);
    const float v = glm::dot(direction, q) * inverseDeterminant;
    if (v < 0.0f || u + v > 1.0f)
        return false;

    distance = glm::dot(e2, q) * inverseDeterminant;
    return distance >= 0.0f && distance <= maxDistance;
}

bool rayAabbSegment(
    const glm::vec3& origin,
    const glm::vec3& direction,
    float maxDistance,
    const glm::vec3& minimum,
    const glm::vec3& maximum,
    float& distance,
    glm::vec3& normal)
{
    float minimumTime = 0.0f;
    float maximumTime = maxDistance;
    normal = glm::vec3(0.0f);

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(direction[axis]) < 0.000001f) {
            if (origin[axis] < minimum[axis] || origin[axis] > maximum[axis])
                return false;
            continue;
        }

        const float inverseDirection = 1.0f / direction[axis];
        float nearTime = (minimum[axis] - origin[axis]) * inverseDirection;
        float farTime = (maximum[axis] - origin[axis]) * inverseDirection;
        float normalSign = -1.0f;
        if (nearTime > farTime) {
            std::swap(nearTime, farTime);
            normalSign = 1.0f;
        }
        if (nearTime > minimumTime) {
            minimumTime = nearTime;
            normal = glm::vec3(0.0f);
            normal[axis] = normalSign;
        }
        maximumTime = std::min(maximumTime, farTime);
        if (minimumTime > maximumTime)
            return false;
    }

    distance = minimumTime;
    return distance >= 0.0f && distance <= maxDistance;
}

bool raySphereSegment(
    const glm::vec3& origin,
    const glm::vec3& direction,
    float maxDistance,
    const Sphere& sphere,
    float& distance,
    glm::vec3& normal)
{
    const glm::vec3 offset = origin - sphere.pos;
    const float b = glm::dot(offset, direction);
    const float c = glm::dot(offset, offset) - sphere.radius * sphere.radius;
    const float discriminant = b * b - c;
    if (discriminant < 0.0f)
        return false;

    distance = -b - std::sqrt(discriminant);
    if (distance < 0.0f || distance > maxDistance)
        return false;
    normal = glm::normalize(origin + direction * distance - sphere.pos);
    return true;
}

bool traceBloodSegment(
    const World& world,
    const glm::vec3& from,
    const glm::vec3& to,
    BloodWorldHit& hit)
{
    const glm::vec3 delta = to - from;
    const float segmentLength = glm::length(delta);
    if (segmentLength < 0.0001f)
        return false;

    const glm::vec3 direction = delta / segmentLength;
    float nearest = segmentLength;
    bool found = false;

    AABB segBounds;
    segBounds.min = glm::min(from, to);
    segBounds.max = glm::max(from, to);
    // Expand by the maximum possible block/sphere half-size to avoid false negatives
    constexpr float PAD = 2.0f;
    segBounds.min -= glm::vec3(PAD);
    segBounds.max += glm::vec3(PAD);

    static std::vector<int> sCandidates;
    sCandidates.clear();
    appendChunkTrianglesForAABB(world, segBounds, 0.1f, sCandidates, "bloodTrace");

    for (int triIdx : sCandidates) {
        const CollisionTriangle& triangle = world.collision().collisionMesh.triangles[triIdx];
        float distance = 0.0f;
        if (!rayTriangleSegment(from, direction, nearest, triangle, distance))
            continue;
        nearest = distance;
        hit.normal = triangle.normal;
        hit.surfaceType = "triangle";
        found = true;
    }

    // Spatial culling: only test blocks whose AABB overlaps the trace segment bounds.
    // This avoids iterating blocks that are nowhere near the blood trace.
    for (const Block& block : world.blocks) {
        const glm::vec3 halfSize = block.size * 0.5f;
        const glm::vec3 bmin = block.pos - halfSize;
        const glm::vec3 bmax = block.pos + halfSize;
        // AABB overlap test between block and trace segment bounds
        if (bmax.x < segBounds.min.x || bmin.x > segBounds.max.x ||
            bmax.y < segBounds.min.y || bmin.y > segBounds.max.y ||
            bmax.z < segBounds.min.z || bmin.z > segBounds.max.z)
            continue;
        float distance = 0.0f;
        glm::vec3 normal(0.0f);
        if (!rayAabbSegment(
                from, direction, nearest,
                bmin, bmax,
                distance, normal))
            continue;
        nearest = distance;
        hit.normal = normal;
        hit.surfaceType = "block";
        found = true;
    }

    // Spatial culling: only test spheres whose bounding box overlaps the trace segment bounds.
    for (const Sphere& sphere : world.spheres) {
        const glm::vec3 smin = sphere.pos - glm::vec3(sphere.radius);
        const glm::vec3 smax = sphere.pos + glm::vec3(sphere.radius);
        if (smax.x < segBounds.min.x || smin.x > segBounds.max.x ||
            smax.y < segBounds.min.y || smin.y > segBounds.max.y ||
            smax.z < segBounds.min.z || smin.z > segBounds.max.z)
            continue;
        float distance = 0.0f;
        glm::vec3 normal(0.0f);
        if (!raySphereSegment(from, direction, nearest, sphere, distance, normal))
            continue;
        nearest = distance;
        hit.normal = normal;
        hit.surfaceType = "sphere";
        found = true;
    }

    if (!found)
        return false;

    hit.position = from + direction * nearest;
    hit.distance = nearest;
    if (glm::dot(hit.normal, direction) > 0.0f)
        hit.normal = -hit.normal;
    hit.normal = glm::normalize(hit.normal);
    return true;
}

}

void EffectPartSystem::spawnBloodEffect(
    glm::vec3 hitPoint,
    glm::vec3 sprayDirection,
    float damage,
    const std::string& sourceActorId,
    const std::string& targetActorId,
    float directness,
    float hitDistance,
    float amountScale,
    float lifetimeScale)
{
    MIMITA_PERF_SCOPE("EffectPart::SpawnBloodEffect");
    if (!mEffectsEnabled) return;
    if (!ActorPresetWeapons::bloodEffectsEnabled()) return;
    const auto& cfg = ImpactDecalsConfig::instance().data();
    const auto& bloodCfg = cfg.blood;
    if (!cfg.enabled || !bloodCfg.enabled) return;
    if (const auto mode = ActorPresetWeapons::modePresentationSettings()) {
        amountScale *= mode->bloodScale;
        lifetimeScale *= mode->bloodLifetimeScale;
    }
    amountScale = std::clamp(amountScale, 0.0f, 4.0f);
    lifetimeScale = std::clamp(lifetimeScale, 0.0f, 4.0f);
    damage = std::max(0.0f, damage);
    directness = std::clamp(directness, 0.0f, 1.0f);

    // Impact force (0..1): close + straight + damaging hits land hardest.
    // Distant or glancing shots fall to a minimum force.
    float force = directness;
    if (hitDistance >= 0.0f) {
        const float falloffSpan = std::max(0.01f,
            bloodCfg.force.minDistance - bloodCfg.force.maxDistance);
        const float distFactor = std::clamp(
            (bloodCfg.force.minDistance - hitDistance) / falloffSpan,
            0.0f, 1.0f);
        force *= 0.35f + 0.65f * distFactor;
    }
    const float damageFactor = std::clamp(damage / 100.0f, 0.0f, 1.0f);
    force *= 0.45f + 0.55f * damageFactor;
    force = std::clamp(force, bloodCfg.force.minForce, 1.0f);

    const glm::vec3 forward = glm::length(sprayDirection) > 0.001f
        ? glm::normalize(sprayDirection)
        : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 tangent = glm::normalize(
        std::fabs(forward.z) < 0.9f
            ? glm::cross(forward, glm::vec3(0.0f, 0.0f, 1.0f))
            : glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
    const glm::vec3 bitangent = glm::normalize(glm::cross(forward, tangent));
    const float damageScale = std::clamp(damage / 100.0f, 0.0f, 2.0f);

    const auto& spray = bloodCfg.spray;
    int particleCount = spray.enabled
        ? (int)std::round(spray.minCount + (spray.maxCount - spray.minCount) * force)
        : 0;
    particleCount = (int)std::round(particleCount * amountScale);
    particleCount = std::clamp(particleCount, 0, 200);

    const float coneDegrees = spray.coneDegreesMin +
        (spray.coneDegreesMax - spray.coneDegreesMin) * force;
    const float bloodConeRadius = std::tan(glm::radians(coneDegrees));

    const float baseSpeed = spray.speedMin + (spray.speedMax - spray.speedMin) * force;
    const float speedVariation = 4.0f;

    const float baseLifetime = spray.lifetimeMin +
        (spray.lifetimeMax - spray.lifetimeMin) * force;

    const size_t bloodCap = (std::min)(
        static_cast<size_t>(MAX_BLOOD_PARTICLES),
        static_cast<size_t>(std::max(0, mParticleCap)));
    if (bloodCap == 0)
        particleCount = 0;
    if (bloodCap > 0 && mBloodParticles.size() + (size_t)particleCount > bloodCap) {
        const size_t removeCount =
            mBloodParticles.size() + (size_t)particleCount - bloodCap;
        mBloodParticles.erase(
            mBloodParticles.begin(),
            mBloodParticles.begin() + (std::min)(removeCount, mBloodParticles.size()));
    }

    const auto& debrisCfg = spray.debris;
    const int debrisCount = debrisCfg.enabled
        ? (int)std::round(particleCount * std::clamp(debrisCfg.countFraction, 0.0f, 1.0f))
        : 0;
    const int bloodCount = particleCount - debrisCount;

    const float colorJitter = bloodCfg.colorVariation;

    for (int i = 0; i < bloodCount; ++i) {
        const float angle = (float)(rand() % 6284) / 1000.0f;
        const float radial = std::sqrt((float)(rand() % 1001) / 1000.0f) * bloodConeRadius;
        const glm::vec3 direction = glm::normalize(
            forward +
            tangent * std::cos(angle) * radial +
            bitangent * std::sin(angle) * radial);

        const float centerBias = 1.0f - radial / std::max(bloodConeRadius, 0.001f);
        const float speed = (baseSpeed * (0.4f + centerBias * 0.6f)) +
            (float)(rand() % (int)(speedVariation * 1000.0f + 1.0f)) / 1000.0f;

        // Size mix: at high force, bigFraction of the drops are big, the rest
        // range medium -> small. Weak hits shrink everything toward sizeMin.
        float sizeT;
        const float roll = (float)(rand() % 1001) / 1000.0f;
        if (roll < spray.bigFraction) {
            sizeT = 0.6f + 0.4f * ((float)(rand() % 1001) / 1000.0f);
        } else {
            sizeT = ((float)(rand() % 1001) / 1000.0f) * 0.6f;
        }
        const float size = spray.sizeMin +
            (spray.sizeMax - spray.sizeMin) * (0.2f + 0.8f * sizeT) * force;

        const float jr = 1.0f + colorJitter * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        const float jg = 1.0f + colorJitter * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        const float jb = 1.0f + colorJitter * ((float)(rand() % 2001) / 1000.0f - 1.0f);

        BloodParticle particle;
        particle.position = hitPoint + direction * 0.05f;
        particle.velocity = direction * speed;
        particle.gravity = spray.gravity;
        particle.color = glm::vec3(
            std::clamp(bloodCfg.color.x * jr, 0.0f, 1.0f),
            std::clamp(bloodCfg.color.y * jg, 0.0f, 1.0f),
            std::clamp(bloodCfg.color.z * jb, 0.0f, 1.0f));
        particle.size = std::max(0.01f, size);
        particle.lifetime = (baseLifetime + (float)(rand() % 1001) / 1000.0f) * lifetimeScale;
        particle.alpha = spray.alphaMin +
            (spray.alphaMax - spray.alphaMin) * force;
        particle.rotation = (float)(rand() % 6284) / 1000.0f;
        // The configured blood PNGs are square stamps. Keep both billboard
        // axes equal so random particle variation cannot distort the authored
        // texture; rotation and uniform size still provide visual variety.
        particle.stretch = 1.0f;
        mBloodParticles.push_back(particle);
        if (gHitFxTraceEnabled) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "impact_blood_spray.spawn", "blood-spray", "entity_hit_blood_spray", 0,
                nlohmann::json{{"source_actor", sourceActorId}, {"target_actor", targetActorId},
                               {"position", {particle.position.x, particle.position.y, particle.position.z}},
                               {"velocity", {particle.velocity.x, particle.velocity.y, particle.velocity.z}},
                               {"texture", bloodCfg.texture},
                               {"half_width_world", particle.size},
                               {"half_height_world", particle.size * particle.stretch},
                               {"stretch", particle.stretch},
                               {"stretch_mode", "camera_facing_billboard"},
                               {"rotation_radians", particle.rotation},
                               {"alpha", particle.alpha},
                               {"lifetime_seconds", particle.lifetime},
                               {"force", force}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    for (int i = 0; i < debrisCount; ++i) {
        const float angle = (float)(rand() % 6284) / 1000.0f;
        const float debrisConeDegrees = debrisCfg.coneDegreesMin +
            (debrisCfg.coneDegreesMax - debrisCfg.coneDegreesMin) * force;
        const float debrisConeRadius = std::tan(glm::radians(debrisConeDegrees));
        const float radial = std::sqrt((float)(rand() % 1001) / 1000.0f) * debrisConeRadius;
        const glm::vec3 direction = glm::normalize(
            forward +
            tangent * std::cos(angle) * radial +
            bitangent * std::sin(angle) * radial);

        const float speed = debrisCfg.speedMin +
            (debrisCfg.speedMax - debrisCfg.speedMin) * force;

        EffectPart deb;
        deb.position = hitPoint + direction * debrisCfg.spawnOffset;
        deb.velocity = direction * speed;
        deb.velocity.z += debrisCfg.verticalVelocityMin +
            (debrisCfg.verticalVelocityMax - debrisCfg.verticalVelocityMin) *
            ((float)(rand() % 1001) / 1000.0f);
        const float debrisSize = debrisCfg.sizeMin +
            (debrisCfg.sizeMax - debrisCfg.sizeMin) * force +
            debrisCfg.sizeJitter * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        deb.halfSize = glm::vec3(std::max(0.001f, debrisSize));
        deb.color = debrisCfg.color;
        deb.alpha = debrisCfg.alpha;
        deb.maxLifetime = debrisCfg.lifetimeMin +
            (debrisCfg.lifetimeMax - debrisCfg.lifetimeMin) * force;
        const float rotationRadians = glm::radians(debrisCfg.rotationRandomDegrees) *
            ((float)(rand() % 1001) / 1000.0f);
        deb.rotation = glm::vec3(rotationRadians, rotationRadians, rotationRadians);
        const float angularSpeed = debrisCfg.angularSpeedMin +
            (debrisCfg.angularSpeedMax - debrisCfg.angularSpeedMin) *
            ((float)(rand() % 1001) / 1000.0f);
        deb.angularVelocity = glm::vec3(angularSpeed);
        deb.box = true;
        deb.gravity = debrisCfg.gravity;
        deb.drag = debrisCfg.drag;
        deb.affectedByGravity = debrisCfg.affectedByGravity;
        deb.billboardText = false;
        deb.replayType = "debris";
        spawn(deb);
    }

    if (DebugConfig::DEBUG_BLOOD_HITS) {
        printf("[BLOOD] force=%.2f blood=%d debris=%d speed=%.2f cone=%.0f\n",
               force, bloodCount, debrisCount, baseSpeed, coneDegrees);
    }

    ReplayEffectEvent emitter;
    emitter.type = "blood_spurt_emitter";
    emitter.position = hitPoint;
    emitter.direction = forward;
    emitter.lifetime = 0.6f;
    emitter.color = glm::vec4(0.95f, 0.02f, 0.04f, 1.0f);
    emitter.sourceActorId = sourceActorId;
    emitter.targetActorId = targetActorId;
    captureReplayEffect(emitter);

    spawnBloodSurfaceDecals(hitPoint, forward, tangent, bitangent, damageScale, force,
                            sourceActorId, targetActorId, amountScale, lifetimeScale);
}

void EffectPartSystem::spawnGoreEffect(glm::vec3 hitPoint, glm::vec3 direction,
                                       glm::vec3 normal, float damage,
                                       float contactForce, const std::string& bodyPart,
                                       int partHealthAfter, bool partDestroyed,
                                       const std::string& targetActorId)
{
    MIMITA_PERF_SCOPE("EffectPart::SpawnGoreEffect");
    if (!mEffectsEnabled) return;
    const auto& data = ImpactDecalsConfig::instance().data();
    const GoreConfig& gore = data.gore;
    if (!data.enabled || !gore.enabled) return;

    const glm::vec3 forward = glm::length(direction) > 0.001f
        ? glm::normalize(direction) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 upHint = glm::length(normal) > 0.001f
        ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 tangent = glm::normalize(
        std::fabs(forward.z) < 0.9f
            ? glm::cross(forward, glm::vec3(0.0f, 0.0f, 1.0f))
            : glm::cross(forward, upHint));
    const glm::vec3 bitangent = glm::normalize(glm::cross(forward, tangent));

    const ActorBodyConfig& bodyCfg = ActorBodyConfig::instance();
    const float maxHealth = (float)std::max(1, bodyCfg.partMaxHealth);
    ActorBodyLayer layer = ActorBodyLayer::Skin;
    if (partDestroyed || partHealthAfter == 0)
        layer = ActorBodyLayer::Destroyed;
    else if (partHealthAfter > 0 && (float)partHealthAfter <=
             maxHealth * bodyCfg.boneThreshold)
        layer = ActorBodyLayer::Bone;
    else if (partHealthAfter > 0 && (float)partHealthAfter <=
             maxHealth * bodyCfg.meatThreshold)
        layer = ActorBodyLayer::Meat;

    const float forceScale = contactForce > 0.0f
        ? std::clamp(contactForce / 60.0f, 0.0f, 1.0f)
        : 0.0f;
    const float force = std::clamp(std::max(
        damage / 100.0f, forceScale), 0.0f, 1.0f);
    const float chunkMult = partDestroyed ? gore.destroyedChunkMultiplier : 1.0f;
    const float boneMult = partDestroyed ? gore.destroyedBoneMultiplier : 1.0f;
    const float mistMult = partDestroyed ? gore.destroyedMistMultiplier : 1.0f;

    auto randomDirection = [&](float coneDegreesMin, float coneDegreesMax) {
        const float coneDegrees = glm::mix(coneDegreesMin, coneDegreesMax, force);
        const float coneRadius = std::tan(glm::radians(coneDegrees));
        const float angle = (float)(rand() % 6284) / 1000.0f;
        const float radial = std::sqrt((float)(rand() % 1001) / 1000.0f) * coneRadius;
        return glm::normalize(forward + tangent * std::cos(angle) * radial +
                              bitangent * std::sin(angle) * radial);
    };

    auto spawnChunk = [&](const GoreChunkConfig& cfg, int count, bool bone) {
        if (!cfg.enabled) return;
        count = std::clamp(count, 0, 64);
        for (int i = 0; i < count; ++i) {
            EffectPart part;
            const glm::vec3 dir = randomDirection(cfg.coneDegreesMin,
                                                  cfg.coneDegreesMax);
            const float speed = glm::mix(cfg.speedMin, cfg.speedMax,
                (float)(rand() % 1001) / 1000.0f);
            const float size = glm::mix(cfg.sizeMin, cfg.sizeMax,
                (float)(rand() % 1001) / 1000.0f) * (0.7f + 0.3f * force);
            part.position = hitPoint + dir * 0.04f;
            part.velocity = dir * speed;
            part.gravity = cfg.gravity;
            part.drag = cfg.drag;
            part.affectedByGravity = true;
            part.maxLifetime = glm::mix(cfg.lifetimeMin, cfg.lifetimeMax,
                (float)(rand() % 1001) / 1000.0f);
            part.scale = std::max(0.005f, size);
            part.endScale = part.scale * 0.75f;
            part.color = cfg.color;
            part.alpha = 1.0f;
            part.billboardText = false;
            part.sourceActorId = "gore";
            part.targetActorId = targetActorId;
            part.rotation = glm::vec3(
                (float)(rand() % 6284) / 1000.0f,
                (float)(rand() % 6284) / 1000.0f,
                (float)(rand() % 6284) / 1000.0f);
            part.angularVelocity = glm::vec3(
                (float)(rand() % 1001) / 250.0f,
                (float)(rand() % 1001) / 250.0f,
                (float)(rand() % 1001) / 250.0f);
            if (bone) {
                part.box = true;
                part.replayType = "gore_bone";
            } else {
                part.texturePath = cfg.texture;
                part.replayType = cfg.texture.empty() ? "gore_flesh" : "hitfx_particle";
            }
            spawn(part);
        }
    };

    auto spawnMist = [&](const glm::vec3& origin, float coneMin, float coneMax,
                         int count, float sizeScale) {
        if (!gore.mist.enabled) return;
        count = std::clamp(count, 0, 96);
        for (int i = 0; i < count; ++i) {
            EffectPart part;
            const glm::vec3 dir = randomDirection(coneMin, coneMax);
            const float speed = glm::mix(gore.mist.speedMin, gore.mist.speedMax,
                (float)(rand() % 1001) / 1000.0f);
            const float size = glm::mix(gore.mist.sizeMin, gore.mist.sizeMax,
                (float)(rand() % 1001) / 1000.0f) * sizeScale;
            part.position = origin + dir * 0.04f;
            part.velocity = dir * speed;
            part.gravity = gore.mist.gravity;
            part.drag = gore.mist.drag;
            part.affectedByGravity = true;
            part.maxLifetime = glm::mix(gore.mist.lifetimeMin,
                                        gore.mist.lifetimeMax,
                (float)(rand() % 1001) / 1000.0f);
            part.scale = std::max(0.01f, size);
            part.endScale = part.scale * gore.mist.endSizeScale;
            part.color = glm::vec3(0.55f, 0.01f, 0.015f);
            part.alpha = glm::mix(gore.mist.alphaMin, gore.mist.alphaMax, force);
            part.useEndAlpha = true;
            part.endAlpha = 0.0f;
            part.billboardText = false;
            part.texturePath = gore.mist.texture;
            part.replayType = gore.mist.texture.empty() ? "gore_mist" : "hitfx_particle";
            part.sourceActorId = "gore";
            part.targetActorId = targetActorId;
            spawn(part);
        }
    };

    int fleshCount = (int)std::lround(glm::mix(
        (float)gore.fleshChunks.countMin, (float)gore.fleshChunks.countMax,
        force) * chunkMult);
    int boneCount = (int)std::lround(glm::mix(
        (float)gore.boneShards.countMin, (float)gore.boneShards.countMax,
        force) * boneMult);
    if (layer == ActorBodyLayer::Skin) {
        fleshCount = std::max(0, fleshCount / 2);
        boneCount = 0;
    } else if (layer == ActorBodyLayer::Meat) {
        boneCount = std::max(0, boneCount / 2);
    } else if (layer == ActorBodyLayer::Bone || layer == ActorBodyLayer::Destroyed) {
        fleshCount = std::max(1, fleshCount);
    }
    if (partDestroyed) {
        fleshCount = std::max(fleshCount, 6);
        boneCount = std::max(boneCount, 4);
    }
    spawnChunk(gore.fleshChunks, fleshCount, false);
    spawnChunk(gore.boneShards, boneCount, true);

    // Semi-realistic organ primitives. These are deliberately simple colored
    // boxes: readable viscera without a per-organ mesh or fluid simulation.
    int organCount = 0;
    if (bodyPart == "torso" && force >= 0.60f)
        organCount = 1 + (force > 0.85f ? 1 : 0) + (partDestroyed ? 1 : 0);
    else if (bodyPart == "head" && force > 0.85f)
        organCount = partDestroyed ? 2 : 1;
    for (int i = 0; i < organCount; ++i) {
        const glm::vec3 dir = randomDirection(12.0f, 34.0f);
        EffectPart organ;
        organ.position = hitPoint + dir * 0.05f;
        organ.velocity = dir * (2.5f + force * 4.0f);
        organ.gravity = 22.0f;
        organ.drag = 0.35f;
        organ.affectedByGravity = true;
        organ.maxLifetime = 0.8f + 0.5f * force;
        organ.halfSize = glm::vec3(0.035f + 0.03f * force);
        organ.scale = glm::length(organ.halfSize);
        organ.endScale = organ.scale * 0.8f;
        organ.color = (bodyPart == "head")
            ? glm::vec3(0.72f, 0.22f, 0.20f)
            : (i == 0 ? glm::vec3(0.45f, 0.02f, 0.025f)   // liver
                      : glm::vec3(0.72f, 0.18f, 0.15f));  // lung/heart
        organ.alpha = 0.95f;
        organ.box = true;
        organ.billboardText = false;
        organ.texturePath = gore.fleshChunks.texture;
        organ.replayType = "gore_organ";
        organ.targetActorId = targetActorId;
        organ.rotation = glm::vec3((float)(rand() % 6284) / 1000.0f);
        organ.angularVelocity = glm::vec3(2.0f + force * 4.0f);
        spawn(organ);
    }
    spawnMist(hitPoint, gore.mist.coneDegreesMin, gore.mist.coneDegreesMax,
              (int)std::lround(glm::mix((float)gore.mist.countMin,
                                        (float)gore.mist.countMax, force) * mistMult),
              1.0f);

    if (gore.exitConeEnabled && (partDestroyed || force > 0.55f)) {
        float depth = gore.limbDepthM;
        float cone = gore.limbConeDegrees;
        if (bodyPart == "head") {
            depth = gore.headDepthM;
            cone = gore.headConeDegrees;
        } else if (bodyPart == "torso") {
            depth = gore.torsoDepthM;
            cone = gore.torsoConeDegrees;
        }
        const glm::vec3 exitPoint = hitPoint + forward * depth;
        const int exitCount = (int)std::lround(glm::mix(
            (float)gore.mist.countMin, (float)gore.mist.countMax, force) *
            gore.exitMistCountScale);
        spawnMist(exitPoint, cone, cone * 1.6f, exitCount, 1.35f);
    }

    const int decalCount = (int)std::lround(
        (float)std::max(1, data.blood.minCount) *
        (partDestroyed ? gore.destroyedDecalMultiplier : 1.0f));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "bloodtest.blood-effect.applied", targetActorId,
        "gore effect applied from confirmed body hit", 0,
        nlohmann::json{
            {"actor_id", targetActorId},
            {"part_id", bodyPart},
            {"impact_position", {hitPoint.x, hitPoint.y, hitPoint.z}},
            {"impact_force", force},
            {"contact_force", contactForce},
            {"damage", damage},
            {"effect_id", "bloodtest_gore"},
            {"layer_after", (int)layer},
            {"part_destroyed", partDestroyed},
            {"flesh_chunks", fleshCount},
            {"bone_shards", boneCount},
            {"organ_chunks", organCount},
            {"mist_particles", (int)std::lround(glm::mix(
                (float)gore.mist.countMin, (float)gore.mist.countMax, force) *
                mistMult)},
            {"decal_count", decalCount},
            {"result", "applied"}},
        __FILE__, __LINE__, __FUNCTION__);
}

void EffectPartSystem::spawnClientBloodFeedback(int damage, float force)
{
    if (!mEffectsEnabled || damage <= 0) return;
    const auto& cfg = ImpactDecalsConfig::instance().data();
    const auto& feedback = cfg.blood.clientFeedback;
    if (!cfg.enabled || !cfg.blood.enabled || !feedback.enabled) return;

    const float damageT = std::clamp(
        damage / std::max(0.001f, feedback.damageAtMax), 0.0f, 1.0f);
    const float forceT = std::clamp(
        force / std::max(0.001f, feedback.forceAtMax), 0.0f, 1.0f);
    const float strength = std::max(damageT, forceT);
    const int count = std::clamp((int)std::round(
        feedback.minCount + (feedback.maxCount - feedback.minCount) * strength), 0, 32);

    for (int i = 0; i < count; ++i) {
        const float right = ((float)(rand() % 2001) / 1000.0f - 1.0f) * feedback.rightOffset;
        const float up = ((float)(rand() % 2001) / 1000.0f - 1.0f) * feedback.upOffset;
        const float forward = feedback.forwardOffsetMin +
            (feedback.forwardOffsetMax - feedback.forwardOffsetMin) *
            ((float)(rand() % 1001) / 1000.0f);
        const float size = feedback.sizeMin +
            (feedback.sizeMax - feedback.sizeMin) * strength;

        EffectPart effect;
        effect.position = glm::vec3(0.0f);
        effect.cameraLocked = true;
        effect.cameraOffset = glm::vec3(right, up, forward);
        effect.replayType = "client_blood_feedback";
        effect.color = feedback.color;
        effect.scale = std::max(0.001f, size);
        effect.alpha = feedback.alphaMin +
            (feedback.alphaMax - feedback.alphaMin) * strength;
        effect.maxLifetime = feedback.lifetimeMin +
            (feedback.lifetimeMax - feedback.lifetimeMin) * strength;
        effect.rotation.z = (float)(rand() % 6284) / 1000.0f;
        effect.billboardText = false;
        effect.sticky = true;
        spawn(effect);
    }

    if (StructuredLogger::instance().shouldLog(
            StructuredCategory::Rendering, StructuredLevel::Important)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "presentation.local_blood_feedback", "local-player", "damage-confirmed", 0,
            nlohmann::json{{"damage", damage}, {"force", force},
                           {"count", count}, {"camera_locked", true}});
    }
}

void EffectPartSystem::spawnBloodSurfaceDecals(
    const glm::vec3& hitPoint,
    const glm::vec3& forward,
    const glm::vec3& tangent,
    const glm::vec3& bitangent,
    float damageScale,
    float force,
    const std::string& sourceActorId,
    const std::string& targetActorId,
    float amountScale,
    float lifetimeScale)
{
    if (!mDecalsEnabled) return;
    // Blood surface splats: deferred ray-tracing approach.
    // Instead of ray-tracing ALL decals immediately (which causes frame spikes),
    // we queue the requests and process them 2 per frame in updatePendingBloodDecals().
    const auto& cfg = ImpactDecalsConfig::instance().data();
    const auto& bloodCfg = cfg.blood;
    if (!cfg.enabled || !bloodCfg.enabled || !mWorld)
        return;

    const int decalCount = (int)std::round(std::max(1, (int)std::round(
        bloodCfg.minCount + (bloodCfg.count - bloodCfg.minCount) * force)) *
        std::clamp(amountScale, 0.0f, 4.0f));
    const float decalRadius = bloodCfg.minRadius +
        (bloodCfg.radius - bloodCfg.minRadius) * force;
    const float coneDist = std::max(0.5f, bloodCfg.coneDistance);
    const float decalConeRadius = std::tan(glm::radians(std::max(1.0f, bloodCfg.coneDegrees)));
    mBloodDebugSegmentCount = 0;

    // Queue all decal requests for deferred processing
    for (int dec = 0; dec < decalCount; ++dec) {
        const float angle = (float)(rand() % 6284) / 1000.0f;
        const float radial = std::sqrt((float)(rand() % 1001) / 1000.0f) * decalConeRadius;
        const float dist = 0.5f + ((float)(rand() % 1001) / 1000.0f) * (coneDist - 0.5f);
        const glm::vec3 coneDir = glm::normalize(
            forward +
            tangent * std::cos(angle) * radial +
            bitangent * std::sin(angle) * radial);

        BloodDecalRequest req;
        req.hitPoint = hitPoint + coneDir * dist;
        req.forward = coneDir;
        req.tangent = tangent;
        req.bitangent = bitangent;
        req.damageScale = damageScale;
        req.force = force;
        // Bigger stamps near the impact and cone center, progressively smaller
        // toward the cone edge and the far end. This is the requested blood
        // splatter shape: dense large central splats with small edge spatter.
        const float radial01 = decalConeRadius > 0.001f
            ? std::clamp(radial / decalConeRadius, 0.0f, 1.0f) : 0.0f;
        const float distance01 = coneDist > 0.5001f
            ? std::clamp((dist - 0.5f) / (coneDist - 0.5f), 0.0f, 1.0f) : 0.0f;
        req.radiusScale = std::clamp(
            0.35f + 0.65f * (1.0f - radial01) * (1.0f - 0.45f * distance01) *
            (0.65f + 0.35f * force), 0.2f, 1.25f);
        req.lifetimeScale = lifetimeScale;
        req.sourceActorId = sourceActorId;
        req.targetActorId = targetActorId;

        // Cap pending requests to avoid unbounded growth
        if ((int)mBloodDecalRequests.size() < bloodCfg.maxCount)
            mBloodDecalRequests.push_back(std::move(req));
    }

    if (DebugConfig::DEBUG_BLOOD_HITS) {
        Debug::log(Debug::Category::NpcCombat,
            "[BLOOD DECAL] queued=%d pending=%zu\n", decalCount, mBloodDecalRequests.size());
    }
}

// Process deferred blood decal requests: ray-trace at most rayBudgetPerFrame per frame.
// Called from update() to spread the expensive ray-trace cost across multiple frames.
void EffectPartSystem::processDeferredBloodDecals()
{
    if (!mDecalsEnabled) {
        mBloodDecalRequests.clear();
        return;
    }
    const auto& cfg = ImpactDecalsConfig::instance().data();
    const auto& bloodCfg = cfg.blood;
    if (!cfg.enabled || !bloodCfg.enabled || !mWorld) {
        mBloodDecalRequests.clear();
        return;
    }

    const int rayBudget = std::max(1, bloodCfg.stagger.rayBudgetPerFrame);
    int raysCast = 0;

    auto it = mBloodDecalRequests.begin();
    while (it != mBloodDecalRequests.end() && raysCast < rayBudget) {
        const auto& req = *it;

        // Prefer the surface the exit cone actually faces. This puts blood on
        // the wall behind a victim; the downward fallback still paints floors
        // when the shot is angled into the ground.
        BloodWorldHit surfaceHit;
        bool foundSurface = false;
        BloodWorldHit fwdHit;
        if (traceBloodSegment(*mWorld, req.hitPoint,
                              req.hitPoint + req.forward * 3.5f, fwdHit)) {
            fwdHit.position += fwdHit.normal * 0.01f;
            surfaceHit = fwdHit;
            foundSurface = true;
        }

        if (!foundSurface) {
            BloodWorldHit downHit;
            const float downLen = 2.0f + req.damageScale * 1.0f;
            if (traceBloodSegment(*mWorld, req.hitPoint,
                                  req.hitPoint + glm::vec3(0, 0, -downLen), downHit)) {
                downHit.position += downHit.normal * 0.01f;
                surfaceHit = downHit;
                foundSurface = true;
            }
        }

        if (!foundSurface) {
            const glm::vec3 sideDir = glm::normalize(glm::cross(req.forward, glm::vec3(0, 0, 1)));
            BloodWorldHit sideHit;
            if (traceBloodSegment(*mWorld, req.hitPoint, req.hitPoint + sideDir * 2.0f, sideHit)) {
                sideHit.position += sideHit.normal * 0.01f;
                surfaceHit = sideHit;
                foundSurface = true;
            }
        }

        raysCast++;

        if (!foundSurface) {
            it = mBloodDecalRequests.erase(it);
            continue;
        }

        // Create the SurfaceDecal from the ray-trace result
        const float decalRadius = (bloodCfg.minRadius +
            (bloodCfg.radius - bloodCfg.minRadius) * req.force) *
            std::clamp(req.radiusScale, 0.2f, 1.25f);

        SurfaceDecal decal;
        decal.position = surfaceHit.position;
        decal.normal = surfaceHit.normal;
        // Random in-plane axis so repeated splats do not share one rotation.
        {
            const float ra = (float)(rand() % 6284) / 1000.0f;
            decal.axis = glm::vec3(std::cos(ra), std::sin(ra), 0.1234f);
            decal.rotationRadians = ra;
        }
        const float jr = 1.0f + bloodCfg.colorVariation * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        const float jg = 1.0f + bloodCfg.colorVariation * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        const float jb = 1.0f + bloodCfg.colorVariation * ((float)(rand() % 2001) / 1000.0f - 1.0f);
        decal.color = glm::vec3(
            std::clamp(bloodCfg.color.x * jr, 0.0f, 1.0f),
            std::clamp(bloodCfg.color.y * jg, 0.0f, 1.0f),
            std::clamp(bloodCfg.color.z * jb, 0.0f, 1.0f));
        decal.kind = SurfaceDecalKind::Blood;
        decal.radius = std::max(0.005f, decalRadius);
        decal.height = std::max(0.005f, bloodCfg.height);
        decal.lifetime = bloodCfg.lifetime * req.lifetimeScale;
        decal.fadeTime = bloodCfg.fadeTime * req.lifetimeScale;
        decal.alpha = bloodCfg.alpha;
        decal.baseAlpha = bloodCfg.alpha;
        decal.darkenOverLifetime = bloodCfg.colorOverLifetime.enabled;
        decal.colorStart = bloodCfg.colorOverLifetime.startColor;
        decal.colorEnd = bloodCfg.colorOverLifetime.endColor;
        decal.darkenStartSeconds = bloodCfg.colorOverLifetime.darkenStartSeconds;
        decal.darkenEndSeconds = bloodCfg.colorOverLifetime.darkenEndSeconds;
        pushSurfaceDecal(decal, bloodCfg.maxCount, "entity_hit_blood_surface",
                         req.sourceActorId, req.targetActorId);

        // Record replay event
        ReplayEffectEvent decalEvent;
        decalEvent.type = "blood_splatter";
        decalEvent.position = decal.position;
        decalEvent.normal = decal.normal;
        decalEvent.scale = glm::vec3(decal.radius, decal.radius, decal.height);
        decalEvent.color = glm::vec4(decal.color, decal.alpha);
        decalEvent.lifetime = decal.lifetime;
        decalEvent.sourceActorId = req.sourceActorId;
        decalEvent.targetActorId = req.targetActorId;
        captureReplayEffect(decalEvent);

        it = mBloodDecalRequests.erase(it);
    }

    // Cap queue size to prevent unbounded growth
    const int maxQueueSize = bloodCfg.maxCount * 2;
    while ((int)mBloodDecalRequests.size() > maxQueueSize)
        mBloodDecalRequests.erase(mBloodDecalRequests.begin());
}
