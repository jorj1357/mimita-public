#include "combat/weapon-audio.h"
#include "npc/npc.h"
#include "game/resident-state-module.h"
// 08 31 2026, 17 24
/* purpose
* Owns client-side network projectile prediction, adoption, correction, and rendering.
* Steps rocket and grenade projectiles through the shared projectile physics kernel.
* Processes authoritative projectile spawn, state, explosion, despawn, and attack results.
* Does NOT validate projectile hits, damage, ammo, cooldowns, death, or server authority.
* Does NOT send legacy direct projectile fire packets for active gameplay.
* Does NOT own local single-player rocket or persistent grenade simulation.
*/

#include "network/multiplayer-context.h"
#include "network/simulation-constants.h"
#include "config/networking-config.h"
#include "config/weapon-tracers-config.h"
#include "network/confirmed-damage-presentation.h"
#include "network/pending-victim-damage.h"
#include "rpg/rpg-profile-store.h"
#include "audio/audio.h"
#include "audio/hitmarker-audio.h"
#include "network/network-weapons.h"
#include "killfeed/killfeed.h"

#include "network/weapon-runtime-reconciliation.h"
#include "network/disagreement-visuals.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "debug/crash-handler.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <chrono>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "audio/audio.h"
#include "camera.h"
#include "combat/client-collision-world-view.h"
#include "combat/explosion-fx.h"
#include "combat/grenade-registry.h"
#include "combat/projectile-render.h"
#include "combat/projectile-simulation.h"
#include "combat/weapon-system.h"
#include "combat/weapon-fire.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-runtime.h"
#include "combat/weapon-types.h"
#include "render/dynamic-light.h"
#include "impact/impact-system.h"
#include "physics/physical-entity.h"
#include "physics/ray-utils.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "replay/replay.h"
#include "terminal/terminal-state.h"
#include "world/world.h"
#include "physics/movement/physics-collision.h"
#include "ragdoll/ragdoll-mode.h"

namespace MimitaNet {
namespace {

struct ClientSmokeVolume {
    glm::vec3 position{0.0f};
    float radius = 7.5f;
    int remainingTicks = 0;
    int totalTicks = 0;
    float tickAccumulator = 0.0f;
};

static std::vector<ClientSmokeVolume> gSmokeVolumes;

struct ClientFireVolume {
    glm::vec3 position{0.0f};
    float radius = 5.0f;
    float height = 3.0f;
    int remainingTicks = 0;
    int totalTicks = 0;
    float tickAccumulator = 0.0f;
};

static std::vector<ClientFireVolume> gFireVolumes;

// Client presentation volumes age in fixed 60 Hz ticks. The frame dt only
// advances an accumulator; the stored lifetime and countdown are ticks.
static void advanceClientVolumeTicks(int& remainingTicks, float& accumulator, float dt)
{
    accumulator += std::max(0.0f, dt);
    constexpr float kTick = 1.0f / 60.0f;
    while (accumulator >= kTick && remainingTicks > 0) {
        accumulator -= kTick;
        --remainingTicks;
    }
}

static bool grenadeLineOfSight(const glm::vec3& from, const glm::vec3& to)
{
    if (!mimita::game::worldPtr()) return true;
    const glm::vec3 delta = to - from;
    const float length = glm::length(delta);
    if (length <= 0.001f) return true;
    const glm::vec3 direction = delta / length;
    for (const CollisionTriangle& triangle : mimita::game::worldPtr()->collisionMesh.triangles) {
        float hitDistance = 0.0f;
        if (rayTriangle(from, direction, triangle, hitDistance) &&
            hitDistance < length - 0.15f)
            return false;
    }
    return true;
}

// ── Grenade diagnostic logging helper ────────────────────────────────
// Writes to both StructuredLogger (category file + summary) and the
// dedicated grenade-*.txt file.  Provides consistent formatting.
static uint64_t gGrenadeSeq = 0;

static void logGrenadeEvent(
    ::StructuredCategory cat,
    ::StructuredLevel level,
    const char* eventId,
    const std::string& correlationId,
    const char* reason,
    const char* fmt, ...)
{
    ::StructuredLogger& logger = ::StructuredLogger::instance();
    if (!logger.shouldLog(cat, level))
        return;

    char msg[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    ::StructuredLogger::Entry e;
    e.category = cat;
    e.level = level;
    e.eventId = eventId;
    e.correlationId = correlationId;
    e.reason = reason ? reason : "";
    e.sourceFile = __FILE__;
    e.sourceLine = __LINE__;
    e.functionName = __FUNCTION__;
    e.message = msg;
    logger.write(e);
    ++gGrenadeSeq;
}

bool finiteVec(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

const WeaponDefinition* projectileDefinition(uint8_t weapon)
{
    const char* id = nullptr;
    if (weapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
        id = "grenade_launcher";
    else if (weapon == NETWORK_WEAPON_ROCKET_LAUNCHER)
        id = "rocket_launcher";
    else if (weapon == NETWORK_WEAPON_PROJECTILE_RIFLE)
        id = "projectile_rifle";
    if (!id)
        return nullptr;
    return WeaponRegistry::instance().get(id);
}

const WeaponDefinition* projectileDefinition(uint16_t weaponDefNetworkId, uint8_t fallbackWeapon)
{
    if (weaponDefNetworkId != 0) {
        if (const std::string* id = weaponIdForDefNetworkId(weaponDefNetworkId))
            if (const WeaponDefinition* def = WeaponRegistry::instance().get(*id))
                return def;
    }
    return projectileDefinition(fallbackWeapon);
}

float cp(const WeaponDefinition* def, const char* key, float fallback)
{
    if (!def)
        return fallback;
    auto it = def->customParams.find(key);
    return it != def->customParams.end() ? it->second : fallback;
}

ProjectileVisualConfig projectileVisualConfig(uint8_t weapon)
{
    return projectileVisualConfigForWeapon(networkWeaponTypeName(weapon));
}

ProjectileVisualConfig projectileVisualConfig(const NetworkProjectile& projectile)
{
    if (projectile.weaponDefNetworkId != 0) {
        if (const std::string* id = weaponIdForDefNetworkId(projectile.weaponDefNetworkId))
            return projectileVisualConfigForWeapon(*id);
    }
    return projectileVisualConfig(projectile.weaponType);
}

uint32_t provisionalProjectileId(uint32_t requestId)
{
    if (requestId == 0)
        return 0;
    return 0x80000000u | (requestId & 0x7fffffffu);
}

void configureNetworkProjectile(NetworkProjectile& projectile,
                                const WeaponDefinition* def)
{
    if (!def)
        return;
    projectile.lifetime = def->projectileLifetime > 0.0f
        ? def->projectileLifetime
        : projectile.lifetime;
    projectile.radius = def->projectileRadius > 0.0f
        ? def->projectileRadius
        : projectile.radius;
    projectile.gravity = cp(def, "gravity", 20.0f);
    projectile.drag = cp(def, "drag", 0.15f);
    projectile.restitution = cp(def, "bounceRestitution", 0.35f);
    projectile.friction = cp(def, "bounceFriction", 0.5f);
    projectile.armingDistance = cp(def, "armingDistance", 2.0f);
    projectile.armingTime = cp(def, "armingTime", 0.0f);
    projectile.minBounceSpeed = cp(def, "minBounceSpeed", 0.1f);
    projectile.angularDrag = cp(def, "angularDrag", 0.3f);
    projectile.maxBounceCount = (int)cp(def, "maxBounceCount", 10.0f);
    projectile.explodeOnPlayerImpact = cp(def, "explodeOnPlayerImpact", 1.0f) > 0.0f;
    projectile.explodeOnWorldImpact = cp(def, "explodeOnWorldImpact", 0.0f) > 0.0f;
    projectile.explodeOnLifetime = cp(def, "explodeOnLifetime", 1.0f) > 0.0f;
    projectile.penetrationsRemaining = std::max(1, def->penetrationCount);
}

ProjectilePhysicsState makePhysicsState(const NetworkProjectile& projectile)
{
    ProjectilePhysicsState state;
    state.position = projectile.position;
    state.velocity = projectile.velocity;
    state.rotation = projectile.rotation;
    state.angularVelocity = projectile.angularVelocity;
    state.age = projectile.age;
    state.bounceCount = projectile.bounceCount;
    state.exploded = projectile.exploded;
    state.sleeping = projectile.worldTouched &&
        glm::length(projectile.velocity) <= 0.0001f &&
        glm::length(projectile.angularVelocity) <= 0.0001f;
    return state;
}

ProjectilePhysicsConfig makePhysicsConfig(const NetworkProjectile& projectile)
{
    ProjectilePhysicsConfig config;
    config.speed = glm::length(projectile.velocity);
    config.radius = projectile.radius;
    config.lifetime = projectile.lifetime;
    config.armingDistance = projectile.armingDistance;
    config.gravity = projectile.gravity;
    config.drag = projectile.drag;
    config.angularDrag = projectile.angularDrag;
    config.restitution = projectile.restitution;
    config.friction = projectile.friction;
    config.maxBounceCount = projectile.maxBounceCount;
    config.minBounceSpeed = projectile.minBounceSpeed;
    config.bounceEnabled = projectile.maxBounceCount > 0;
    if (const std::string* id = weaponIdForDefNetworkId(projectile.weaponDefNetworkId)) {
        if (const WeaponDefinition* def = WeaponRegistry::instance().get(*id)) {
            const auto cp = [def](const char* key, float fallback) {
                auto it = def->customParams.find(key);
                return it != def->customParams.end() ? it->second : fallback;
            };
            config.passThroughWorld = cp("passThroughWorld", 0.0f) > 0.0f;
            config.passThroughActors = cp("passThroughActors", 0.0f) > 0.0f;
        }
    }
    return config;
}

void applyPhysicsState(NetworkProjectile& projectile,
                       const ProjectilePhysicsState& state)
{
    projectile.position = state.position;
    projectile.velocity = state.velocity;
    projectile.rotation = state.rotation;
    projectile.angularVelocity = state.angularVelocity;
    projectile.age = state.age;
    projectile.bounceCount = state.bounceCount;
}

std::vector<ClientCollisionWorldView::PlayerReplica> projectileReplicas(
    const MultiplayerContext& ctx)
{
    std::vector<ClientCollisionWorldView::PlayerReplica> replicas;
    replicas.reserve(ctx.remotePlayers.size() + ctx.remoteNpcs.size());
    for (const auto& entry : ctx.remotePlayers)
    {
        const Player& player = entry.second;
        ClientCollisionWorldView::PlayerReplica replica;
        replica.playerId = entry.first;
        replica.spawnGeneration = player.spawnGeneration;
        replica.pos = player.pos;
        replica.dead = player.dead;
        replica.sizeScale = player.sizeScale;
        Capsule capsule = player.getCapsule();
        replica.capsuleRadius = capsule.r;
        replica.capsuleHeight = std::max(0.001f, capsule.b.z - capsule.a.z);
        replica.capsuleCenter = (capsule.a + capsule.b) * 0.5f;
        replicas.push_back(replica);
    }
    for (const auto& entry : ctx.remoteNpcs)
    {
        const Player& npc = entry.second;
        ClientCollisionWorldView::PlayerReplica replica;
        replica.playerId = entry.first;
        replica.spawnGeneration = npc.spawnGeneration;
        replica.pos = npc.pos;
        replica.dead = npc.dead;
        replica.sizeScale = npc.sizeScale;
        Capsule capsule = npc.getCapsule();
        replica.capsuleRadius = capsule.r;
        replica.capsuleHeight = std::max(0.001f, capsule.b.z - capsule.a.z);
        replica.capsuleCenter = (capsule.a + capsule.b) * 0.5f;
        replicas.push_back(replica);
    }
    return replicas;
}

void removePredictedProjectileForRequest(MultiplayerContext& ctx,
                                         uint32_t requestId)
{
    ctx.predictedExplosions.erase(requestId);
    ctx.predictedSelfKnockbacks.erase(requestId);
    const uint32_t provisionalId = provisionalProjectileId(requestId);
    if (provisionalId != 0)
    {
        ctx.predictedProjectileIds.erase(provisionalId);
        ctx.networkProjectiles.erase(provisionalId);
    }
}

// ── Predicted projectile adoption ─────────────────────────────────────
// Renames the client-predicted projectile (provisional ID) to the authoritative
// server projectile ID, keeping its predicted=true flag and current sim pose so
// the visual never rubber-bands. Returns true when a prediction was adopted.
// Safe to call from any signal (AttackResult, spawn, or state recovery) and at
// any ordering: if the authoritative ID already exists, the predicted duplicate
// is simply dropped. This is what makes the local owner's rocket/grenade a
// single entity even when the unreliable spawn broadcast is lost (badconn).
bool adoptPredictedProjectile(MultiplayerContext& ctx,
                              uint32_t requestId,
                              uint32_t authoritativeId)
{
    const uint32_t provisionalId = provisionalProjectileId(requestId);
    if (provisionalId == 0 || authoritativeId == 0 || provisionalId == authoritativeId)
        return false;
    auto it = ctx.networkProjectiles.find(provisionalId);
    if (it == ctx.networkProjectiles.end())
        return false;
    if (ctx.networkProjectiles.count(authoritativeId) != 0)
    {
        // Recovery/spawn already created the authoritative projectile — drop the
        // predicted duplicate rather than ever showing two.
        ctx.networkProjectiles.erase(it);
        ctx.predictedProjectileIds.erase(provisionalId);
        return false;
    }
    NetworkProjectile projectile = it->second; // keeps predicted=true + sim pose
    ctx.networkProjectiles.erase(it);
    ctx.predictedProjectileIds.erase(provisionalId);
    projectile.projectileId = authoritativeId;
    ctx.networkProjectiles[authoritativeId] = projectile;
    ctx.predictedProjectileIds.insert(authoritativeId);
    printf("[PROJECTILE ADOPT] requestId=%u provisionalId=%u authoritativeId=%u weapon=%s\n",
           requestId, provisionalId, authoritativeId,
           networkWeaponTypeName(projectile.weaponType));
    return true;
}

// ── Client splash line-of-sight (mirrors the server's splashHasLineOfSight) ──
// Same wall-only blocking rule via the shared kernel helper, so predicted blast
// feedback and self-knockback match the server's authoritative splash verdict.
bool clientSplashHasLineOfSight(const World& world,
                                const glm::vec3& explosionPos,
                                const glm::vec3& victimPoint)
{
    const glm::vec3 delta = victimPoint - explosionPos;
    const float maxDist = glm::length(delta);
    if (maxDist < 0.75f)
        return true;
    const glm::vec3 dir = delta / maxDist;

    AABB rayBounds;
    rayBounds.min = glm::min(explosionPos, victimPoint);
    rayBounds.max = glm::max(explosionPos, victimPoint);
    std::vector<int> candidates;
    appendChunkTrianglesForAABB(world, rayBounds, 0.05f, candidates, "splashLineOfSight");

    return !splashRayBlockedByWall(explosionPos, dir, maxDist,
                                   candidates, world.collisionMesh.triangles);
}

// Nearest world-space body-part point (head/arms/legs/torso) on a rendered
// Player to the blast — same representation the beam/aim uses, never a capsule.
// Falls back to the torso center when the body parts aren't loaded.
bool playerSplashBodyPoint(const Player& p, const glm::vec3& blast, glm::vec3& outPoint)
{
    SplashBodyPartBox boxes[16];
    int count = 0;
    if (!p.physicalBody.parts.empty())
    {
        const_cast<Player&>(p).updateModelWorldTransforms();
        for (const PhysicalBodyPart& part : p.physicalBody.parts)
        {
            if (count >= 16)
                break;
            const glm::vec3 localCenter =
                (part.collider.localMin + part.collider.localMax) * 0.5f;
            boxes[count].center =
                glm::vec3(part.worldTransform * glm::vec4(localCenter, 1.0f));
            boxes[count].half = glm::max(
                (part.collider.localMax - part.collider.localMin) * 0.5f,
                glm::vec3(0.12f));
            ++count;
        }
    }
    if (count == 0)
    {
        const Capsule cap = p.getCapsule();
        outPoint = p.pos + glm::vec3(0.0f, 0.0f, (cap.a.z + cap.b.z) * 0.5f);
        return true;
    }
    return splashNearestBodyPartPoint(blast, boxes, count, outPoint);
}

// Declaration-order unblock for issue-d75f928fbd6f. Definition follows below.
const WeaponProjectileTrailConfig& projectileTrailConfigFor(const WeaponDefinition* def);

const WeaponProjectileTrailConfig& projectileTrailConfigFor(const WeaponDefinition* def);

void spawnProjectileTrail(NetworkProjectile& projectile, float dt)
{
    const bool rocket = projectile.weaponType == NETWORK_WEAPON_ROCKET_LAUNCHER;
    const bool grenade = projectile.weaponType == NETWORK_WEAPON_GRENADE_LAUNCHER;
    const bool rifle = projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE;
    const WeaponDefinition* def = projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
    if (projectileTrailConfigFor(def).enabled)
        return;
    const bool rifleTrail = rifle && cp(def, "projectileTrailEnabled", 1.0f) > 0.0f;
    if (!rocket && !grenade && !rifleTrail)
        return;

    const float rate = rocket
        ? 30.0f
        : rifle
            ? std::max(1.0f, cp(def, "projectileTrailEmitRate", 30.0f))
            : 18.0f;
    projectile.smokeAccumulator += rate * dt;
    while (projectile.smokeAccumulator >= 1.0f)
    {
        projectile.smokeAccumulator -= 1.0f;
        EffectPart part;
        // Trails use render position for smoothness. Rifle fire starts at the
        // rear of the projectile, so it visibly comes out of the back.
        const glm::vec3 direction = glm::length(projectile.renderVelocity) > 0.001f
            ? glm::normalize(projectile.renderVelocity)
            : glm::vec3(0.0f, 0.0f, 1.0f);
        const float rearOffset = cp(def, "projectileTrailRearOffset", 0.35f);
        part.position = projectile.renderPosition
            - direction * (rifle ? rearOffset : 0.0f);
        part.velocity = rocket
            ? projectile.renderVelocity * -0.08f
            : rifle
                ? -direction * cp(def, "projectileTrailParticleSpeed", 2.0f)
                : projectile.renderVelocity * 0.10f;
        part.lifetime = 0.0f;
        part.maxLifetime = rocket ? 0.8f
            : rifle ? cp(def, "projectileTrailLifetimeTicks", 15.0f) / 60.0f : 0.25f;
        part.scale = rocket ? 0.18f
            : rifle ? cp(def, "projectileTrailStartScale", 0.12f) : 0.04f;
        part.endScale = rocket ? 0.6f
            : rifle ? cp(def, "projectileTrailEndScale", 0.035f) : 0.01f;
        part.color = rocket ? glm::vec3(0.55f)
            : rifle ? glm::vec3(1.0f) : glm::vec3(1.0f, 0.65f, 0.15f);
        part.alpha = rocket ? 0.55f
            : rifle ? cp(def, "projectileTrailAlpha", 0.9f) : 0.9f;
        part.gravity = rocket || rifle ? 0.0f : 8.0f;
        part.affectedByGravity = !rocket && !rifle;
        if (rifle)
        {
            part.phaseColors = true;
            part.phaseColorStart = {
                cp(def, "projectileTrailWhiteR", 1.0f),
                cp(def, "projectileTrailWhiteG", 1.0f),
                cp(def, "projectileTrailWhiteB", 1.0f)};
            part.phaseColorMiddle = {
                cp(def, "projectileTrailOrangeR", 1.0f),
                cp(def, "projectileTrailOrangeG", 0.3f),
                cp(def, "projectileTrailOrangeB", 0.0f)};
            part.phaseColorEnd = {
                cp(def, "projectileTrailRedR", 0.8f),
                cp(def, "projectileTrailRedG", 0.02f),
                cp(def, "projectileTrailRedB", 0.0f)};
            part.phaseColorStartTicks = cp(def, "projectileTrailWhiteTicks", 1.0f);
            part.phaseColorMiddleTicks = cp(def, "projectileTrailOrangeTicks", 5.0f);
        }
        part.replayType = rocket ? "net_rocket_trail"
            : rifle ? "net_projectile_trail" : "net_grenade_spark";
        if (rocket && def && !def->projectileSmokeTexture.empty()) {
            part.texturePath = def->projectileSmokeTexture;
            part.replayType = "hitfx_particle";
        }
        EffectPartSystem::instance().spawn(part);
    }
}

const WeaponProjectileTrailConfig& projectileTrailConfigFor(const WeaponDefinition* def)
{
    const std::string weaponId = def ? def->id : std::string();
    return WeaponTracersConfig::instance().forWeapon(weaponId).projectileTrail;
}

void drawProjectileLineTrail(const Camera& camera, const NetworkProjectile& projectile,
                             const WeaponDefinition* def)
{
    const WeaponProjectileTrailConfig& trail = projectileTrailConfigFor(def);
    if (!trail.enabled || trail.style != "line" || projectile.trailHistory.size() < 2)
        return;
    const auto& current = projectile.trailHistory.back().position;
    const auto& previous = projectile.trailHistory[projectile.trailHistory.size() - 2].position;
    if (glm::length(current - previous) < 0.0005f)
        return;
    const int segments = std::clamp(trail.segments, 1, 16);
    for (int i = 0; i < segments; ++i) {
        const float t0 = (float)i / (float)segments;
        const float t1 = (float)(i + 1) / (float)segments;
        const glm::vec3 a = glm::mix(current, previous, t0);
        const glm::vec3 b = glm::mix(current, previous, t1);
        const float alpha = glm::mix(trail.startAlpha, trail.endAlpha, t0);
        DebugVis::drawFilledBeam(camera, a, b, trail.thickness,
                                 glm::vec4(trail.color, std::clamp(alpha, 0.0f, 1.0f)));
    }
}

void recordProjectileTrailSample(NetworkProjectile& projectile, float dt)
{
    const bool rifle = projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE;
    const WeaponDefinition* def = projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
    const WeaponProjectileTrailConfig& lineTrail = projectileTrailConfigFor(def);
    if (!rifle && !lineTrail.enabled)
        return;

    const int sampleTicks = std::clamp(
        (int)std::round(cp(def, "projectileTrailHistoryTicks", 10.0f)), 0, 120);
    if (sampleTicks <= 0 ||
        (!lineTrail.enabled && cp(def, "projectileTrailEnabled", 1.0f) <= 0.0f))
    {
        projectile.trailHistory.clear();
        projectile.trailSampleAccumulator = 0.0f;
        return;
    }

    projectile.trailSampleAccumulator += std::max(0.0f, dt) * 60.0f;
    while (projectile.trailSampleAccumulator >= 1.0f)
    {
        projectile.trailSampleAccumulator -= 1.0f;
        const uint32_t nextTick = projectile.trailHistory.empty()
            ? 0u : projectile.trailHistory.back().tick + 1u;
        projectile.trailHistory.push_back({projectile.renderPosition, nextTick});
    }

    while ((int)projectile.trailHistory.size() > sampleTicks + 1)
        projectile.trailHistory.pop_front();
}

uint64_t reliableEventKey(uint32_t eventSessionId, uint32_t eventId)
{
    return ((uint64_t)eventSessionId << 32) | (uint64_t)eventId;
}

void ackReliableEvent(MultiplayerContext& ctx, uint32_t eventId, uint32_t eventSessionId)
{
    if (eventId == 0 || eventSessionId == 0)
        return;
    ReliableEventAckPacket ack{};
    ack.header.type = PACKET_RELIABLE_EVENT_ACK;
    ack.header.tick = ctx.tick;
    ack.header.playerId = ctx.localPlayerId;
    ack.eventId = eventId;
    ack.eventSessionId = eventSessionId;
    mpSendPacket(ctx, &ack, sizeof(ack));
}

bool acceptReliableEventOnce(MultiplayerContext& ctx, uint32_t eventId, uint32_t eventSessionId)
{
    if (eventId == 0 || eventSessionId == 0)
        return true;
    if (ctx.reliableEventSessionId != 0 && eventSessionId != ctx.reliableEventSessionId)
    {
        if (ctx.lastReportedSessionMismatch != eventSessionId)
        {
            ctx.lastReportedSessionMismatch = eventSessionId;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.reliable.session-mismatch", std::to_string(ctx.localPlayerId),
                "reliable event used a different session; dropped without ack", ctx.tick,
                nlohmann::json{{"expected_session", ctx.reliableEventSessionId},
                               {"actual_session", eventSessionId},
                               {"event_id", eventId}});
        }
        return false;
    }
    ackReliableEvent(ctx, eventId, eventSessionId);
    const uint64_t key = reliableEventKey(eventSessionId, eventId);
    if (ctx.processedReliableEventIds.count(key))
        return false;
    ctx.processedReliableEventIds.insert(key);
    ctx.processedReliableEventOrder.push_back(key);
    while (ctx.processedReliableEventOrder.size() > 512)
    {
        ctx.processedReliableEventIds.erase(ctx.processedReliableEventOrder.front());
        ctx.processedReliableEventOrder.pop_front();
    }
    return true;
}

} // namespace

void mpAdoptReliableSession(MultiplayerContext& ctx, uint32_t eventSessionId)
{
    if (eventSessionId == 0 || eventSessionId == ctx.reliableEventSessionId)
        return;
    const uint32_t previous = ctx.reliableEventSessionId;
    ctx.reliableEventSessionId = eventSessionId;
    ctx.processedReliableEventIds.clear();
    ctx.processedReliableEventOrder.clear();
    ctx.lastReportedSessionMismatch = 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "client.session.adopted", std::to_string(ctx.localPlayerId),
        "adopted the server reliable-event session for an authoritative packet",
        ctx.tick,
        nlohmann::json{{"previous_session", previous},
                       {"adopted_session", eventSessionId}});
}

bool mpClientSmokeBlocksSegment(const glm::vec3& from, const glm::vec3& to)
{
    const glm::vec3 segment = to - from;
    const float segmentLengthSq = glm::dot(segment, segment);
    for (const ClientSmokeVolume& smoke : gSmokeVolumes) {
        if (smoke.remainingTicks <= 0 || smoke.radius <= 0.0f)
            continue;
        const float t = segmentLengthSq > 1.0e-8f
            ? std::clamp(glm::dot(smoke.position - from, segment) /
                         segmentLengthSq, 0.0f, 1.0f)
            : 0.0f;
        const glm::vec3 closest = from + segment * t;
        const glm::vec3 offset = closest - smoke.position;
        if (glm::dot(offset, offset) <= smoke.radius * smoke.radius)
            return true;
    }
    return false;
}

bool mpAcceptReliableEventOnce(MultiplayerContext& ctx, uint32_t eventId, uint32_t eventSessionId)
{
    return acceptReliableEventOnce(ctx, eventId, eventSessionId);
}

uint32_t mpPredictProjectileAttack(
    MultiplayerContext& ctx,
    uint32_t requestId,
    uint16_t weaponDefNetworkId,
    const glm::vec3& origin,
    const glm::vec3& direction)
{
    if (!ctx.active || !ctx.localPlayerId || requestId == 0 ||
        !finiteVec(origin) || !finiteVec(direction) ||
        glm::length(direction) <= 0.001f)
        return 0;

    const std::string* weaponId = weaponIdForDefNetworkId(weaponDefNetworkId);
    if (!weaponId)
        return 0;
    const WeaponDefinition* def = WeaponRegistry::instance().get(*weaponId);
    if (!def || def->executionType != WeaponExecutionType::Projectile)
        return 0;
    // A shotgun volley is created authoritatively as a set of independently
    // simulated pellets. Do not create one local provisional projectile that
    // could be mistaken for the complete volley; the server sends its pellet
    // spawns back to the shooter for the same render path as other clients.
    if (def->pelletCount > 1)
        return 0;
    const uint8_t networkWeapon = networkWeaponTypeForDefinition(*def);
    if (!networkWeaponTypeIsProjectile(networkWeapon))
        return 0;

    const uint32_t provisionalId = provisionalProjectileId(requestId);
    if (provisionalId == 0)
        return 0;

    const glm::vec3 dir = glm::normalize(direction);
    const float speed = def->projectileSpeed > 0.0f ? def->projectileSpeed : 40.0f;
    const float upBias = cp(def, "upBias", 4.0f);
    NetworkProjectile projectile;
    projectile.projectileId = provisionalId;
    projectile.ownerPlayerId = ctx.localPlayerId;
    projectile.fireSerial = requestId;
    projectile.weaponType = networkWeapon;
    projectile.weaponDefNetworkId = weaponDefNetworkId;
    projectile.position = origin;
    projectile.previousPosition = origin;
    projectile.velocity = dir * speed + glm::vec3(0.0f, 0.0f, upBias);
    projectile.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    projectile.angularVelocity = glm::vec3(0.0f);
    projectile.lifetime = weaponGrenadeTimingConfigured(*def)
        ? weaponGrenadeFuseSeconds(*def)
        : cp(def, "fuseTime", def->projectileLifetime > 0.0f ? def->projectileLifetime : 5.0f);
    projectile.radius = def->projectileRadius > 0.0f ? def->projectileRadius : 0.3f;
    projectile.predicted = true;
    projectile.exploded = false;
    configureNetworkProjectile(projectile, def);
    if (networkWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
    {
        glm::vec3 forward = glm::length(dir) > 0.0001f ? dir : glm::vec3(1.0f, 0.0f, 0.0f);
        glm::vec3 refUp = std::fabs(forward.z) < 0.99f
            ? glm::vec3(0.0f, 0.0f, 1.0f)
            : glm::vec3(1.0f, 0.0f, 0.0f);
        glm::vec3 right = glm::normalize(glm::cross(forward, refUp));
        projectile.angularVelocity = right * cp(def, "angSpeed", 6.0f);
    }

    projectile.renderPosition = projectile.position;
    projectile.renderVelocity = projectile.velocity;
    projectile.renderRotation = projectile.rotation;
    projectile.renderAngularVelocity = projectile.angularVelocity;
    projectile.prevStatePos = projectile.position;
    projectile.prevStateVel = projectile.velocity;
    projectile.prevStateRot = projectile.rotation;
    projectile.targetStatePos = projectile.position;
    projectile.targetStateVel = projectile.velocity;
    projectile.targetStateRot = projectile.rotation;

    // Set hasTargetState so the interpolation block runs every frame for
    // predicted projectiles. Without this, renderPosition never updates from
    // position and the rocket visually sticks at its spawn point.
    projectile.hasTargetState = true;
    projectile.prevStateTick = ctx.latestServerTick;
    projectile.targetStateTick = ctx.latestServerTick;
    projectile.renderTick = (double)ctx.latestServerTick;

    ctx.networkProjectiles[provisionalId] = projectile;
    ctx.predictedProjectileIds.insert(provisionalId);

    // The local multiplayer fire path is predicted here instead of entering
    // WeaponRocketLauncher::fire().  Record the same one-shot replay event at
    // this boundary so export has a projectile to simulate and render.  The
    // authoritative spawn is correlated by requestId and must not record a
    // second event when this prediction exists.
    if (networkWeapon == NETWORK_WEAPON_ROCKET_LAUNCHER)
    {
        ReplayEffectEvent replayProjectile;
        replayProjectile.type = "projectile_spawn";
        replayProjectile.position = projectile.position;
        replayProjectile.velocity = projectile.velocity;
        replayProjectile.lifetime = projectile.lifetime;
        replayProjectile.assetId = weaponIdForDefNetworkId(weaponDefNetworkId)
            ? *weaponIdForDefNetworkId(weaponDefNetworkId) : "rocket_launcher";
        replayProjectile.sourceActorId = std::to_string(ctx.localPlayerId);
        captureReplayEffect(replayProjectile);
        Debug::log(Debug::Category::Replay,
            "[REPLAY ROCKET RECORD] source=local-prediction fireSerial=%u "
            "ownerId=%u spawn=(%.2f %.2f %.2f) velocity=(%.2f %.2f %.2f)\n",
            requestId, ctx.localPlayerId,
            projectile.position.x, projectile.position.y, projectile.position.z,
            projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);
    }

    printf("[PROJECTILE CLIENT PREDICT] requestId=%u provisionalId=%u weapon=%s "
           "pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f)\n",
           requestId, provisionalId, networkWeaponTypeName(networkWeapon),
           projectile.position.x, projectile.position.y, projectile.position.z,
           projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);
    return provisionalId;
}

void mpCancelPredictedProjectileAttack(MultiplayerContext& ctx,
                                       uint32_t requestId)
{
    removePredictedProjectileForRequest(ctx, requestId);
}

void mpProcessProjectileSpawnEventPacket(MultiplayerContext& ctx, const ProjectileSpawnEventPacket* event)
{
    if (ctx.projectileTerminals.has(event->projectileId))
    {
        printf("[PROJECTILE CLIENT SPAWN] projectileId=%u weapon=%s accepted=0 reason=already-terminated\n",
               event->projectileId, networkWeaponTypeName(event->weapon));
        return;
    }

    if (event->fireSerial != 0)
    {
        ctx.pendingFireRequests.erase(event->fireSerial);
        auto pendingAttack = ctx.pendingAttackRequests.find(event->fireSerial);
        if (pendingAttack != ctx.pendingAttackRequests.end())
            ctx.pendingAttackRequests.erase(pendingAttack);
    }

    const bool localOwner = event->ownerPlayerId == ctx.localPlayerId;
    bool adoptedPrediction = adoptPredictedProjectile(ctx, event->fireSerial, event->projectileId);
    // If the authoritative projectile already exists for the local owner with a
    // matching fireSerial (adopted earlier via the reliable AttackResult), don't
    // reset its pose — the spawn broadcast just arrived late.
    bool ownAlreadyExists = localOwner && !adoptedPrediction;
    if (ownAlreadyExists)
    {
        auto ex = ctx.networkProjectiles.find(event->projectileId);
        ownAlreadyExists = ex != ctx.networkProjectiles.end() &&
            ex->second.ownerPlayerId == ctx.localPlayerId &&
            ex->second.fireSerial == event->fireSerial;
    }
    const bool preserveSim = adoptedPrediction || ownAlreadyExists;
    NetworkProjectile& projectile = ctx.networkProjectiles[event->projectileId];

    projectile.projectileId = event->projectileId;
    projectile.ownerPlayerId = event->ownerPlayerId;
    projectile.fireSerial = event->fireSerial;
    projectile.weaponType = event->weapon;
    projectile.weaponDefNetworkId = event->weaponDefNetworkId;
    const glm::vec3 serverPosition(event->posX, event->posY, event->posZ);
    const glm::vec3 serverVelocity(event->velX, event->velY, event->velZ);
    if (!preserveSim)
        projectile.position = serverPosition;
    projectile.previousPosition = projectile.position;
    if (!preserveSim)
    {
        projectile.velocity = serverVelocity;
        projectile.rotation = glm::quat(event->rotW, event->rotX, event->rotY, event->rotZ);
        projectile.angularVelocity = {event->angVelX, event->angVelY, event->angVelZ};
    }
    projectile.age = preserveSim ? projectile.age : 0.0f;
    projectile.lifetime = event->lifetime;
    projectile.radius = event->radius;
    projectile.predicted = localOwner && preserveSim;
    projectile.exploded = false;

    // Corpse feedback is visual-only. Server-authoritative bullets may arrive
    // already terminated in the same packet batch as their spawn, so sweep the
    // first segment now, before the terminal event can remove the projectile.
    {
        constexpr int kSpawnCorpseSweepSteps = 12;
        const glm::vec3 segmentEnd = serverPosition + serverVelocity * 0.03f;
        for (int sweep = 1; sweep <= kSpawnCorpseSweepSteps && !projectile.exploded; ++sweep)
        {
            const glm::vec3 point = glm::mix(serverPosition, segmentEnd,
                (float)sweep / (float)kSpawnCorpseSweepSteps);
            std::string corpseId;
            int corpsePart = -1;
            glm::vec3 corpsePoint(0.0f);
            if (!RagdollModeSystem::instance().queryCorpseHitPart(
                    point, projectile.radius + 0.35f, corpseId,
                    corpsePart, corpsePoint))
                continue;
            const glm::vec3 corpseDir = glm::length(serverVelocity) > 0.001f
                ? glm::normalize(serverVelocity) : glm::vec3(0, 0, 1);
            RagdollModeSystem::instance().applyCorpseHit(
                corpseId, corpsePart, 65, corpsePoint, corpseDir,
                30.0f, "projectile");
            projectile.exploded = true;
        }
    }

    configureNetworkProjectile(projectile, projectileDefinition(event->weaponDefNetworkId, event->weapon));
    const std::string* projectileWeaponId =
        weaponIdForDefNetworkId(event->weaponDefNetworkId);
    if (projectileWeaponId && *projectileWeaponId == "deathball") {
        const ProjectileVisualConfig visual = projectileVisualConfigForWeapon("deathball");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "deathball.client_spawn", std::to_string(projectile.projectileId),
            "deathball projectile radius received and visual radius resolved", event->spawnTick,
            {{"projectile", projectile.projectileId},
             {"radius_m", projectile.radius},
             {"visual_radius_m", visual.radius},
             {"owner", projectile.ownerPlayerId},
             {"predicted", projectile.predicted}});
    }
    if (projectile.predicted)
        ctx.predictedProjectileIds.insert(event->projectileId);

    // Initialize render state directly from spawn (first state = immediate render)
    projectile.renderPosition = projectile.position;
    projectile.renderVelocity = projectile.velocity;
    projectile.renderRotation = projectile.rotation;
    projectile.renderAngularVelocity = projectile.angularVelocity;

    // Interpolation state. When adopting a client-predicted projectile, NEVER
    // yank the visual back to the server's (RTT-old) spawn state — continue
    // from the predicted current position so the grenade/rocket never
    // rubber-bands backward. The server's state events reconcile forward.
    if (preserveSim)
    {
        // Use latestServerTick - 1 as the "previous" state so there is a
        // valid interpolation range on the first frame. The predicted position
        // is the "previous" (spawn) state; the next server state event will
        // provide the true target.
        projectile.prevStateTick = ctx.latestServerTick - 1;
        projectile.targetStateTick = ctx.latestServerTick;
        projectile.prevStatePos = projectile.position;
        projectile.prevStateVel = projectile.velocity;
        projectile.prevStateRot = projectile.rotation;
        projectile.targetStatePos = projectile.position;
        projectile.targetStateVel = projectile.velocity;
        projectile.targetStateRot = projectile.rotation;
        projectile.renderTick = (double)(ctx.latestServerTick - 1);
    }
    else
    {
        // Non-predicted: use spawnTick - 1 as previous so the first frame
        // has a valid tick range for time-based interpolation.
        projectile.prevStateTick = event->spawnTick > 0 ? event->spawnTick - 1 : 0;
        projectile.prevStatePos = projectile.position;
        projectile.prevStateVel = projectile.velocity;
        projectile.prevStateRot = projectile.rotation;
        projectile.targetStateTick = event->spawnTick;
        projectile.targetStatePos = serverPosition;
        projectile.targetStateVel = serverVelocity;
        projectile.targetStateRot = glm::quat(event->rotW, event->rotX, event->rotY, event->rotZ);
        projectile.renderTick = (double)(event->spawnTick > 0 ? event->spawnTick - 1 : 0);
    }
    projectile.hasTargetState = true;

    // Muzzle flash on fire for remote shooters (owner already has the
    // instant client-side muzzle flash from local prediction).
    const bool recordLocalFallback = localOwner && !adoptedPrediction && !ownAlreadyExists;
    if (!localOwner || recordLocalFallback) {
        EffectPartSystem::instance().spawnMuzzleFlash(serverPosition, "", 1.0f, networkWeaponTypeName(event->weapon));

        ReplayEffectEvent replayProjectile;
        replayProjectile.type = "projectile_spawn";
        replayProjectile.position = serverPosition;
        replayProjectile.velocity = serverVelocity;
        replayProjectile.lifetime = event->lifetime;
        replayProjectile.assetId = networkWeaponTypeName(event->weapon);
        replayProjectile.sourceActorId = std::to_string(event->ownerPlayerId);
        captureReplayEffect(replayProjectile);
        Debug::log(Debug::Category::Replay,
            "[REPLAY ROCKET RECORD] source=%s fireSerial=%u ownerId=%u "
            "spawn=(%.2f %.2f %.2f)\n",
            localOwner ? "authoritative-fallback" : "remote-authority",
            event->fireSerial, event->ownerPlayerId,
            serverPosition.x, serverPosition.y, serverPosition.z);
    }

    // ── Correlation promotion: provisional fireSerial now has authoritative projectileId ──
    {
        bool pendingMatched = (event->fireSerial != 0) &&
            (ctx.pendingFireRequests.find(event->fireSerial) == ctx.pendingFireRequests.end());
        std::string provCorr = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
            + "_F" + std::to_string(projectile.fireSerial) + "_J0";
        std::string authCorr = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
            + "_F" + std::to_string(projectile.fireSerial) + "_J" + std::to_string(projectile.projectileId);

        logGrenadeEvent(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important,
            "GRENADE_CORRELATION_PROMOTE",
            authCorr,
            "promote",
            "ownerId=%u fireSerial=%u authoritativeId=%u provisionalCorr=%s pendingMatched=%d "
            "predicted=%d provObjectExists=%d "
            "spawnPos=(%.6f,%.6f,%.6f) spawnVel=(%.6f,%.6f,%.6f)",
            projectile.ownerPlayerId, projectile.fireSerial, projectile.projectileId,
            provCorr.c_str(), (int)pendingMatched,
            (int)projectile.predicted, (int)adoptedPrediction,
            event->posX, event->posY, event->posZ,
            event->velX, event->velY, event->velZ);
    }

    logGrenadeEvent(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important,
        "GRENADE_CLIENT_SPAWN",
        "GRENADE_P" + std::to_string(projectile.ownerPlayerId) + "_F" + std::to_string(projectile.fireSerial) + "_J" + std::to_string(projectile.projectileId),
        "authoritative",
        "projectileId=%u ownerId=%u fireSerial=%u weapon=%s predicted=%d isLocal=%d "
        "pos=(%.6f,%.6f,%.6f) vel=(%.6f,%.6f,%.6f) angVel=(%.6f,%.6f,%.6f) "
        "radius=%.6f lifetime=%.6f spawnTick=%u",
        projectile.projectileId, projectile.ownerPlayerId, projectile.fireSerial,
        networkWeaponTypeName(projectile.weaponType),
        (int)projectile.predicted,
        (int)(projectile.ownerPlayerId == ctx.localPlayerId),
        projectile.position.x, projectile.position.y, projectile.position.z,
        projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
        projectile.angularVelocity.x, projectile.angularVelocity.y, projectile.angularVelocity.z,
        projectile.radius, projectile.lifetime, event->spawnTick);

    if (const WeaponDefinition* grenade =
            projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
        grenade && grenade->grenadeEffect.enabled) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
            "grenade.spawn", std::to_string(projectile.projectileId),
            "client adopted authoritative throwable projectile", event->spawnTick,
            {{"projectile_id", projectile.projectileId}, {"weapon_id", grenade->id},
             {"position", {projectile.position.x, projectile.position.y, projectile.position.z}},
             {"velocity", {projectile.velocity.x, projectile.velocity.y, projectile.velocity.z}},
             {"speed_mps", glm::length(projectile.velocity)},
             {"collision_shape", "sphere"}, {"collision_radius_m", projectile.radius},
             {"fuse_ticks", grenade->grenadeEffect.fuseTicks},
             {"predicted_projectile_adopted", adoptedPrediction}});
    }

    printf("[PROJECTILE CLIENT SPAWN] projectileId=%u ownerPlayerId=%u "
           "weapon=%s position=(%.2f,%.2f,%.2f) velocity=(%.2f,%.2f,%.2f) "
           "spawnTick=%u\n",
           projectile.projectileId, projectile.ownerPlayerId,
           networkWeaponTypeName(projectile.weaponType),
           projectile.position.x, projectile.position.y, projectile.position.z,
           projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
           event->spawnTick);
}

void mpProcessProjectileStateEventPacket(MultiplayerContext& ctx, const ProjectileStateEventPacket* event)
{
    if (ctx.projectileTerminals.has(event->projectileId))
    {
        DBG(Network, "projectileId=%u serverTick=%u accepted=0 reason=already-terminated",
            event->projectileId, event->header.tick);
        return;
    }

    auto it = ctx.networkProjectiles.find(event->projectileId);
    if (it == ctx.networkProjectiles.end())
    {
        // Lost spawn event — recover from state update. For the local owner's
        // own projectile this state event can beat both the AttackResult and the
        // spawn broadcast: adopt the predicted projectile (rename provisional →
        // authoritative) so we NEVER render a second one. Remote projectiles (or
        // an owner with no prediction) fall through to a fresh create.
        if (event->ownerPlayerId == ctx.localPlayerId &&
            adoptPredictedProjectile(ctx, event->fireSerial, event->projectileId))
        {
            it = ctx.networkProjectiles.find(event->projectileId);
            if (it != ctx.networkProjectiles.end())
            {
                NetworkProjectile& adopted = it->second;
                // Use tick - 1 as previous so there is a valid interpolation range
                adopted.prevStateTick = event->header.tick > 0 ? event->header.tick - 1 : 0;
                adopted.targetStateTick = event->header.tick;
                adopted.prevStatePos = adopted.targetStatePos = adopted.position;
                adopted.prevStateVel = adopted.targetStateVel = adopted.velocity;
                adopted.prevStateRot = adopted.targetStateRot = adopted.rotation;
                adopted.renderTick = (double)(event->header.tick > 0 ? event->header.tick - 1 : 0);
                adopted.latestAcceptedTick = 0; // accept this first server tick below
                adopted.lastTargetReceivedMs = nowMs();
            }
        }
    }
    if (it == ctx.networkProjectiles.end())
    {
        NetworkProjectile& projectile = ctx.networkProjectiles[event->projectileId];
        projectile.projectileId = event->projectileId;
        projectile.ownerPlayerId = 0;
        projectile.weaponType = event->weapon;
        projectile.weaponDefNetworkId = event->weaponDefNetworkId;
        projectile.position = {event->posX, event->posY, event->posZ};
        projectile.previousPosition = projectile.position;
        projectile.velocity = {event->velX, event->velY, event->velZ};
        projectile.rotation = glm::quat(event->rotW, event->rotX, event->rotY, event->rotZ);
        projectile.angularVelocity = {event->angVelX, event->angVelY, event->angVelZ};
        projectile.age = event->age;
        projectile.lifetime = 0.0f;
        projectile.radius = 0.0f;
        projectile.predicted = false;
        projectile.exploded = false;
        configureNetworkProjectile(projectile, projectileDefinition(event->weaponDefNetworkId, event->weapon));
        if (projectile.lifetime <= 0.0f)
            projectile.lifetime = 5.0f;
        if (event->age > projectile.lifetime + 1.0f) {
            ctx.networkProjectiles.erase(event->projectileId);
            return;
        }
        // Initialize render state for recovery
        projectile.renderPosition = projectile.position;
        projectile.renderVelocity = projectile.velocity;
        projectile.renderRotation = projectile.rotation;
        projectile.prevStateTick = event->header.tick > 0 ? event->header.tick - 1 : 0;
        projectile.prevStatePos = projectile.position;
        projectile.prevStateVel = projectile.velocity;
        projectile.prevStateRot = projectile.rotation;
        projectile.targetStateTick = event->header.tick;
        projectile.targetStatePos = projectile.position;
        projectile.targetStateVel = projectile.velocity;
        projectile.targetStateRot = projectile.rotation;
        projectile.renderTick = (double)(event->header.tick > 0 ? event->header.tick - 1 : 0);
        projectile.latestAcceptedTick = event->header.tick;
        projectile.lastTargetReceivedMs = nowMs();
        projectile.hasTargetState = true;
        printf("[PROJECTILE STATE RECOVER] projectileId=%u weapon=%s "
               "position=(%.2f,%.2f,%.2f) age=%.2f\n",
               event->projectileId, networkWeaponTypeName(event->weapon),
               event->posX, event->posY, event->posZ, event->age);
        return;
    }
    NetworkProjectile& projectile = it->second;

    // ── Stale state rejection ──────────────────────────────────────
    // Reject states older than our latest accepted state.
    const uint32_t newTick = event->header.tick;
    if (newTick <= projectile.latestAcceptedTick)
    {
        DBG(Network, "projectileId=%u serverTick=%u latestAcceptedTick=%u "
            "accepted=0 reason=stale-or-duplicate",
            event->projectileId, newTick, projectile.latestAcceptedTick);
        return;
    }

    // ── Move current target to previous, set new target ────────────
    projectile.prevStateTick = projectile.targetStateTick;
    projectile.prevStatePos = projectile.targetStatePos;
    projectile.prevStateVel = projectile.targetStateVel;
    projectile.prevStateRot = projectile.targetStateRot;

    projectile.targetStateTick = newTick;
    projectile.targetStatePos = {event->posX, event->posY, event->posZ};
    projectile.targetStateVel = {event->velX, event->velY, event->velZ};
    projectile.targetStateRot = glm::quat(event->rotW, event->rotX, event->rotY, event->rotZ);

    projectile.angularVelocity = {event->angVelX, event->angVelY, event->angVelZ};
    projectile.age = event->age;
    logGrenadeEvent(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose,
        "GRENADE_CLIENT_STATE",
        "GRENADE_P" + std::to_string(projectile.ownerPlayerId) + "_F" + std::to_string(projectile.fireSerial) + "_J" + std::to_string(projectile.projectileId),
        "correction-target",
        "predicted=%d overwrite=0 tick=%u age=%.6f serverPos=(%.6f,%.6f,%.6f) serverVel=(%.6f,%.6f,%.6f) "
        "localPos=(%.6f,%.6f,%.6f) localVel=(%.6f,%.6f,%.6f) posErr=%.6f velErr=%.6f",
        (int)projectile.predicted, newTick, event->age,
        event->posX, event->posY, event->posZ,
        event->velX, event->velY, event->velZ,
        projectile.position.x, projectile.position.y, projectile.position.z,
        projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
        glm::length(glm::vec3(event->posX, event->posY, event->posZ) - projectile.position),
        glm::length(glm::vec3(event->velX, event->velY, event->velZ) - projectile.velocity));

    projectile.latestAcceptedTick = newTick;
    projectile.lastTargetReceivedMs = nowMs();
    projectile.hasTargetState = true;

    DBG(Network, "projectileId=%u serverTick=%u latestAcceptedTick=%u accepted=1 "
        "pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f) age=%.2f",
        event->projectileId, newTick, projectile.latestAcceptedTick,
        event->posX, event->posY, event->posZ,
        event->velX, event->velY, event->velZ, event->age);
}

void mpProcessProjectileExplodeEventPacket(MultiplayerContext& ctx, const ProjectileExplodeEventPacket* event)
{
    if (!acceptReliableEventOnce(ctx, event->eventId, event->eventSessionId))
    {
        printf("[PROJECTILE CLIENT TERMINAL] eventId=%u projectileId=%u weapon=%s terminal=explode accepted=0 reason=duplicate-event\n",
               event->eventId, event->projectileId, networkWeaponTypeName(event->weapon));
        return;
    }

    if (!ctx.projectileTerminals.record(event->projectileId))
    {
        printf("[PROJECTILE CLIENT TERMINAL] projectileId=%u weapon=%s terminal=explode accepted=0 reason=duplicate\n",
               event->projectileId, networkWeaponTypeName(event->weapon));
        return;
    }

    const glm::vec3 position(event->posX, event->posY, event->posZ);
    const glm::vec3 surfaceNormal(event->normalX, event->normalY, event->normalZ);
    const std::string* dynamicWeaponId = weaponIdForDefNetworkId(event->weaponDefNetworkId);
    const std::string weaponName = dynamicWeaponId
        ? *dynamicWeaponId : networkWeaponTypeName(event->weapon);
    if (const GrenadeDefinition* grenade = GrenadeRegistry::instance().get(weaponName)) {
        if (grenade->areaKind == AreaEffectKind::Smoke) {
            gSmokeVolumes.push_back({position, grenade->radius,
                grenade->durationTicks, grenade->durationTicks, 0.0f});
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.smoke.spawn", std::to_string(event->projectileId),
                "terminal", event->header.tick,
                {{"radius_m", grenade->radius},
                 {"diameter_m", grenade->radius * 2.0f},
                 {"duration_ticks", grenade->durationTicks},
                 {"duration_s", grenade->durationSeconds()}});
        } else if (grenade->areaKind == AreaEffectKind::Fire) {
            gFireVolumes.push_back({position, grenade->radius, grenade->height,
                grenade->durationTicks, grenade->durationTicks, 0.0f});
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.fire.spawn", std::to_string(event->projectileId),
                "terminal", event->header.tick,
                {{"radius_m", grenade->radius},
                 {"diameter_m", grenade->radius * 2.0f},
                 {"height_m", grenade->height},
                 {"duration_ticks", grenade->durationTicks},
                 {"duration_s", grenade->durationSeconds()},
                 {"damage_per_tick", grenade->damagePerTick},
                 {"interval_ticks", grenade->damageIntervalTicks},
                 {"damage_all_actors", !grenade->damagesEnemiesOnly}});
        } else if (grenade->areaKind == AreaEffectKind::DarkBang && mimita::game::playerPtr() && mimita::game::cameraPtr()) {
            const float distance = glm::length(position - mimita::game::cameraPtr()->pos);
            if (distance <= grenade->maxEffectDistance) {
                const glm::vec3 toGrenade = distance > 0.001f
                    ? glm::normalize(position - mimita::game::cameraPtr()->pos) : mimita::game::cameraPtr()->front;
                const float looking = glm::dot(glm::normalize(mimita::game::cameraPtr()->front), toGrenade);
                const float lookFactor = looking >= 0.8f ? 1.0f : grenade->notLookingMultiplier;
                const float lineOfSightFactor = grenadeLineOfSight(mimita::game::cameraPtr()->pos, position)
                    ? 1.0f : grenade->noLineOfSightMultiplier;
                const float distanceFactor = distance <= grenade->directEffectDistance
                    ? 1.0f
                    : glm::mix(1.0f, 0.5f, std::clamp(
                        (distance - grenade->directEffectDistance) /
                        std::max(0.001f, grenade->maxEffectDistance - grenade->directEffectDistance),
                        0.0f, 1.0f));
                // Inside the configured effect radius with line of sight, the
                // screen is fully black. Outside it, exposure falls off.
                const bool insideEffect = distance <= grenade->radius &&
                    lineOfSightFactor >= 0.5f;
                const float exposure = insideEffect ? 1.0f
                    : lookFactor * distanceFactor * lineOfSightFactor;
                mimita::game::playerPtr()->darkbangIntensity = std::max(
                    mimita::game::playerPtr()->darkbangIntensity, exposure);
                mimita::game::playerPtr()->darkbangTimer = std::max(
                    mimita::game::playerPtr()->darkbangTimer, grenade->durationSeconds() * exposure);
                if (!grenade->audioOnApply.empty()) {
                    const float previousDuck = getGlobalDuck();
                    setGlobalDuck(1.0f);
                    playSound(grenade->audioOnApply, 0.8f);
                    setGlobalDuck(previousDuck);
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                    "grenade.darkbang.exposure", std::to_string(event->projectileId),
                    "terminal", event->header.tick,
                    {{"distance_m", distance},
                     {"exposure", exposure},
                     {"look_factor", lookFactor},
                     {"line_of_sight_factor", lineOfSightFactor},
                     {"duration_ticks", grenade->durationTicks},
                     {"duration_s", grenade->durationSeconds()},
                     {"visual_ticks", grenade->visualTicks},
                     {"visual_radius_m", grenade->visualRadius},
                     {"camera_overlay", grenade->cameraOverlay},
                     {"gui_alpha", exposure},
                     {"audio_duck", 1.0f - 0.85f * std::clamp(exposure, 0.0f, 1.0f)}});
            }
        }
        // Short-lived radius indicator for grenades whose area volume is not
        // itself the visual (frag red blast, darkbang black effect radius).
        if (grenade->visualTicks > 0 && grenade->visualRadius > 0.0f) {
            EffectPart sphere;
            sphere.position = position;
            sphere.maxLifetime = static_cast<float>(grenade->visualTicks) / 60.0f;
            sphere.scale = grenade->visualRadius;
            sphere.endScale = grenade->visualRadius;
            sphere.color = glm::vec3(grenade->visualColorR,
                                     grenade->visualColorG,
                                     grenade->visualColorB);
            sphere.alpha = grenade->visualAlphaStart;
            sphere.endAlpha = grenade->visualAlphaEnd;
            sphere.useEndAlpha = true;
            sphere.cameraOverlayWorld = grenade->cameraOverlay == "world" ||
                grenade->cameraOverlay == "world_hud";
            sphere.cameraOverlayHud = grenade->cameraOverlay == "world_hud";
            sphere.billboardText = false;
            sphere.replayType = grenade->id + "_radius_indicator";
            EffectPartSystem::instance().spawn(sphere);
            const char* visualEvent =
                grenade->areaKind == AreaEffectKind::DarkBang
                    ? "grenade.darkbang.visual"
                    : "grenade.frag.blast.visual";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                visualEvent, std::to_string(event->projectileId),
                "radius_indicator", event->header.tick,
                {{"kind", grenade->id},
                 {"radius_m", grenade->visualRadius},
                 {"alpha_start", grenade->visualAlphaStart},
                 {"alpha_end", grenade->visualAlphaEnd},
                 {"visual_ticks", grenade->visualTicks},
                 {"camera_overlay", grenade->cameraOverlay}});
        }
    }
    bool removedVisual = ctx.networkProjectiles.erase(event->projectileId) > 0;
    const bool wasPredicted = ctx.predictedProjectileIds.erase(event->projectileId) > 0;
    // Safety net for the shooter's own projectile when it was never adopted (e.g.
    // the AttackResult was lost under a blackout): it still sits under the
    // provisional ID, so remove it here too — no ghost rocket after the terminal.
    const uint32_t provisionalId = provisionalProjectileId(event->fireSerial);
    if (provisionalId != 0 && provisionalId != event->projectileId)
    {
        removedVisual |= ctx.networkProjectiles.erase(provisionalId) > 0;
        ctx.predictedProjectileIds.erase(provisionalId);
    }
    bool removedLegacy = false;
    if (mimita::game::weaponsPtr())
    {
        removedLegacy = mimita::game::weaponsPtr()->removeAuthoritativeRocket(event->projectileId);
        if (!removedLegacy)
            removedLegacy = mimita::game::weaponsPtr()->removeLocalRocketByFireSerial(event->fireSerial);
    }

    // ── Terminal visuals: explosions reconcile; rifle bullets use a plain
    // impact sphere and never report an explosion-position disagreement. ──
    // The local owner predicts the explosion instantly. The server confirm either
    // agrees (let the predicted effect play out — no redraw) or disagrees (show a
    // disagreement marker + the corrected explosion). Other clients always render
    // the server-confirmed explosion.
    constexpr float kExplosionAgreeDistance = 3.0f;
    std::string attacker = "player_" + std::to_string(event->ownerPlayerId);
    {
        auto pi = ctx.playerRegistry.find(event->ownerPlayerId);
        if (pi != ctx.playerRegistry.end())
            attacker = pi->second.name;
    }
    const auto predIt = ctx.predictedExplosions.find(event->fireSerial);
    const bool directBullet = event->weapon == NETWORK_WEAPON_PROJECTILE_RIFLE;
    if (directBullet)
    {
        if (predIt != ctx.predictedExplosions.end())
            ctx.predictedExplosions.erase(predIt);
        else
            spawnExplosionFx(position, weaponName, attacker, 1.0f, true, surfaceNormal,
                             1.0f, nullptr, nullptr, event->reserved[0] != 0);
    }
    else if (predIt != ctx.predictedExplosions.end())
    {
        const glm::vec3 predictedPos = predIt->second;
        ctx.predictedExplosions.erase(predIt);
        if (glm::length(predictedPos - position) <= kExplosionAgreeDistance)
        {
            printf("[EXPLOSION RECONCILE] fireSerial=%u agree predicted=(%.2f,%.2f,%.2f) "
                   "server=(%.2f,%.2f,%.2f)\n",
                   event->fireSerial, predictedPos.x, predictedPos.y, predictedPos.z,
                   position.x, position.y, position.z);
        }
        else
        {
            printf("[EXPLOSION RECONCILE] fireSerial=%u disagree predicted=(%.2f,%.2f,%.2f) "
                   "server=(%.2f,%.2f,%.2f) dist=%.2f\n",
                   event->fireSerial, predictedPos.x, predictedPos.y, predictedPos.z,
                   position.x, position.y, position.z,
                   glm::length(predictedPos - position));
            DisagreementEvent de;
            de.timeMs = nowMs();
            de.reason = DISAGREEMENT_POSITION_CORRECTION;
            de.sourcePlayerId = event->ownerPlayerId;
            de.position = predictedPos;
            de.correction = position - predictedPos;
            de.description = "explosion position mismatch";
            spawnDisagreementEffect(de);
            spawnExplosionFx(position, weaponName, attacker, 1.0f, true, surfaceNormal,
                             1.0f, nullptr, nullptr, event->reserved[0] != 0);
        }
    }
    else
    {
        spawnExplosionFx(position, weaponName, attacker, 1.0f, true, surfaceNormal,
                         1.0f, nullptr, nullptr, event->reserved[0] != 0);
    }

    for (uint8_t i = 0; i < event->victimCount && i < MAX_PROJECTILE_DAMAGE_RESULTS; ++i)
    {
        const ProjectileDamageResultPacket& victim = event->victims[i];
        if (victim.victimPlayerId == ctx.localPlayerId)
        {
            // The local owner already applied this self-knockback via client
            // explosion prediction — the authoritative event supersedes it, so
            // skip the pendingKnockback add rather than pushing the shooter twice.
            const auto selfKb = ctx.predictedSelfKnockbacks.find(event->fireSerial);
            if (selfKb != ctx.predictedSelfKnockbacks.end())
            {
                ctx.predictedSelfKnockbacks.erase(selfKb);
                printf("[NET KNOCKBACK APPLY] projectileId=%u victim=local "
                       "impulse=(%.2f,%.2f,%.2f) source=%s accepted=predicted-supersede\n",
                       event->projectileId,
                       victim.knockX, victim.knockY, victim.knockZ,
                       weaponName.c_str());
            }
            else
            {
                ctx.pendingKnockbacks.push_back({
                    glm::vec3(victim.knockX, victim.knockY, victim.knockZ),
                    victim.targetSpawnGeneration, 0, weaponName});
                printf("[NET KNOCKBACK APPLY] projectileId=%u victim=local "
                       "impulse=(%.2f,%.2f,%.2f) source=%s\n",
                       event->projectileId,
                       victim.knockX, victim.knockY, victim.knockZ,
                       weaponName.c_str());
            }
        }
        else
        {
            auto remote = ctx.remotePlayers.find(victim.victimPlayerId);
            if (remote != ctx.remotePlayers.end())
            {
                remote->second.externalImpulse += glm::vec3(
                    victim.knockX, victim.knockY, victim.knockZ);
            }
        }
        printf("[NET PROJECTILE DAMAGE RECV] projectileId=%u victimPlayerId=%u "
               "damage=%d healthAfter=%d killed=%d\n",
               event->projectileId, victim.victimPlayerId,
               victim.damage, victim.healthAfter, (int)victim.killed);
    }

    // Server did not knock the local player back for this fireSerial — drop any
    // phantom predicted self-knockback so it never lingers.
    ctx.predictedSelfKnockbacks.erase(event->fireSerial);

    printf("[PROJECTILE CLIENT EXPLODE] projectileId=%u weapon=%s "
           "position=(%.2f,%.2f,%.2f) serverTick=%u removedVisual=%d removedLegacy=%d predicted=%d\n",
           event->projectileId, weaponName.c_str(),
           position.x, position.y, position.z, event->header.tick,
           (int)removedVisual, (int)removedLegacy, (int)wasPredicted);
}

// ── Client-local "server disagree: hit rejected" detection ────────────
// Spawns a world effect at the position where the client's local trace claimed
// a hit, when the server's authoritative trace disagreed (shot rejected, a
// different target, or a miss that never produced a confirmation).
static void spawnHitClaimDisagreement(MultiplayerContext& ctx,
                                      const MultiplayerContext::PendingHitClaim& claim,
                                      const char* description)
{
    ++ctx.rejectedHits;
    const bool npcClaim =
        claim.claimedTargetId != 0 &&
        ctx.remoteNpcs.find(claim.claimedTargetId) != ctx.remoteNpcs.end();
    mpRollbackPredictedDamage(ctx, claim.claimedTargetId, npcClaim, description);
    if (!NetworkingConfig::instance().data().disagreement.enabled)
        return;
    DisagreementEvent event;
    event.timeMs = nowMs();
    event.reason = DISAGREEMENT_INVALID_STATE;
    event.position = claim.claimedHit;
    event.correction = glm::vec3(0.0f);
    event.sourcePlayerId = ctx.localPlayerId;
    event.targetPlayerId = claim.claimedTargetId;
    event.description = description;
    spawnDisagreementEffect(event);
    logDisagreement(event);
}

void mpSweepHitClaims(MultiplayerContext& ctx)
{
    // A missing verdict is not proof of a rejected hit. Badconn can delay a
    // reliable AttackResult/DamageConfirmed event beyond a normal round trip.
    // Expire silently only as bounded cleanup; disagreement effects are emitted
    // exclusively by an authoritative rejected/miss verdict.
    constexpr uint64_t HIT_CLAIM_EXPIRY_MS = 10000;
    const uint64_t now = nowMs();
    for (auto it = ctx.pendingHitClaims.begin(); it != ctx.pendingHitClaims.end(); )
    {
        if (it->second.resolved || it->second.confirmed)
        {
            it = ctx.pendingHitClaims.erase(it);
            continue;
        }
        if (now - it->second.sentMs >= HIT_CLAIM_EXPIRY_MS)
        {
            char msg[192];
            std::snprintf(msg, sizeof(msg),
                          "requestId=%u target=%u; no disagreement visual",
                          it->second.requestId, it->second.claimedTargetId);
            ::logStructured(::StructuredCategory::Network,
                            ::StructuredLevel::Important,
                            "HIT_CLAIM_EXPIRED_WITHOUT_VERDICT",
                            "ATTACK_" + std::to_string(it->second.requestId),
                            "bounded claim cleanup without authoritative rejection",
                            msg);
            it = ctx.pendingHitClaims.erase(it);
            continue;
        }
        ++it;
    }
}

void mpProcessDamageConfirmedEventPacket(MultiplayerContext& ctx,
                                         const DamageConfirmedEventPacket* event,
                                         const ConfirmedDamagePresentationSink* sink)
{
    if (!acceptReliableEventOnce(ctx, event->eventId, event->eventSessionId))
    {
        printf("[NET DAMAGE CONFIRMED] eventId=%u target=%u accepted=0 reason=duplicate-or-stale\n",
               event->eventId, event->targetPlayerId);
        return;
    }

    if (event->contactForce >= 0.0f) {
        const std::string* id = weaponIdForDefNetworkId(event->weaponDefNetworkId);
        const auto* definition = WeaponRegistry::instance().get(id ? *id : networkWeaponTypeName(event->weapon));
        if (definition) WeaponAudio::playContactSound(*definition,
            glm::vec3(event->hitX, event->hitY, event->hitZ), event->contactForce);
    }

    if (event->killed != 0 || event->healthAfter <= 0)
    {
        const auto victimIt = ctx.remotePlayers.find(event->targetPlayerId);
        const auto npcIt = ctx.remoteNpcs.find(event->targetPlayerId);
        const bool playerReplicaPresent = victimIt != ctx.remotePlayers.end();
        const bool npcReplicaPresent = npcIt != ctx.remoteNpcs.end();
        const bool victimPresent = playerReplicaPresent || npcReplicaPresent;
        const uint32_t currentGeneration = playerReplicaPresent
            ? victimIt->second.spawnGeneration
            : (npcReplicaPresent ? npcIt->second.spawnGeneration : 0);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "client.death.received",
            "net_" + std::to_string(event->targetPlayerId),
            "client accepted authoritative lethal damage event",
            (uint32_t)event->header.tick,
            { {"event_id", event->eventId},
              {"event_session_id", event->eventSessionId},
              {"attacker_id", event->attackerPlayerId},
              {"target_actor_id", event->targetPlayerId},
              {"damage", event->damage},
              {"health_before", event->healthBefore},
              {"health_after", event->healthAfter},
              {"killed", event->killed != 0},
              {"target_spawn_generation", event->targetSpawnGeneration},
              {"current_spawn_generation", currentGeneration},
              {"target_replica_present", victimPresent},
              {"target_player_replica_present", playerReplicaPresent},
              {"target_npc_replica_present", npcReplicaPresent},
              {"hit_position", {event->hitX, event->hitY, event->hitZ}},
              {"source", event->source} },
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Hit-claim correlation: causeSerial is our attack requestId. If the server
    // confirmed damage on the claimed target, the hit agreed. If it confirmed
    // damage on a DIFFERENT target, the server's trace disagreed with ours.
    if (event->attackerPlayerId == ctx.localPlayerId)
    {
        auto claimIt = ctx.pendingHitClaims.find(event->causeSerial);
        if (claimIt != ctx.pendingHitClaims.end())
        {
            bool targetMatched =
                claimIt->second.claimedTargetId == event->targetPlayerId;
            int predictedDamage = claimIt->second.predictedDamage;
            uint8_t predictedPelletHits = claimIt->second.predictedPelletHits;
            for (int i = 0; i < claimIt->second.claimedHitCount; ++i)
            {
                const ClaimedHitPacket& claimed = claimIt->second.claimedHits[i];
                if (claimed.targetId != event->targetPlayerId)
                    continue;
                targetMatched = true;
                predictedDamage = claimed.damage;
                predictedPelletHits = claimed.pelletHits;
                break;
            }
            if (predictedDamage > 0 && event->damage > 0)
            {
                ++ctx.damagePredictionSamples;
                const int delta = event->damage - predictedDamage;
                const float ratio = std::fabs((float)delta) /
                    (float)std::max(1, predictedDamage);
                if (delta == 0)
                {
                    ++ctx.damagePredictionMatches;
                }
                else
                {
                    ++ctx.damagePredictionMismatches;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "net.prediction.damage.mismatch",
                        "ATTACK_" + std::to_string(event->causeSerial),
                        "predicted damage differed from authoritative damage",
                        (uint32_t)event->header.tick,
                        {{"predicted_damage", predictedDamage},
                         {"actual_damage", event->damage},
                         {"delta", delta},
                         {"ratio", ratio},
                         {"target", event->targetPlayerId},
                         {"weapon", networkWeaponTypeName(event->weapon)},
                         {"pellet_hits", predictedPelletHits}});
                }
                if (ctx.damagePredictionSamples % 60 == 0)
                {
                    const double matchRate =
                        (double)ctx.damagePredictionMatches /
                        (double)ctx.damagePredictionSamples;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "net.prediction.accuracy", "damage-prediction",
                        "rolling predicted-versus-actual damage accuracy",
                        (uint32_t)event->header.tick,
                        {{"samples", ctx.damagePredictionSamples},
                         {"matches", ctx.damagePredictionMatches},
                         {"mismatches", ctx.damagePredictionMismatches},
                         {"accuracy", matchRate}});
                }
            }
            claimIt->second.confirmed = true;
            claimIt->second.resolved = true;
            if (!targetMatched)
                spawnHitClaimDisagreement(ctx, claimIt->second, "HIT REJECTED");
            ctx.pendingHitClaims.erase(claimIt);
        }
        if (event->targetPlayerId != ctx.localPlayerId)
        {
            // A confirmed-damage event can arrive after the victim already
            // respawned (instant respawn or delayed/lossy delivery). Applying
            // the predicted health/death to the new life would render the
            // respawned body as dead (hidden) for the hold window. Skip it
            // when the victim has advanced past the life this event describes.
            bool victimLifeFresh = true;
            if (event->targetSpawnGeneration != 0)
            {
                auto victimIt = ctx.remotePlayers.find(event->targetPlayerId);
                if (victimIt != ctx.remotePlayers.end())
                    victimLifeFresh = victimIt->second.spawnGeneration ==
                        event->targetSpawnGeneration;
            }
            if (victimLifeFresh)
            {
                mpConfirmPredictedDamage(
                    ctx, event->targetPlayerId, event->healthAfter,
                    event->killed != 0, false);
            }
            else
            {
                uint32_t currentGen = 0;
                auto victimIt = ctx.remotePlayers.find(event->targetPlayerId);
                if (victimIt != ctx.remotePlayers.end())
                    currentGen = victimIt->second.spawnGeneration;
                printf("[NET PREDICTED DAMAGE SKIP] target=%u eventGen=%u "
                       "currentGen=%u reason=victim-already-respawned\n",
                       event->targetPlayerId, (unsigned)event->targetSpawnGeneration,
                       currentGen);
            }
        }
    }

    // Every client receives the same reliable health verdict. Apply it to the
    // target as authoritative state, not as a local prediction, so attacker,
    // victim, and observers converge even while movement snapshots are delayed.
    if (event->targetPlayerId == ctx.localPlayerId)
    {
        const bool spawnGenOk = (event->targetSpawnGeneration == 0 ||
            event->targetSpawnGeneration == ctx.lastKnownSpawnGeneration);
        if (spawnGenOk)
        {
            if (mimita::game::playerPtr())
            {
                const int healthBefore = mimita::game::playerPtr()->currentHp;
                const bool presentedBefore = mimita::game::playerPtr()->networkDeathPresented;
                mimita::game::playerPtr()->currentHp = std::max(0, event->healthAfter);
                mimita::game::playerPtr()->maxHp = std::max(mimita::game::playerPtr()->maxHp, mimita::game::playerPtr()->currentHp);
                mimita::game::playerPtr()->dead = event->killed != 0 || mimita::game::playerPtr()->currentHp <= 0;

                if (event->killed != 0)
                {
                    const bool spawnEligible = !presentedBefore;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "client.local.death.applied", std::to_string(ctx.localPlayerId),
                        "client applied authoritative local-player death", event->header.tick,
                        { {"actor_id", ctx.localPlayerId},
                          {"health_before", healthBefore},
                          {"health_after", mimita::game::playerPtr()->currentHp},
                          {"network_death_presented_before", presentedBefore},
                          {"spawn_eligible", spawnEligible},
                          {"position", {mimita::game::playerPtr()->pos.x, mimita::game::playerPtr()->pos.y, mimita::game::playerPtr()->pos.z}} },
                        __FILE__, __LINE__, __FUNCTION__);
                    if (spawnEligible)
                    {
                        mimita::game::playerPtr()->networkDeathPresented = true;
                        RagdollModeSystem::instance().spawnCorpse(
                            *mimita::game::playerPtr(),
                            glm::vec3(event->knockX, event->knockY, event->knockZ),
                            "net_player_" + std::to_string(ctx.localPlayerId),
                            ctx.localPlayerId);
                    }
                    else
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network, StructuredLevel::Important,
                            "client.local.death.presentation_skipped",
                            std::to_string(ctx.localPlayerId),
                            "client skipped duplicate local-player death presentation",
                            event->header.tick,
                            { {"actor_id", ctx.localPlayerId},
                              {"network_death_presented_before", presentedBefore},
                              {"reason", "network_death_presented_already_true"} },
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }

                // The killfeed line for NPC→player kills is owned by the single
                // authoritative KillEventPacket, so it is no longer built here.
            }
        }
        else
        {
            DBG(Network,
                "CLIENT_KILLFEED_SKIP type=NPC_KILLS_PLAYER reason=spawn_generation_mismatch "
                "eventGen=%u localGen=%u playerId=%u tick=%u",
                event->targetSpawnGeneration, ctx.lastKnownSpawnGeneration,
                ctx.localPlayerId, event->header.tick);
        }
    }
    else
    {
        auto targetIt = ctx.remotePlayers.find(event->targetPlayerId);
        auto stateIt = ctx.remotePlayerInterpolation.find(event->targetPlayerId);
        if (targetIt != ctx.remotePlayers.end() && stateIt != ctx.remotePlayerInterpolation.end() &&
            (event->targetSpawnGeneration == 0 ||
             targetIt->second.spawnGeneration == event->targetSpawnGeneration))
        {
            EntityInterpolationState& state = stateIt->second;
            if (event->header.tick >= state.authoritativeHealthTick)
            {
                state.authoritativeHealthTick = event->header.tick;
                state.authoritativeHealth = std::max(0, event->healthAfter);
                state.pendingPredictedDamage = 0;
                state.predictedHealthCap = -1;
                state.predictedHealthUpdatedMs = 0;
                targetIt->second.currentHp = state.authoritativeHealth;
                targetIt->second.dead = event->killed != 0 || state.authoritativeHealth <= 0;
            }
        }
    }

    presentConfirmedDamage(ctx, *event, sink);

    if (event->killed)
    {
        const bool localKiller = event->attackerPlayerId == ctx.localPlayerId;
        const glm::vec3 deathPos(event->hitX, event->hitY, event->hitZ);
        playDeathSoundForDamage(event->damage, localKiller, deathPos);
    }

    // The killfeed line for NPC→player kills is owned by the single
    // authoritative KillEventPacket, so no per-viewer reconstruction happens
    // here. This keeps the killer, victim, and observers on one code path.

    const glm::vec3 knockback(event->knockX, event->knockY, event->knockZ);
    const bool isLocalVictim = (event->targetPlayerId == ctx.localPlayerId);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.damage", std::to_string(event->attackerPlayerId), "damage_confirmed",
        (uint32_t)event->header.tick,
        nlohmann::json{
            {"actor", event->attackerPlayerId},
            {"victim_actor", event->targetPlayerId},
            {"damage", event->damage},
            {"health_before", event->healthBefore},
            {"health_after", event->healthAfter},
            {"killed", event->killed},
            {"local_victim", isLocalVictim},
            {"knockback", {knockback.x, knockback.y, knockback.z}}},
        __FILE__, __LINE__, __FUNCTION__);

    if (isLocalVictim)
    {
        const glm::vec3 hitPosition(event->hitX, event->hitY, event->hitZ);
        const glm::vec3 hitNormal = glm::length(glm::vec3(event->normalX,
                                                           event->normalY,
                                                           event->normalZ)) > 0.001f
            ? glm::normalize(glm::vec3(event->normalX, event->normalY, event->normalZ))
            : glm::vec3(0.0f, 0.0f, 1.0f);
        const bool victimHitEffectsEnabled = HitEffects::config().core.victimHitEffects;
        auto& logger = StructuredLogger::instance();
        if (logger.shouldLog(StructuredCategory::Rendering,
                             StructuredLevel::Important))
        {
            logger.writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "presentation.local_victim_damage", std::to_string(event->eventId),
                victimHitEffectsEnabled ? "victim_effects_enabled" : "victim_effects_disabled",
                (uint32_t)event->header.tick,
                nlohmann::json{
                    {"attacker", event->attackerPlayerId},
                    {"victim", event->targetPlayerId},
                    {"damage", event->damage},
                    {"weapon", networkWeaponTypeName(event->weapon)},
                    {"victim_hit_effects_enabled", victimHitEffectsEnabled},
                    {"hit_position", {hitPosition.x, hitPosition.y, hitPosition.z}},
                    {"hit_normal", {hitNormal.x, hitNormal.y, hitNormal.z}},
                    {"camera_distance", mimita::game::cameraPtr()
                        ? glm::length(hitPosition - mimita::game::cameraPtr()->pos) : -1.0f},
                    {"camera_position", mimita::game::cameraPtr()
                        ? nlohmann::json{{"x", mimita::game::cameraPtr()->pos.x},
                                         {"y", mimita::game::cameraPtr()->pos.y},
                                         {"z", mimita::game::cameraPtr()->pos.z}}
                        : nlohmann::json(nullptr)}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        // Local-victim flinch, blood, damage number, and impact sphere are
        // owned by presentConfirmedDamage() so every weapon and damage source
        // uses one presentation path.

        // Health synced to the shot visual: queue a pending change applied in
        // the SAME frame the attacker's body renders past this shot's server
        // tick (the same gate the bullet tracer uses). Always queue the HP drop
        // even when knockback is zero — otherwise confirmed damage with no
        // knockback (e.g. NPC hits) would never update the victim's health bar.
        const double maxHoldMs = NetworkingConfig::instance().data()
            .eventTimeline.remoteEffectMaximumHoldMs;
        MultiplayerContext::PendingVictimHealth ph;
        ph.healthAfter = event->healthAfter;
        ph.killed = event->killed != 0;
        ph.knockback = knockback;
        ph.applyAtMs = nowMs() + (uint64_t)std::max(16.0, maxHoldMs);
        ph.shooterId = event->attackerPlayerId;
        ph.eventServerTick = event->header.tick;
        ph.spawnGeneration = event->targetSpawnGeneration != 0
            ? event->targetSpawnGeneration : ctx.lastKnownSpawnGeneration;
        ph.receivedMs = nowMs();
        ctx.pendingVictimHealth.push_back(ph);
    }
    else
    {
        if (glm::length(knockback) > 0.001f)
        {
            auto remote = ctx.remotePlayers.find(event->targetPlayerId);
            if (remote != ctx.remotePlayers.end())
                remote->second.externalImpulse += knockback;
        }
        // Non-local victims share the same bounded presentation queue: health
        // follows the shot visual, and a backlog flush applies it in one step.
        MimitaNet::mpQueueRemoteVictimHealth(ctx, *event, knockback);
    }

    printf("[NET DAMAGE CONFIRMED] eventId=%u source=%u attacker=%u target=%u damage=%d healthBefore=%d healthAfter=%d killed=%d\n",
           event->eventId, (unsigned)event->source, event->attackerPlayerId,
           event->targetPlayerId, event->damage, event->healthBefore,
           event->healthAfter, (int)event->killed);
    {
        char msg[512];
        std::snprintf(msg, sizeof(msg),
                      "attacker=%u target=%u damage=%d health=%d->%d killed=%d source=%u",
                      event->attackerPlayerId, event->targetPlayerId, event->damage,
                      event->healthBefore, event->healthAfter, (int)event->killed,
                      (unsigned)event->source);
        ::logStructured(::StructuredCategory::Network, ::StructuredLevel::Important,
                        "DAMAGE_CONFIRMED",
                        "ATTACK_" + std::to_string(event->causeSerial),
                        "server-confirmed damage event", msg);
    }
}

void mpProcessProjectileFireResultPacket(MultiplayerContext& ctx, const ProjectileFireResultPacket* event)
{
    const ProjectileFireResultApplyOutcome outcome =
        mpApplyProjectileFireResultToPending(ctx, *event);

    if (outcome.accepted)
    {
        {
            auto& _lg = ::StructuredLogger::instance();
            if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important)) {
                ::StructuredLogger::Entry e;
                e.category = ::StructuredCategory::GrenadeLauncher;
                e.level = ::StructuredLevel::Important;
                e.eventId = "GRENADE_FIRE_RESULT";
                e.correlationId = "GRENADE_P" + std::to_string(ctx.localPlayerId)
                    + "_F" + std::to_string(event->fireSerial)
                    + "_J" + std::to_string(event->projectileId);
                e.reason = "accepted";
                char b[256]; std::snprintf(b, sizeof(b),
                    "fireSerial=%u projectileId=%u weapon=%s accepted=1",
                    event->fireSerial, event->projectileId,
                    networkWeaponTypeName(event->weapon));
                e.message = b;
                _lg.write(e);
            }
        }
    }
    else
    {
        if (outcome.clearedProjectilePending)
        {
            {
                auto& _lg = ::StructuredLogger::instance();
                if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important)) {
                    ::StructuredLogger::Entry e;
                    e.category = ::StructuredCategory::GrenadeLauncher;
                    e.level = ::StructuredLevel::Important;
                    e.eventId = "GRENADE_FIRE_RESULT";
                    e.correlationId = "GRENADE_P" + std::to_string(ctx.localPlayerId)
                        + "_F" + std::to_string(event->fireSerial) + "_J0";
                    e.reason = "rejected";
                    char b[256]; std::snprintf(b, sizeof(b),
                        "fireSerial=%u reason=%d cooldownRemaining=%.2f refundQueued=%d",
                        event->fireSerial, (int)event->reason,
                        event->cooldownRemaining,
                        (int)(ctx.processedRefundSerials.count(event->fireSerial) > 0));
                    e.message = b;
                    _lg.write(e);
                }
            }
        }
        else
        {
        {
            auto& _lg = ::StructuredLogger::instance();
            if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose)) {
                ::StructuredLogger::Entry e;
                e.category = ::StructuredCategory::GrenadeLauncher;
                e.level = ::StructuredLevel::Verbose;
                e.eventId = "GRENADE_FIRE_RESULT";
                e.correlationId = "GRENADE_P" + std::to_string(ctx.localPlayerId)
                    + "_F" + std::to_string(event->fireSerial) + "_J0";
                e.reason = "no-matching-pending";
                char b[128]; std::snprintf(b, sizeof(b), "fireSerial=%u reason=%d",
                    event->fireSerial, (int)event->reason);
                e.message = b;
                _lg.write(e);
            }
        }
        }
    }
}

void mpProcessAttackResultPacket(MultiplayerContext& ctx, const AttackResultPacket* event)
{
    bool projectilePending = false;
    auto pendingIt = ctx.pendingAttackRequests.find(event->requestId);
    if (pendingIt != ctx.pendingAttackRequests.end())
    {
        const std::string* weaponId =
            weaponIdForDefNetworkId(pendingIt->second.weaponDefNetworkId);
        const WeaponDefinition* def = weaponId
            ? WeaponRegistry::instance().get(*weaponId)
            : nullptr;
        projectilePending = def &&
            def->executionType == WeaponExecutionType::Projectile &&
            networkWeaponTypeIsProjectile(networkWeaponTypeForDefinition(*def));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.attack.local_result", std::to_string(ctx.localPlayerId),
            event->accepted ? "attack-confirmed" : "attack-rejected",
            ctx.tick,
            nlohmann::json{{"request_id", event->requestId},
                           {"accepted", event->accepted != 0},
                           {"reason", (int)event->reason},
                           {"client_tick", ctx.tick},
                           {"client_simulation_tick",
                            pendingIt->second.clientSimulationTick},
                           {"waited_client_ticks",
                            ctx.tick >= pendingIt->second.clientSimulationTick
                                ? ctx.tick - pendingIt->second.clientSimulationTick
                                : 0u},
                           {"weapon_def_network_id", event->weaponDefNetworkId},
                           {"projectile_id", event->projectileId},
                           {"hit_verdict", event->hitVerdict}});
        ctx.pendingAttackRequests.erase(pendingIt);
    }

    // Hit-claim resolution: the server's AttackResult now carries a definitive
    // hit verdict, so resolve the client's local hit prediction the moment the
    // round trip completes instead of waiting (or timing out) on a damage event.
    // This is what makes predicted damage correct ~instantly after a shot:
    // agreement keeps the prediction, disagreement rolls it back once.
    auto claimIt = ctx.pendingHitClaims.find(event->requestId);
    if (claimIt != ctx.pendingHitClaims.end())
    {
        if (!event->accepted)
        {
            // Shot rejected outright (spawn/cooldown/etc) — the hit never happened.
            spawnHitClaimDisagreement(ctx, claimIt->second, "HIT REJECTED");
            ctx.pendingHitClaims.erase(claimIt);
        }
        else if (event->hitVerdict == HIT_VERDICT_HIT_CLAIMED_TARGET)
        {
            // Server confirmed damage on the claimed target: keep the prediction;
            // the DamageConfirmed/NpcDamage event applies the exact health.
            claimIt->second.confirmed = true;
            claimIt->second.resolved = true;
            ctx.pendingHitClaims.erase(claimIt);
        }
        else if (event->hitVerdict == HIT_VERDICT_HIT_OTHER_TARGET ||
                 event->hitVerdict == HIT_VERDICT_MISS)
        {
            // The server's rewind trace hit a different target (or nothing):
            // roll back the claimed target's predicted damage/death immediately.
            spawnHitClaimDisagreement(ctx, claimIt->second,
                event->hitVerdict == HIT_VERDICT_HIT_OTHER_TARGET
                    ? "HIT OTHER TARGET" : "HIT MISS");
            ctx.pendingHitClaims.erase(claimIt);
        }
    }

    if (!event->accepted && projectilePending)
        removePredictedProjectileForRequest(ctx, event->requestId);
    else if (event->accepted && event->projectileId != 0 && projectilePending)
        // Reliable adoption: the AttackResult carries the authoritative projectile
        // ID and is retried until it arrives, so the local owner's predicted
        // rocket/grenade never depends on the lossy spawn broadcast to become one
        // entity. If the spawn arrives later, it is treated as already-adopted.
        adoptPredictedProjectile(ctx, event->requestId, event->projectileId);

    if (event->weaponDefNetworkId != 0 &&
        event->magazineAmmo >= 0 && event->reserveAmmo >= 0)
    {
        ctx.pendingAttackResults.push_back(*event);
        if (ctx.pendingAttackResults.size() > 64)
            ctx.pendingAttackResults.erase(ctx.pendingAttackResults.begin());
    }

    printf("[ATTACK RESULT RX] playerId=%u requestId=%u accepted=%d "
           "reason=%d ammo=%d/%d projId=%u projectilePending=%d\n",
           ctx.localPlayerId, event->requestId, (int)event->accepted,
           (int)event->reason, event->magazineAmmo, event->reserveAmmo,
           event->projectileId, (int)projectilePending);
}

void mpProcessProjectileDespawnEventPacket(MultiplayerContext& ctx, const ProjectileDespawnEventPacket* event)
{
    if (!acceptReliableEventOnce(ctx, event->eventId, event->eventSessionId))
    {
        printf("[PROJECTILE CLIENT TERMINAL] eventId=%u projectileId=%u weapon=%s terminal=despawn accepted=0 reason=duplicate-event\n",
               event->eventId, event->projectileId, networkWeaponTypeName(event->weapon));
        return;
    }

    if (!ctx.projectileTerminals.record(event->projectileId))
    {
        printf("[PROJECTILE CLIENT TERMINAL] projectileId=%u weapon=%s terminal=despawn accepted=0 reason=duplicate\n",
               event->projectileId, networkWeaponTypeName(event->weapon));
        return;
    }
    const bool removedVisual = ctx.networkProjectiles.erase(event->projectileId) > 0;
    const bool wasPredicted = ctx.predictedProjectileIds.erase(event->projectileId) > 0;
    bool removedLegacy = false;
    if (mimita::game::weaponsPtr())
    {
        removedLegacy = mimita::game::weaponsPtr()->removeAuthoritativeRocket(event->projectileId);
    }
    printf("[PROJECTILE CLIENT DESPAWN] projectileId=%u weapon=%s reason=%u removedVisual=%d removedLegacy=%d predicted=%d\n",
           event->projectileId, networkWeaponTypeName(event->weapon),
           (unsigned)event->reason, (int)removedVisual,
           (int)removedLegacy, (int)wasPredicted);
}

void mpProcessMeleeHitEventPacket(MultiplayerContext& ctx, const MeleeHitEventPacket* event)
{
    // Weapon-vs-weapon clash presentation. attackType 3 carries no target and
    // no damage; it only asks clients to play the metal spark feedback.
    if (event->attackType == 3) {
        const glm::vec3 hit{event->hitX, event->hitY, event->hitZ};
        const glm::vec3 knock{event->knockX, event->knockY, event->knockZ};
        const float force01 = glm::clamp(glm::length(knock) / 60.0f, 0.0f, 1.0f);
        const glm::vec3 clashNormal = glm::length(knock) > 0.001f
            ? glm::normalize(knock) : glm::vec3(0.0f, 0.0f, 1.0f);
        const bool spark = (event->clashFlags & MELEE_CLASH_FX_SPARK) != 0;
        const bool ricochet = (event->clashFlags & MELEE_CLASH_FX_RICOCHET) != 0;
        static const char* kMetalSounds[] = {
            "weapon/general/metalricochet",
            "weapon/general/metalricochet2",
            "weapon/general/metalricochet3"
        };
        const int soundIndex = ricochet ? rand() % 3 : -1;
        if (spark) {
            HitEffects::spawnMeleeContact(hit, clashNormal, force01,
                                          (float)event->header.tick);
            for (int i = 0; i < 15; ++i) {
                glm::vec3 dir(
                    ((float)rand() / (float)RAND_MAX - 0.5f),
                    ((float)rand() / (float)RAND_MAX - 0.5f),
                    ((float)rand() / (float)RAND_MAX - 0.5f));
                if (glm::length(dir) < 0.001f) dir = glm::vec3(0.0f, 0.0f, 1.0f);
                dir = glm::normalize(dir);
                EffectPartSystem::instance().spawnBodyContactSpark(
                    hit, hit, dir * (6.0f + force01 * 14.0f), 0.06f);
            }
        }
        if (ricochet) {
            playWorldSound(kMetalSounds[soundIndex], hit,
                0.45f + force01 * 0.85f, 1.25f - force01 * 0.55f, 45.0f);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.clash.fx", std::to_string(event->attackerPlayerId),
            "client displayed replicated weapon clash presentation",
            event->header.tick,
            {{"attacker", event->attackerPlayerId},
             {"spark", spark},
             {"ricochet", ricochet},
             {"force", force01},
             {"position", {hit.x, hit.y, hit.z}},
             {"sound", soundIndex >= 0 ? kMetalSounds[soundIndex] : ""}});
        return;
    }

    // Animation-only event (targetPlayerId=0): create sword state but skip VFX
    if (event->targetPlayerId != 0)
    {
        NetworkShotEvent out;
        out.shotSerial = event->attackSerial;
        out.shooterPlayerId = event->attackerPlayerId;
        out.targetPlayerId = event->targetPlayerId;
        out.damage = event->damage;
        out.targetHealth = event->targetHealth;
        out.effectFlags =
            SHOT_EFFECT_ENTITY_IMPACT |
            SHOT_EFFECT_BLOOD |
            SHOT_EFFECT_HIT_SOUND |
            SHOT_EFFECT_WEAPON_TRIGGER;
        out.weapon = event->weapon;
        out.impactType = SHOT_IMPACT_ENTITY;
        out.killed = event->killed != 0;
        out.damageConfirmed = event->damageConfirmed != 0;
        out.targetTransformEpoch = event->targetTransformEpoch;
        out.hit = {event->hitX, event->hitY, event->hitZ};
        out.normal = {event->normalX, event->normalY, event->normalZ};
        out.knockback = {event->knockX, event->knockY, event->knockZ};
        out.direction = glm::length(out.knockback) > 0.001f
            ? glm::normalize(out.knockback)
            : -out.normal;
        out.origin = out.hit - out.direction;
        ctx.shotEvents.push_back(out);
    }

    // Initialize remote sword state for animation reconstruction
    if (event->attackerPlayerId == 0 || event->attackerPlayerId == ctx.localPlayerId)
        return;
    auto playerIt = ctx.remotePlayers.find(event->attackerPlayerId);
    if (playerIt == ctx.remotePlayers.end())
        return;

    Player& attacker = playerIt->second;
    auto rtIt = attacker.weaponRuntimes.find("swordsword");
    if (rtIt == attacker.weaponRuntimes.end())
    {
        // Ensure runtime exists
        const WeaponDefinition* def = WeaponRegistry::instance().get("swordsword");
        if (!def) return;
        WeaponRuntime& rt = attacker.weaponRuntimes["swordsword"];
        rt = WeaponRuntime{};
        WeaponRuntimeHelper::initRuntime(rt, *def);
    }

    // Set pose state for immediate visual feedback
    WeaponRuntime& rt = attacker.weaponRuntimes["swordsword"];
    rt.shootEffectTimer = 0.18f;
    if (event->attackType == 1)
        rt.customFloats["weaponPoseState"] = 1.0f;
    else if (event->attackType == 2)
        rt.customFloats["weaponPoseState"] = 2.0f;

    // Create/replace sword state for lifecycle tracking
    SwordswordState& ss = ctx.remoteSwordStates[event->attackerPlayerId];
    ss = SwordswordState{};
    if (event->attackType == 1)
        ss.state = SwordswordState::AttackState::SlashWindup;
    else
        ss.state = SwordswordState::AttackState::LungeWindup;
    ss.stateTimer = 0.0f;
    ss.animTimer = 0.0f;
}

void mpUpdateRemoteSwordStates(MultiplayerContext& ctx, float dt)
{
    const WeaponDefinition* def = WeaponRegistry::instance().get("swordsword");
    if (!def) return;

    float slashWindup  = 0.08f; float slashActive  = 0.15f; float slashRecover = 0.10f;
    float lungeWindup  = 0.10f; float lungeActive  = 0.20f; float lungeRecover = 0.12f;

    auto it = ctx.remoteSwordStates.begin();
    while (it != ctx.remoteSwordStates.end())
    {
        uint32_t attackerId = it->first;
        SwordswordState& ss = it->second;
        Player* attacker = nullptr;
        {
            auto pi = ctx.remotePlayers.find(attackerId);
            if (pi != ctx.remotePlayers.end())
                attacker = &pi->second;
        }

        if (ss.state == SwordswordState::AttackState::Idle)
        {
            it = ctx.remoteSwordStates.erase(it);
            continue;
        }

        // Advance state
        if (ss.state == SwordswordState::AttackState::SlashWindup) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / slashWindup;
            if (ss.stateTimer >= slashWindup) {
                ss.state = SwordswordState::AttackState::SlashActive;
                ss.stateTimer = 0.0f;
            }
        } else if (ss.state == SwordswordState::AttackState::SlashActive) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / slashActive;
            if (ss.stateTimer >= slashActive) {
                ss.state = SwordswordState::AttackState::SlashRecover;
                ss.stateTimer = 0.0f;
            }
        } else if (ss.state == SwordswordState::AttackState::SlashRecover) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / slashRecover;
            if (ss.stateTimer >= slashRecover) {
                ss.state = SwordswordState::AttackState::Idle;
                if (attacker) {
                    auto rtIt = attacker->weaponRuntimes.find("swordsword");
                    if (rtIt != attacker->weaponRuntimes.end())
                        rtIt->second.customFloats["weaponPoseState"] = 0.0f;
                }
                it = ctx.remoteSwordStates.erase(it);
                continue;
            }
        } else if (ss.state == SwordswordState::AttackState::LungeWindup) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / lungeWindup;
            if (ss.stateTimer >= lungeWindup) {
                ss.state = SwordswordState::AttackState::LungeActive;
                ss.stateTimer = 0.0f;
            }
        } else if (ss.state == SwordswordState::AttackState::LungeActive) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / lungeActive;
            if (ss.stateTimer >= lungeActive) {
                ss.state = SwordswordState::AttackState::LungeRecover;
                ss.stateTimer = 0.0f;
            }
        } else if (ss.state == SwordswordState::AttackState::LungeRecover) {
            ss.stateTimer += dt;
            ss.animTimer = ss.stateTimer / lungeRecover;
            if (ss.stateTimer >= lungeRecover) {
                ss.state = SwordswordState::AttackState::Idle;
                if (attacker) {
                    auto rtIt = attacker->weaponRuntimes.find("swordsword");
                    if (rtIt != attacker->weaponRuntimes.end())
                        rtIt->second.customFloats["weaponPoseState"] = 0.0f;
                }
                it = ctx.remoteSwordStates.erase(it);
                continue;
            }
        }

        // Update weaponPoseState on remote player's runtime
        if (attacker)
        {
            auto rtIt = attacker->weaponRuntimes.find("swordsword");
            if (rtIt != attacker->weaponRuntimes.end())
            {
                rtIt->second.shootEffectTimer = 0.18f;
                if (ss.state == SwordswordState::AttackState::SlashWindup ||
                    ss.state == SwordswordState::AttackState::LungeWindup)
                    rtIt->second.customFloats["weaponPoseState"] = 0.0f;
                else if (ss.state == SwordswordState::AttackState::SlashActive)
                    rtIt->second.customFloats["weaponPoseState"] = 1.0f;
                else if (ss.state == SwordswordState::AttackState::LungeActive)
                    rtIt->second.customFloats["weaponPoseState"] = 2.0f;
                else if (ss.state == SwordswordState::AttackState::SlashRecover ||
                         ss.state == SwordswordState::AttackState::LungeRecover)
                    rtIt->second.customFloats["weaponPoseState"] = 0.0f;
            }
        }

        ++it;
    }
}

void mpUpdateNetworkProjectiles(MultiplayerContext& ctx, float dt, const World& world)
{
    static uint64_t sProjectileWindowStartMs = 0;
    static uint64_t sProjectileWindowTotalUs = 0;
    static uint64_t sProjectileWindowMaxUs = 0;
    static uint64_t sProjectileWindowSteps = 0;
    static uint64_t sProjectileWindowInvalidStates = 0;
    static uint64_t sProjectileWindowWorldBounces = 0;
    static uint64_t sProjectileWindowExplosions = 0;
    static uint64_t sProjectileLastBreadcrumbMs = 0;
    const uint32_t predictedSteps = ctx.clientSimulationStepsThisUpdate;
    const uint64_t projectileNowMs = nowMs();
    if (sProjectileWindowStartMs == 0)
        sProjectileWindowStartMs = projectileNowMs;
    if (projectileNowMs - sProjectileWindowStartMs >= 1000)
    {
        const double elapsedMs = (double)(projectileNowMs - sProjectileWindowStartMs);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.client-projectile-window", "client",
            "client projectile simulation timing",
            0,
            {{"window_ms", elapsedMs},
             {"active_projectiles", ctx.networkProjectiles.size()},
             {"simulation_steps", sProjectileWindowSteps},
             {"total_simulation_ms", (double)sProjectileWindowTotalUs / 1000.0},
             {"max_step_ms", (double)sProjectileWindowMaxUs / 1000.0},
             {"invalid_states", sProjectileWindowInvalidStates},
             {"world_bounces", sProjectileWindowWorldBounces},
             {"explosions", sProjectileWindowExplosions},
             {"predicted_steps_this_update", predictedSteps}},
            __FILE__, __LINE__, __FUNCTION__);
        sProjectileWindowStartMs = projectileNowMs;
        sProjectileWindowTotalUs = 0;
        sProjectileWindowMaxUs = 0;
        sProjectileWindowSteps = 0;
        sProjectileWindowInvalidStates = 0;
        sProjectileWindowWorldBounces = 0;
        sProjectileWindowExplosions = 0;
    }
    if (projectileNowMs - sProjectileLastBreadcrumbMs >= 1000)
    {
        recordCrashBreadcrumb("client-projectiles", "active=%zu predictedSteps=%u",
                              ctx.networkProjectiles.size(), ctx.clientSimulationStepsThisUpdate);
        sProjectileLastBreadcrumbMs = projectileNowMs;
    }

    for (auto it = gSmokeVolumes.begin(); it != gSmokeVolumes.end();) {
        advanceClientVolumeTicks(it->remainingTicks, it->tickAccumulator, dt);
        if (it->remainingTicks <= 0)
            it = gSmokeVolumes.erase(it);
        else
            ++it;
    }
    for (auto it = gFireVolumes.begin(); it != gFireVolumes.end();) {
        advanceClientVolumeTicks(it->remainingTicks, it->tickAccumulator, dt);
        if (it->remainingTicks <= 0)
            it = gFireVolumes.erase(it);
        else
            ++it;
    }
    constexpr float kProjectileFixedDt = 1.0f / 60.0f;
    (void)dt;

    if (predictedSteps > 0)
    {
        Debug::logThrottled(Debug::Category::Weapons, "projectile-fixed-step", 1.0,
            "[PROJECTILE FIXED STEP] localPlayerId=%u steps=%u accumulator=%.5f dt=%.5f hz=%u\n",
            ctx.localPlayerId, predictedSteps,
            ctx.clientSimulationAccumulator, kProjectileFixedDt,
            GAMEPLAY_SIMULATION_HZ);
    }

    // ── Retransmit unacknowledged fire requests ─────────────────────
    const uint64_t now = nowMs();
    for (auto it = ctx.pendingFireRequests.begin(); it != ctx.pendingFireRequests.end(); )
    {
        MultiplayerContext::PendingFireRequest& pfr = it->second;
        if (pfr.acknowledged || now - pfr.firstSentMs > 3000)
        {
            printf("[FIRE_TIMEOUT] fireSerial=%u weapon=%s — refund queued\n",
                   pfr.fireSerial, networkWeaponTypeName(pfr.weapon));
            if (ctx.processedRefundSerials.count(pfr.fireSerial) == 0)
            {
                MultiplayerContext::FireRejection fr;
                fr.fireSerial = pfr.fireSerial;
                fr.weapon = pfr.weapon;
                fr.reason = 255; // timeout indicator
                fr.cooldownRemaining = 0.0f;
                ctx.fireRejections.push_back(fr);
                ctx.processedRefundSerials.insert(pfr.fireSerial);
            }
            it = ctx.pendingFireRequests.erase(it);
        }
        else
        {
            printf("[PROJECTILE LEGACY PENDING DROP] fireSerial=%u weapon=%s "
                   "reason=legacy-direct-packet-disabled\n",
                   pfr.fireSerial, networkWeaponTypeName(pfr.weapon));
            it = ctx.pendingFireRequests.erase(it);
        }
    }

    std::vector<ClientCollisionWorldView::PlayerReplica> replicas =
        projectileReplicas(ctx);

    for (auto it = ctx.networkProjectiles.begin(); it != ctx.networkProjectiles.end(); )
    {
        NetworkProjectile& projectile = it->second;
        projectile.previousPosition = projectile.position;

        const bool localPredicted = projectile.predicted &&
            projectile.ownerPlayerId == ctx.localPlayerId;
        const uint32_t simulationSteps = localPredicted ? predictedSteps : 0;
        for (uint32_t simulationStep = 0;
             simulationStep < simulationSteps && !projectile.exploded;
             ++simulationStep)
        {
            const float simulationDt = kProjectileFixedDt;
            projectile.previousPosition = projectile.position;
            ClientCollisionWorldView physicsWorld(
                world.collisionMesh,
                world.collisionChunkSize,
                &world.collisionChunks,
                &world.collisionLargeTriangles,
                projectile.ownerPlayerId,
                replicas);
            ProjectilePhysicsState state = makePhysicsState(projectile);
            ProjectilePhysicsConfig config = makePhysicsConfig(projectile);
            // R-UPGRADE-HOMING-01: the owner's local prediction runs the same
            // shared steering rule as the server, using the live local aim.
            if (localPredicted &&
                projectile.weaponType == NETWORK_WEAPON_ROCKET_LAUNCHER &&
                RpgProfileStore::instance().ownsItem("upgrade_rocket_homing"))
            {
                config.homing = true;
                config.homingTurnRateDeg = 240.0f;
                config.homingTarget = THE_CAMERA.front;
            }
            const auto projectileStepStart = std::chrono::steady_clock::now();
            ProjectileStepResult step =
                simulateProjectileTick(state, config, physicsWorld, simulationDt);
            const uint64_t projectileStepUs = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - projectileStepStart).count();
            sProjectileWindowTotalUs += projectileStepUs;
            sProjectileWindowMaxUs = std::max(sProjectileWindowMaxUs, projectileStepUs);
            ++sProjectileWindowSteps;

            // Corpse feedback is visual-only and client-side. A dead ragdoll
            // is no longer an authoritative damage target, but bullets must
            // still punch holes and spray blood when the player shoots it.
            if (!projectile.exploded) {
                std::string corpseId;
                int corpsePart = -1;
                glm::vec3 corpsePoint(0.0f);
                const glm::vec3 probePoint = glm::length(step.hitPosition) > 0.001f
                    ? step.hitPosition : projectile.position;
                if (RagdollModeSystem::instance().queryCorpseHitPart(
                        probePoint, projectile.radius + 0.75f, corpseId,
                        corpsePart, corpsePoint)) {
                    const glm::vec3 corpseDir = glm::length(projectile.velocity) > 0.001f
                        ? glm::normalize(projectile.velocity) : glm::vec3(0,0,1);
                    RagdollModeSystem::instance().applyCorpseHit(
                        corpseId, corpsePart, 65, corpsePoint, corpseDir,
                        30.0f, "projectile");
                    projectile.exploded = true;
                }
            }
            if (projectileStepUs >= 25000)
                recordCrashBreadcrumb("client-projectile-step",
                    "id=%u fireSerial=%u stepMs=%.3f pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f)",
                    projectile.projectileId, projectile.fireSerial,
                    (double)projectileStepUs / 1000.0,
                    projectile.position.x, projectile.position.y, projectile.position.z,
                    projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);
            applyPhysicsState(projectile, state);
            projectile.distanceTraveled += step.travelDistance;

            if (step.passedThroughWorld) {
                const WeaponDefinition* def = projectileDefinition(
                    projectile.weaponDefNetworkId, projectile.weaponType);
                if (def) {
                    const auto it = def->customParams.find("wallDecayMultiplier");
                    const float wallDecay = it != def->customParams.end()
                        ? std::max(1.0f, it->second) : 3.0f;
                    projectile.age += dt * (wallDecay - 1.0f);
                }
            }

            if (!std::isfinite(projectile.position.x) ||
                !std::isfinite(projectile.position.y) ||
                !std::isfinite(projectile.position.z) ||
                !std::isfinite(projectile.velocity.x) ||
                !std::isfinite(projectile.velocity.y) ||
                !std::isfinite(projectile.velocity.z))
            {
                ++sProjectileWindowInvalidStates;
                recordCrashBreadcrumb("client-projectile-invalid",
                    "id=%u fireSerial=%u stepMs=%.3f exploded=%d age=%.3f",
                    projectile.projectileId, projectile.fireSerial,
                    (double)projectileStepUs / 1000.0, (int)projectile.exploded,
                    projectile.age);
            }

            // Local projectile prediction also applies the same deterministic
            // boolean cut to a physical entity. The server remains authoritative
            // and the ImpactSystem deduplicates the shared listen-server case.
if (step.type == ProjectileCollisionType::EntityImpact &&
        projectile.predicted &&
        projectile.ownerPlayerId == ctx.localPlayerId &&
        // Never predict a cut on a server mirror: the reliable server cut event
        // owns that geometry.
        !(PhysicalEntitySystem::instance().find(step.hitEntityId) &&
          PhysicalEntitySystem::instance().find(step.hitEntityId)->serverDriven))
            {
                const WeaponDefinition* def = projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
                MimitaImpact::ImpactEvent impact;
                impact.simulationTick = 0;
                impact.source = MimitaImpact::ImpactSource::Projectile;
                impact.target = MimitaImpact::ImpactTarget::PhysicalEntity;
                impact.sourceEntityId = projectile.projectileId != 0
                    ? projectile.projectileId : projectile.fireSerial;
                impact.targetEntityId = step.hitEntityId;
                impact.worldPoint = step.hitPosition;
                impact.worldNormal = step.hitNormal;
                impact.worldDirection = glm::length(projectile.velocity) > 0.001f
                    ? glm::normalize(projectile.velocity)
                    : glm::vec3(0.0f, 0.0f, 1.0f);
                impact.speed = def
                    ? std::max(step.impactSpeed,
                               std::max(glm::length(projectile.velocity),
                                        def->resolvedWorldImpactSpeedMps()))
                    : std::max(step.impactSpeed,
                               glm::length(projectile.velocity));
                impact.mass = def ? def->resolvedWorldImpactMassKg() : 0.02f;
                impact.density = def ? def->resolvedWorldImpactDensityKgM3() : 7800.0f;
                impact.radius = def ? def->resolvedWorldImpactRadiusM() : 0.01f;
                impact.boreLength = def ? def->resolvedWorldImpactPenetrationM() : 0.0f;
                impact.shapeId = def ? def->projectileShapeId : 0;
                MimitaImpact::ImpactSystem::instance().submit(impact);
            }
            if (state.sleeping || step.type == ProjectileCollisionType::WorldBounce ||
                step.type == ProjectileCollisionType::WorldImpact)
                projectile.worldTouched = true;
            if (step.type == ProjectileCollisionType::WorldBounce)
                ++sProjectileWindowWorldBounces;

            // Penetration: a bolt with penetrations left cuts the surface and
            // advances past it instead of stopping, matching the server.
            if (step.type == ProjectileCollisionType::EntityImpact &&
                projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE &&
                projectile.penetrationsRemaining > 1 &&
                glm::length(projectile.velocity) > 0.001f)
            {
                --projectile.penetrationsRemaining;
                const glm::vec3 dir = glm::normalize(projectile.velocity);
                projectile.position = step.hitPosition +
                    dir * (projectile.radius * 2.0f + 0.05f);
                projectile.previousPosition = projectile.position;
                applyPhysicsState(projectile, state);
            }

            // ── Client-side explosion prediction (instant feedback) ──
            // Mirrors the server's explode policy (server-projectiles.cpp) using the
            // same deterministic physics kernel. Only the local owner's predicted
            // projectile predicts the explosion; the server confirm reconciles it.
            if (projectile.predicted &&
                projectile.ownerPlayerId == ctx.localPlayerId &&
                !projectile.exploded)
            {
                bool shouldExplode = false;
                glm::vec3 explodePos = projectile.position;
                if (step.type == ProjectileCollisionType::LifetimeExpired && projectile.explodeOnLifetime)
                {
                    shouldExplode = true;
                    explodePos = projectile.position;
                }
                else if (step.type == ProjectileCollisionType::PlayerImpact && projectile.explodeOnPlayerImpact)
                {
                    shouldExplode = true;
                    explodePos = step.hitPosition;
                }
                else if (step.type == ProjectileCollisionType::WorldImpact && projectile.explodeOnWorldImpact)
                {
                    shouldExplode = true;
                    explodePos = step.hitPosition;
                }
                if (shouldExplode)
                {
                    projectile.exploded = true;
                    ++sProjectileWindowExplosions;
                    const std::string* dynamicWeaponId = weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
                    const std::string weaponId = dynamicWeaponId
                        ? *dynamicWeaponId : networkWeaponTypeName(projectile.weaponType);
                    std::string attacker = "player_" + std::to_string(ctx.localPlayerId);
                    auto pi = ctx.playerRegistry.find(ctx.localPlayerId);
                    if (pi != ctx.playerRegistry.end())
                        attacker = pi->second.name;
                    const bool hasWorldImpactAnchor =
                        step.type == ProjectileCollisionType::WorldImpact;
                    spawnExplosionFx(explodePos, weaponId, attacker, 1.0f, true,
                                     step.hitNormal, 1.0f, nullptr, nullptr,
                                     hasWorldImpactAnchor);
                    ctx.predictedExplosions[projectile.fireSerial] = explodePos;

                    // ── Predicted blast hit feedback (instant) ──────────────
                    // Replicates the server's splash damage formula so the local
                    // shooter sees hitmarker + hit sound + damage number + HP bar
                    // on every remote target in the blast immediately. The
                    // server's reliable DamageConfirmedEvent reconciles it. The
                    // splash line-of-sight check mirrors the server so predicted
                    // feedback aligns with the authoritative verdict (a target
                    // behind a wall is skipped, not rolled back later).
                    const WeaponDefinition* def = projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
                    if (def && projectile.weaponType != NETWORK_WEAPON_PROJECTILE_RIFLE)
                    {
                        const float radius = cp(def, "splashRadius", 8.0f);
                        const float splashDamage = cp(def, "rocketDirectDamage", 150.0f);
                        const float exponent = cp(def, "splashExponent", 2.0f);
                        const bool losOn = cp(def, "splashLineOfSight", 1.0f) > 0.0f;
                        const auto applyBlast = [&](Player& t, uint32_t id, bool isNpc) {
                            if (t.dead || t.currentHp <= 0) return;
                            const float d = glm::length(t.pos - explodePos);
                            if (d >= radius) return;
                            if (losOn)
                            {
                                glm::vec3 target;
                                playerSplashBodyPoint(t, explodePos, target);
                                if (!clientSplashHasLineOfSight(world, explodePos, target))
                                    return; // wall/cover → server will also skip
                            }
                            float dv = splashDamage *
                                std::exp(-std::pow(d / radius, 2.0f) * exponent);
                            const int dmg = std::max(1, (int)std::round(dv));
                            WeaponFire::processRemoteBlastHitFeedback(
                                *def, t.pos, t.pos - explodePos, attacker,
                                id, isNpc, t, dmg, projectile.fireSerial);
                        };
                        for (auto& kv : ctx.remoteNpcs)
                            applyBlast(kv.second, kv.first, true);
                        for (auto& kv : ctx.remotePlayers)
                            applyBlast(kv.second, kv.first, false);

                        // ── Predicted self-knockback (instant, TF2-style) ──
                        // The shooter feels their own blast immediately using the
                        // server's exact formula; the authoritative explode event
                        // supersedes it (no double push).
                        const float kbStrength = cp(def, "knockbackStrength", 160.0f);
                        const float selfMul = cp(def, "selfKnockbackMultiplier", 1.0f);
                        if (mimita::game::playerPtr() && !mimita::game::playerPtr()->dead)
                        {
                            const Capsule cap = mimita::game::playerPtr()->getCapsule();
                            const float selfH = cap.b.z - cap.a.z + 2.0f * cap.r;
                            const glm::vec3 center =
                                mimita::game::playerPtr()->pos + glm::vec3(0.0f, 0.0f, selfH * 0.25f);
                            const glm::vec3 toSelf = center - explodePos;
                            const float selfDist = glm::length(toSelf);
                            if (selfDist < radius)
                            {
                                glm::vec3 selfTarget;
                                playerSplashBodyPoint(*mimita::game::playerPtr(), explodePos, selfTarget);
                                if (!losOn || clientSplashHasLineOfSight(world, explodePos, selfTarget))
                                {
                                    const glm::vec3 dir = selfDist > 0.001f
                                        ? toSelf / selfDist : glm::vec3(0.0f, 1.0f, 0.0f);
                                    const float t = selfDist / radius;
                                    const float knockScale = (1.0f - t * t) * 0.85f + 0.15f;
                                    const glm::vec3 kb =
                                        dir * kbStrength * knockScale * selfMul;
                                    mimita::game::playerPtr()->externalImpulse += kb;
                                    ctx.predictedSelfKnockbacks[projectile.fireSerial] = kb;
                                    printf("[PROJECTILE CLIENT PREDICTED SELF-KNOCKBACK] fireSerial=%u impulse=(%.2f,%.2f,%.2f)\n",
                                           projectile.fireSerial, kb.x, kb.y, kb.z);
                                }
                            }
                        }
                    }
                    printf("[PROJECTILE CLIENT PREDICTED EXPLOSION] fireSerial=%u weapon=%s "
                           "pos=(%.2f,%.2f,%.2f)\n",
                           projectile.fireSerial, weaponId,
                           explodePos.x, explodePos.y, explodePos.z);
                }
            }
        }
        if (!localPredicted && dt > 0.0f && !projectile.exploded)
        {
            // Remote projectiles have no local collision authority. This is
            // render-only extrapolation between server state packets; all
            // collision, splash damage, and explosions remain server-owned.
            projectile.age += dt;
            const glm::vec3 segmentStart = projectile.position;
            projectile.position += projectile.velocity * dt;

            // Corpse feedback is visual-only. Server-authoritative bullets do
            // not stop on a dead ragdoll, so sweep the client's last render
            // segment against the corpse parts and spray blood when it crosses
            // one. Subdivide because a 520 m/s bullet moves ~8 m per frame.
            constexpr int kCorpseSweepSteps = 8;
            for (int sweep = 1; sweep <= kCorpseSweepSteps; ++sweep)
            {
                const glm::vec3 point = glm::mix(segmentStart, projectile.position,
                    (float)sweep / (float)kCorpseSweepSteps);
                std::string corpseId;
                int corpsePart = -1;
                glm::vec3 corpsePoint(0.0f);
                if (!RagdollModeSystem::instance().queryCorpseHitPart(
                        point, projectile.radius + 0.75f, corpseId,
                        corpsePart, corpsePoint))
                    continue;
                const glm::vec3 corpseDir = glm::length(projectile.velocity) > 0.001f
                    ? glm::normalize(projectile.velocity) : glm::vec3(0, 0, 1);
                RagdollModeSystem::instance().applyCorpseHit(
                    corpseId, corpsePart, 65, corpsePoint, corpseDir,
                    30.0f, "projectile");
                projectile.exploded = true;
                break;
            }
        }

        if (projectile.lifetime > 0.0f && projectile.age > projectile.lifetime + 1.0f)
        {
            logGrenadeEvent(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose,
                "GRENADE_CLIENT_REMOVE",
                "GRENADE_P" + std::to_string(projectile.ownerPlayerId) + "_F" + std::to_string(projectile.fireSerial) + "_J" + std::to_string(projectile.projectileId),
                "lifetime-expired",
                "age=%.6f lifetime=%.6f pos=(%.6f,%.6f,%.6f) vel=(%.6f,%.6f,%.6f) speed=%.6f predicted=%d",
                projectile.age, projectile.lifetime,
                projectile.position.x, projectile.position.y, projectile.position.z,
                projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
                glm::length(projectile.velocity), (int)projectile.predicted);
            it = ctx.networkProjectiles.erase(it);
            continue;
        }

        if (projectile.hasTargetState)
        {
            if (projectile.predicted)
            {
                // ── Predicted (owner's own): physics drives position directly ──
                // The client physics simulation is authoritative for the local
                // owner's projectile position. Do NOT blend or snap toward
                // targetStatePos — that would reset the rocket to spawn every
                // frame (targetStatePos starts at spawn and only updates when
                // the server sends a state event 150+ ms later).
                //
                // Only apply a server correction when the server state is
                // meaningfully far from the physics position AND the projectile
                // has been alive long enough that the server should have sent
                // at least one state update (i.e. targetStatePos is not just
                // the initial spawn state).
                const glm::vec3 posError = projectile.targetStatePos - projectile.position;
                const float err = glm::length(posError);
                const bool serverHasSentUpdate = projectile.targetStateTick > projectile.prevStateTick;
                if (serverHasSentUpdate && err > 4.0f)
                {
                    // Server disagrees with local physics — correct toward
                    // server state but gently (don't hard-snap the position
                    // variable, only blend renderPosition).
                    projectile.renderPosition = projectile.position + posError * 0.3f;
                    projectile.renderVelocity = projectile.velocity +
                        (projectile.targetStateVel - projectile.velocity) * 0.25f;
                    projectile.renderRotation = glm::normalize(
                        glm::slerp(projectile.rotation, projectile.targetStateRot, 0.20f));
                }
                else
                {
                    // Normal: physics position is authoritative for rendering
                    projectile.renderPosition = projectile.position;
                    projectile.renderVelocity = projectile.velocity;
                    projectile.renderRotation = projectile.rotation;
                }
            }
            else
            {
                // ── Remote: time-based interpolation between prev/target state ──
                // Advance render tick based on real elapsed time
                projectile.renderTick += (double)dt * (double)GAMEPLAY_SIMULATION_HZ;

                // Clamp render tick between prevStateTick and targetStateTick
                const double prevTick = (double)projectile.prevStateTick;
                const double tgtTick = (double)projectile.targetStateTick;
                if (projectile.renderTick < prevTick)
                    projectile.renderTick = prevTick;
                if (projectile.renderTick > tgtTick)
                    projectile.renderTick = tgtTick;

                // Compute interpolation alpha between the two bracketing states
                const double tickRange = tgtTick - prevTick;
                float alpha = 0.0f;
                if (tickRange > 0.5)
                    alpha = (float)((projectile.renderTick - prevTick) / tickRange);
                alpha = std::clamp(alpha, 0.0f, 1.0f);

                // Lerp position and velocity
                glm::vec3 rawPos = projectile.prevStatePos +
                    (projectile.targetStatePos - projectile.prevStatePos) * alpha;
                glm::vec3 rawVel = projectile.prevStateVel +
                    (projectile.targetStateVel - projectile.prevStateVel) * alpha;

                // Slerp rotation
                glm::quat rawRot = glm::slerp(projectile.prevStateRot,
                                               projectile.targetStateRot, alpha);

                // ── Ease motion filter (persistent tight-inertia integrator) ──
                const auto& cfg = NetworkingConfig::instance().data().remoteProjectileInterpolation;
                if (cfg.enabled)
                {
                    const float safeDt = std::max(dt, 0.001f);

                    if (!projectile.renderFilterSeeded)
                    {
                        projectile.renderSpring.value = rawPos;
                        projectile.renderSpring.velocity = glm::vec3(0.0f);
                        projectile.renderSpringTargetVel = rawVel;
                        projectile.renderFilterSeeded = true;
                    }
                    else
                    {
                        // Low-pass velocity feed into persistent inertia
                        const float smooth = (float)cfg.easeVelocitySmoothing;
                        projectile.renderSpringTargetVel +=
                            (rawVel - projectile.renderSpringTargetVel) * smooth;

                        // Inertia drives position
                        projectile.renderSpring.value +=
                            projectile.renderSpringTargetVel * safeDt;

                        // Gentle capped correction pulls toward exact target
                        const glm::vec3 err = rawPos - projectile.renderSpring.value;
                        const float rate = std::min(1.0f,
                            (float)cfg.easeCorrectionRate * safeDt);
                        projectile.renderSpring.value += err * rate;
                    }

                    projectile.renderPosition = projectile.renderSpring.value;
                    projectile.renderVelocity = rawVel;
                    projectile.renderRotation = rawRot;
                }
                else
                {
                    // Fallback: no motion filter, direct interpolation
                    projectile.renderPosition = rawPos;
                    projectile.renderVelocity = rawVel;
                    projectile.renderRotation = rawRot;
                }
            }
        }

        // Rotation: grenades keep integrated quaternion (tumbling); rockets face velocity
        if (projectile.weaponType != NETWORK_WEAPON_GRENADE_LAUNCHER)
        {
            const float renderSpeed = glm::length(projectile.renderVelocity);
            if (renderSpeed > 0.001f)
            {
                projectile.renderRotation = glm::rotation(
                    glm::vec3(0.0f, 0.0f, 1.0f),
                    glm::normalize(projectile.renderVelocity));
            }
        }

        spawnProjectileTrail(projectile, dt);
        recordProjectileTrailSample(projectile, dt);
        ++it;
    }
}

void mpRenderNetworkProjectiles(const MultiplayerContext& ctx, const Camera& camera)
{
    for (const ClientSmokeVolume& smoke : gSmokeVolumes) {
        // Smoke is a solid, depth-writing volume: you cannot see through it
        // from outside, and inside the camera overlay is fully opaque gray.
        const glm::vec4 smokeColor(0.5f, 0.5f, 0.5f, 1.0f);
        DebugVis::submitCameraVolumeOverlay(camera, smoke.position,
            smoke.radius, smokeColor, false);
        DebugVis::drawSolidSphere(camera, smoke.position, smoke.radius,
            smokeColor);
        if (smoke.remainingTicks > 0) {
            char label[40];
            std::snprintf(label, sizeof(label), "Smoke %.2fs",
                static_cast<float>(smoke.remainingTicks) / 60.0f);
            DebugVis::drawWorldLabel(smoke.position + glm::vec3(0.0f, 0.0f, 2.2f),
                label, glm::vec4(0.85f, 0.85f, 0.85f, 0.9f));
        }
    }
    for (const ClientFireVolume& fire : gFireVolumes) {
        // Bright orange at spawn -> dark red at expiry, alpha 0.7 -> 0.3.
        const float life = fire.totalTicks > 0
            ? std::clamp(static_cast<float>(fire.remainingTicks) /
                         static_cast<float>(fire.totalTicks), 0.0f, 1.0f)
            : 1.0f;
        const glm::vec3 hot(1.0f, 0.55f, 0.05f);
        const glm::vec3 cold(0.42f, 0.02f, 0.01f);
        const glm::vec3 color = glm::mix(cold, hot, life);
        const float alpha = glm::mix(0.3f, 0.7f, life);
        const glm::vec4 fireColor(color, alpha);
        DebugVis::submitCameraVolumeOverlay(camera, fire.position,
            fire.radius, fireColor, false);
        DebugVis::drawFilledCylinder(camera, fire.position,
            glm::vec3(0.0f, 0.0f, 1.0f), fire.radius, fire.height,
            fireColor);
        char label[40];
        std::snprintf(label, sizeof(label), "Fire %.2fs",
            static_cast<float>(fire.remainingTicks) / 60.0f);
        DebugVis::drawWorldLabel(fire.position + glm::vec3(0.0f, 0.0f, fire.height + 0.5f),
            label, glm::vec4(1.0f, 0.55f, 0.2f, 0.9f));
    }
    for (const auto& entry : ctx.networkProjectiles)
    {
        const NetworkProjectile& projectile = entry.second;
        if (projectile.exploded)
            continue;
        ProjectileVisualConfig cfg = projectileVisualConfig(projectile);
        const WeaponDefinition* fadeDef =
            projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
        if (fadeDef && cp(fadeDef, "projectileFadeEnabled", 0.0f) > 0.0f &&
            projectile.lifetime > 0.001f) {
            const float t = std::clamp(projectile.age / projectile.lifetime, 0.0f, 1.0f);
            const glm::vec3 start(
                cp(fadeDef, "projectileFadeStartR", 0.0f),
                cp(fadeDef, "projectileFadeStartG", 1.0f),
                cp(fadeDef, "projectileFadeStartB", 1.0f));
            const glm::vec3 end(
                cp(fadeDef, "projectileFadeEndR", 0.039f),
                cp(fadeDef, "projectileFadeEndG", 0.039f),
                cp(fadeDef, "projectileFadeEndB", 0.0f));
            cfg.fillColor = glm::mix(start, end, t);
            cfg.fillAlpha = glm::mix(
                cp(fadeDef, "projectileFadeStartA", 1.0f),
                cp(fadeDef, "projectileFadeEndA", 0.0f), t);
            cfg.glowColor = cfg.fillColor;
            cfg.glowAlpha = cfg.fillAlpha * 0.35f;
            cfg.outlineColor = cfg.fillColor;
        }

        // Rifle projectiles are intentionally rendered as a bright sphere from
        // the weapon definition.  This remains visible even when the texture
        // path used by the shared mesh renderer is unavailable.
        renderProjectile(camera, projectile.renderPosition, projectile.renderRotation, cfg);
        if (fadeDef) {
            const glm::vec3 lightOffset(
                cp(fadeDef, "projectileLightOffsetX", 0.0f),
                cp(fadeDef, "projectileLightOffsetY", 0.0f),
                cp(fadeDef, "projectileLightOffsetZ", 0.0f));
            DynamicLightManager::instance().updateProjectileVisualLight(
                projectile.projectileId,
                cp(fadeDef, "projectileLightEnabled", 0.0f) > 0.5f,
                projectile.renderPosition + lightOffset,
                glm::vec3(cp(fadeDef, "projectileLightColorR", 1.0f),
                          cp(fadeDef, "projectileLightColorG", 0.8f),
                          cp(fadeDef, "projectileLightColorB", 0.2f)),
                cp(fadeDef, "projectileLightIntensity", 1.0f),
                cp(fadeDef, "projectileLightRadius", 3.0f));
        }

        const WeaponDefinition* trailDef =
            projectileDefinition(projectile.weaponDefNetworkId, projectile.weaponType);
        if (projectileTrailConfigFor(trailDef).enabled)
        {
            drawProjectileLineTrail(camera, projectile, trailDef);
        }
        else if (projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE &&
            !projectile.trailHistory.empty())
        {
            const WeaponDefinition* def = trailDef;
            const float sizeMultiplier = std::clamp(
                cp(def, "projectileTrailHistorySizeMultiplier", 0.82f), 0.01f, 2.0f);
            const float darkenMultiplier = std::clamp(
                cp(def, "projectileTrailHistoryDarkenMultiplier", 0.72f), 0.0f, 1.0f);
            const float alphaMultiplier = std::clamp(
                cp(def, "projectileTrailHistoryAlphaMultiplier", 0.78f), 0.0f, 1.0f);
            const int maxSamples = std::clamp(
                (int)std::round(cp(def, "projectileTrailHistoryRenderSamples", 10.0f)),
                0, 120);
            int rendered = 0;
            float scale = sizeMultiplier;
            for (auto it = projectile.trailHistory.rbegin();
                 it != projectile.trailHistory.rend() && rendered < maxSamples; ++it)
            {
                // The newest history sample is the current position; the main
                // projectile above owns that draw, so start at the previous tick.
                if (rendered == 0 &&
                    glm::length(it->position - projectile.renderPosition) < 0.001f)
                    continue;

                ProjectileVisualConfig trailCfg = cfg;
                trailCfg.radius *= scale;
                trailCfg.length *= scale;
                trailCfg.scale *= scale;
                trailCfg.fillColor *= std::pow(darkenMultiplier,
                                               (float)(rendered + 1));
                trailCfg.fillAlpha *= std::pow(alphaMultiplier,
                                               (float)(rendered + 1));
                trailCfg.outlineEnabled = false;
                trailCfg.glowEnabled = false;
                renderProjectile(camera, it->position, projectile.renderRotation,
                                 trailCfg);
                scale *= sizeMultiplier;
                ++rendered;
            }
        }
    }
}

} // namespace MimitaNet
