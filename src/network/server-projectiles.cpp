// 08 31 2026, 17 14
/* purpose
* Authoritative server projectile spawn, simulation, damage, and replication.
* Validates projectile fire requests and owns server-created projectile state.
* Bridges server projectiles into the shared deterministic physics kernel.
* Rule: R-SERVER-PROJECTILE-01 (per-tick capsule snapshot, chunk wall-decay,
* pass-through fast-path telemetry).
* Crouched player capsules also follow docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01.
* Does NOT implement client prediction, render interpolation, or input capture.
* Does NOT own weapon definitions, ammo data, or packet schema definitions.
* Does NOT create a separate local-play projectile simulation path.
*/

#include "network/server-attack-clock.h"
#include "network/server.h"
#include "entities/player-avatar-animations.h"
#include "network/server-contact.h"
#include "network/server-gamemode.h"
#include "network/network-weapons.h"
#include "debug/structured-log.h"
#include "debug/debug-log.h"
#include "persistence/persistence-emit.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <optional>
#include <unordered_map>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "combat/projectile-simulation.h"
#include "combat/weapon-registry.h"
#include "rpg/rpg-profile-store.h"
#include "combat/weapon-runtime.h"
#include "combat/weapon-execution.h"
#include "combat/weapon-types.h"
#include "entities/actor-body.h"
#include "config/actor-collision-config.h"
#include "npc/npc-difficulty-config.h"
#include "physics/movement/movement-step.h"
#include "physics/movement/crouch-capsule.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/collision-aabb-tree.h"
#include "physics/physical-entity.h"
#include "impact/impact-system.h"

namespace MimitaNet {
namespace {

ServerProjectilePerfStats gProjectilePerf;
static std::unordered_map<uint32_t, uint32_t> sLastDeathballWallLogTick;

struct ProjectileIterationTimer
{
    uint32_t projectileId = 0;
    double& worstMs;
    uint32_t& worstProjectileId;
    std::chrono::steady_clock::time_point started;

    ProjectileIterationTimer(uint32_t id, double& worst,
                             uint32_t& worstId)
        : projectileId(id), worstMs(worst), worstProjectileId(worstId),
          started(std::chrono::steady_clock::now())
    {
    }

    ~ProjectileIterationTimer()
    {
        const double elapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        if (elapsedMs > worstMs)
        {
            worstMs = elapsedMs;
            worstProjectileId = projectileId;
        }
    }
};

// ── ProjectileConfig and helpers (anonymous, file-local) ─────────────

bool projectileIsSleeping(const ServerProjectile& projectile)
{
    return projectile.worldTouched &&
        glm::length(projectile.velocity) <= 0.0001f &&
        glm::length(projectile.angularVelocity) <= 0.0001f;
}

} // anonymous namespace

ServerProjectilePerfStats consumeServerProjectilePerfStats()
{
    ServerProjectilePerfStats out = gProjectilePerf;
    const uint32_t active = gProjectilePerf.activeProjectiles;
    const uint32_t moving = gProjectilePerf.movingProjectiles;
    const uint32_t sleeping = gProjectilePerf.sleepingProjectiles;
    gProjectilePerf = ServerProjectilePerfStats{};
    gProjectilePerf.activeProjectiles = active;
    gProjectilePerf.movingProjectiles = moving;
    gProjectilePerf.sleepingProjectiles = sleeping;
    return out;
}

// ── Broadphase: gather candidate triangle indices intersecting an AABB ──
// (declared in server.h)
void gatherHeadlessTrianglesForAABB(
    const HeadlessWorld& world,
    const AABB& queryBounds,
    float expansion,
    std::vector<int>& out)
{
    const auto isHidden = [&world](int index) {
        return index >= 0 && (size_t)index < world.solidIds.size() &&
            world.solidIds[(size_t)index] == kRemovedCollisionSolidId;
    };
    if (world.collisionChunks.empty() || world.collisionChunkSize <= 0.001f)
    {
        // Fallback: scan all triangles (no acceleration structure)
        for (int i = 0; i < (int)world.triangles.size(); ++i)
        {
            if (isHidden(i))
                continue;
            AABB tb = makeTriangleAABB(world.triangles[i]);
            tb.min -= glm::vec3(expansion);
            tb.max += glm::vec3(expansion);
            if (overlaps(queryBounds, tb))
                out.push_back(i);
        }
        return;
    }

    glm::ivec3 c0 = collisionChunkCoord(queryBounds.min - glm::vec3(expansion), world.collisionChunkSize);
    glm::ivec3 c1 = collisionChunkCoord(queryBounds.max + glm::vec3(expansion), world.collisionChunkSize);

    // Clamp cell range
    constexpr int MAX_CELLS = 100;
    int64_t cellsX = (int64_t)c1.x - (int64_t)c0.x + 1;
    int64_t cellsY = (int64_t)c1.y - (int64_t)c0.y + 1;
    int64_t cellsZ = (int64_t)c1.z - (int64_t)c0.z + 1;
    if (cellsX > MAX_CELLS) { c1.x = c0.x + MAX_CELLS - 1; cellsX = MAX_CELLS; }
    if (cellsY > MAX_CELLS) { c1.y = c0.y + MAX_CELLS - 1; cellsY = MAX_CELLS; }
    if (cellsZ > MAX_CELLS) { c1.z = c0.z + MAX_CELLS - 1; cellsZ = MAX_CELLS; }

    // Thread-local dedup generation counter
    thread_local std::vector<uint32_t> s_gen;
    thread_local uint32_t s_curGen = 0;
    s_curGen++;
    if (s_curGen == 0) { s_gen.assign(world.triangles.size(), 0); s_curGen = 1; }
    if (s_gen.size() != world.triangles.size())
        s_gen.assign(world.triangles.size(), 0);

    // Expand by `expansion` for sub-cell selection so triangles in the overlap
    // filter's expanded zone are never missed.
    AABB subQuery = queryBounds;
    subQuery.min -= glm::vec3(expansion);
    subQuery.max += glm::vec3(expansion);

    auto visitTri = [&](int triIdx) {
        if (triIdx < 0 || triIdx >= (int)world.triangles.size())
            return;
        if (isHidden(triIdx))
            return;
        if (s_gen[triIdx] == s_curGen)
            return;
        s_gen[triIdx] = s_curGen;

        AABB tb = makeTriangleAABB(world.triangles[triIdx]);
        tb.min -= glm::vec3(expansion);
        tb.max += glm::vec3(expansion);
        if (overlaps(queryBounds, tb))
            out.push_back(triIdx);
    };

    for (int x = c0.x; x <= c1.x; ++x)
    for (int y = c0.y; y <= c1.y; ++y)
    for (int z = c0.z; z <= c1.z; ++z)
    {
        glm::ivec3 chunkCoord(x, y, z);
        auto it = world.collisionChunks.find(chunkCoord);
        if (it == world.collisionChunks.end())
            continue;

        auto subIt = world.collisionSubGrids.find(chunkCoord);
        if (subIt != world.collisionSubGrids.end() && subIt->second.subSize > 0.001f)
        {
            const float cs = world.collisionChunkSize;
            const float subSize = subIt->second.subSize;
            const int subdiv = std::max(1, (int)std::floor(cs / subSize + 0.5f));
            const glm::vec3 chunkMin((float)chunkCoord.x * cs, (float)chunkCoord.y * cs, (float)chunkCoord.z * cs);
            glm::ivec3 s0((int)std::floor((subQuery.min.x - chunkMin.x) / subSize),
                          (int)std::floor((subQuery.min.y - chunkMin.y) / subSize),
                          (int)std::floor((subQuery.min.z - chunkMin.z) / subSize));
            glm::ivec3 s1((int)std::floor((subQuery.max.x - chunkMin.x) / subSize),
                          (int)std::floor((subQuery.max.y - chunkMin.y) / subSize),
                          (int)std::floor((subQuery.max.z - chunkMin.z) / subSize));
            s0 = glm::clamp(s0, glm::ivec3(0), glm::ivec3(subdiv - 1));
            s1 = glm::clamp(s1, glm::ivec3(0), glm::ivec3(subdiv - 1));
            for (int sx = s0.x; sx <= s1.x; ++sx)
            for (int sy = s0.y; sy <= s1.y; ++sy)
            for (int sz = s0.z; sz <= s1.z; ++sz)
            {
                auto scIt = subIt->second.cells.find(glm::ivec3(sx, sy, sz));
                if (scIt == subIt->second.cells.end())
                    continue;
                for (int triIdx : scIt->second)
                    visitTri(triIdx);
            }
        }
        else
        {
            for (int triIdx : it->second)
                visitTri(triIdx);
        }
    }

    // Large triangles that exceeded per-chunk limit
    for (int triIdx : world.collisionLargeTriangles)
    {
        if (triIdx < 0 || triIdx >= (int)world.triangles.size())
            continue;
        if (isHidden(triIdx))
            continue;
        if (s_gen[triIdx] == s_curGen)
            continue;
        s_gen[triIdx] = s_curGen;

        AABB tb = makeTriangleAABB(world.triangles[triIdx]);
        tb.min -= glm::vec3(expansion);
        tb.max += glm::vec3(expansion);
        if (overlaps(queryBounds, tb))
            out.push_back(triIdx);
    }
}

struct ProjectileConfig
{
    float speed = 0.0f;
    float lifetime = 5.0f;
    float radius = 0.3f;
    float splashRadius = 8.0f;
    float splashDamage = 150.0f;
    // Negative keeps the legacy exponential curve. A non-negative value is the
    // damage at the splash edge and enables the center->edge interpolation used
    // by frag grenades (1000 center / 25 edge).
    float splashEdgeDamage = -1.0f;
    float splashExponent = 2.0f;
    float knockbackStrength = 160.0f;
    float selfKnockbackMultiplier = 1.0f;
    float selfDamageMultiplier = 1.0f;
    float fireDelay = 1.0f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    float upBias = 0.0f;
    float armingDistance = 0.3f;
    float armingTime = 0.0f;
    int maxBounceCount = 0;
    float minBounceSpeed = 0.0f;
    float angularDrag = 0.0f;
    float angularSpeed = 6.0f;
    bool splashLineOfSight = true;
};

std::optional<ProjectileConfig> projectileConfigFromDefinition(
    const WeaponDefinition& def,
    uint8_t weapon)
{
    ProjectileConfig cfg;
    cfg.speed = def.projectileSpeed > 0.0f ? def.projectileSpeed : 40.0f;
    cfg.radius = def.projectileRadius > 0.0f ? def.projectileRadius : 0.3f;
    cfg.fireDelay = def.fireDelay > 0.0f ? def.fireDelay : 1.0f;

    auto cp = [&](const char* key, float fallback) -> float {
        auto it = def.customParams.find(key);
        return it != def.customParams.end() ? it->second : fallback;
    };

    // Grenades own their fuse in grenade_effect.fuse_ticks. Non-grenade
    // projectiles keep the legacy custom_params.fuseTime behavior.
    cfg.lifetime = weaponGrenadeTimingConfigured(def)
        ? weaponGrenadeFuseSeconds(def)
        : cp("fuseTime", def.projectileLifetime > 0.0f ? def.projectileLifetime : 5.0f);

    cfg.splashRadius = cp("splashRadius", 8.0f);
    cfg.splashDamage = cp("rocketDirectDamage", 150.0f);
    cfg.splashEdgeDamage = cp("splashEdgeDamage", -1.0f);
    cfg.splashExponent = cp("splashExponent", 2.0f);
    cfg.knockbackStrength = cp("knockbackStrength", 160.0f);
    cfg.selfKnockbackMultiplier = cp("selfKnockbackMultiplier", 1.0f);
    cfg.selfDamageMultiplier = std::max(0.0f, cp("selfDamageMultiplier", 1.0f));
    cfg.gravity = cp("gravity", 20.0f);
    cfg.drag = cp("drag", 0.15f);
    cfg.restitution = cp("bounceRestitution", 0.35f);
    cfg.friction = cp("bounceFriction", 0.5f);
    cfg.upBias = cp("upBias", 4.0f);
    cfg.armingDistance = cp("armingDistance", 2.0f);
    cfg.armingTime = cp("armingTime", 0.0f);
    cfg.maxBounceCount = (int)cp("maxBounceCount", 10.0f);
    cfg.minBounceSpeed = cp("minBounceSpeed", 0.1f);
    cfg.angularDrag = cp("angularDrag", 0.3f);
    cfg.angularSpeed = cp("angSpeed", 6.0f);
    cfg.splashLineOfSight = cp("splashLineOfSight", 1.0f) > 0.0f;

    bool valid = true;
    if (cfg.speed <= 0.0f || !std::isfinite(cfg.speed))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID speed=%.2f\n", networkWeaponTypeName(weapon), cfg.speed); valid = false; }
    if (cfg.radius <= 0.0f || !std::isfinite(cfg.radius))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID radius=%.2f\n", networkWeaponTypeName(weapon), cfg.radius); valid = false; }
    if (cfg.lifetime <= 0.0f || !std::isfinite(cfg.lifetime))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID lifetime=%.2f\n", networkWeaponTypeName(weapon), cfg.lifetime); valid = false; }
    if (!std::isfinite(cfg.gravity))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID gravity=%.2f\n", networkWeaponTypeName(weapon), cfg.gravity); valid = false; }
    if (!std::isfinite(cfg.drag))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID drag=%.2f\n", networkWeaponTypeName(weapon), cfg.drag); valid = false; }
    if (!std::isfinite(cfg.restitution))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID restitution=%.2f\n", networkWeaponTypeName(weapon), cfg.restitution); valid = false; }
    if (!std::isfinite(cfg.friction))
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID friction=%.2f\n", networkWeaponTypeName(weapon), cfg.friction); valid = false; }
    if (!std::isfinite(cfg.splashRadius) || cfg.splashRadius < 0.0f)
    { printf("[PROJECTILE CONFIG] weapon=%s INVALID splashRadius=%.2f\n", networkWeaponTypeName(weapon), cfg.splashRadius); valid = false; }

    if (!valid)
        return std::nullopt;

    printf("[PROJECTILE CONFIG] weapon=%s speed=%.2f radius=%.2f fireDelay=%.2f "
           "lifetime=%.2f splashRadius=%.2f splashDamage=%.2f gravity=%.2f "
           "drag=%.2f restitution=%.2f friction=%.2f upBias=%.2f "
           "armingDistance=%.2f maxBounce=%d minBounceSpeed=%.2f "
           "angularDrag=%.2f source=weapon-definition\n",
           networkWeaponTypeName(weapon),
           cfg.speed, cfg.radius, cfg.fireDelay,
           cfg.lifetime, cfg.splashRadius, cfg.splashDamage, cfg.gravity,
           cfg.drag, cfg.restitution, cfg.friction, cfg.upBias,
           cfg.armingDistance, cfg.maxBounceCount, cfg.minBounceSpeed,
           cfg.angularDrag);
    return cfg;
}

namespace {

bool finiteVec(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// One damage curve for both players and NPCs. The edge value is optional so
// rockets keep their legacy exponential falloff while frag can author 1000
// center / 25 edge.
float splashDamageAt(const ProjectileConfig& cfg, float dist)
{
    const float radius = std::max(0.001f, cfg.splashRadius);
    const float t = std::clamp(dist / radius, 0.0f, 1.0f);
    if (cfg.splashEdgeDamage >= 0.0f)
        return cfg.splashEdgeDamage +
            (cfg.splashDamage - cfg.splashEdgeDamage) *
            std::pow(1.0f - t, std::max(0.01f, cfg.splashExponent));
    return cfg.splashDamage *
        std::exp(-std::pow(t, 2.0f) * cfg.splashExponent);
}

float splashDamageAt(const ServerProjectile& projectile, float dist)
{
    const float radius = std::max(0.001f, projectile.splashRadius);
    const float t = std::clamp(dist / radius, 0.0f, 1.0f);
    if (projectile.splashEdgeDamage >= 0.0f)
        return projectile.splashEdgeDamage +
            (projectile.splashDamage - projectile.splashEdgeDamage) *
            std::pow(1.0f - t, std::max(0.01f, projectile.splashExponent));
    return projectile.splashDamage *
        std::exp(-std::pow(t, 2.0f) * projectile.splashExponent);
}

template <typename Packet>
void broadcastPacket(SOCKET sock,
                     const std::unordered_map<uint32_t, ServerPlayer>& players,
                     const Packet& packet,
                     uint64_t& totalPacketsOut,
                     uint32_t exceptPlayerId = 0)
{
    for (const auto& playerEntry : players)
    {
        if (exceptPlayerId != 0 && playerEntry.first == exceptPlayerId)
            continue; // skip the shooter so it never sees the server's copy of its own projectile
        serverSendToPlayer(sock, playerEntry.second, &packet, sizeof(packet));
        ++totalPacketsOut;
    }
}

void fillProjectilePose(ProjectileSpawnEventPacket& packet, const ServerProjectile& projectile)
{
    packet.projectileId = projectile.id;
    packet.ownerPlayerId = projectile.ownerPlayerId;
    packet.fireSerial = projectile.fireSerial;
    packet.weapon = projectile.weaponType;
    packet.weaponDefNetworkId = projectile.weaponDefNetworkId;
    packet.posX = projectile.position.x;
    packet.posY = projectile.position.y;
    packet.posZ = projectile.position.z;
    packet.velX = projectile.velocity.x;
    packet.velY = projectile.velocity.y;
    packet.velZ = projectile.velocity.z;
    packet.rotX = projectile.rotation.x;
    packet.rotY = projectile.rotation.y;
    packet.rotZ = projectile.rotation.z;
    packet.rotW = projectile.rotation.w;
    packet.angVelX = projectile.angularVelocity.x;
    packet.angVelY = projectile.angularVelocity.y;
    packet.angVelZ = projectile.angularVelocity.z;
    packet.spawnTick = projectile.spawnTick;
    packet.lifetime = projectile.lifetime;
    packet.radius = projectile.radius;
}

void broadcastProjectileState(SOCKET sock,
                              const std::unordered_map<uint32_t, ServerPlayer>& players,
                              const ServerProjectile& projectile,
                              uint32_t tick,
                              uint64_t& totalPacketsOut)
{
    ProjectileStateEventPacket packet{};
    packet.header.type = PACKET_PROJECTILE_STATE_EVENT;
    packet.header.tick = tick;
    packet.projectileId = projectile.id;
    packet.weapon = projectile.weaponType;
    packet.weaponDefNetworkId = projectile.weaponDefNetworkId;
    packet.posX = projectile.position.x;
    packet.posY = projectile.position.y;
    packet.posZ = projectile.position.z;
    packet.velX = projectile.velocity.x;
    packet.velY = projectile.velocity.y;
    packet.velZ = projectile.velocity.z;
    packet.rotX = projectile.rotation.x;
    packet.rotY = projectile.rotation.y;
    packet.rotZ = projectile.rotation.z;
    packet.rotW = projectile.rotation.w;
    packet.angVelX = projectile.angularVelocity.x;
    packet.angVelY = projectile.angularVelocity.y;
    packet.angVelZ = projectile.angularVelocity.z;
    packet.age = projectile.age;
    packet.ownerPlayerId = projectile.ownerPlayerId;
    packet.fireSerial = projectile.fireSerial;
    gProjectilePerf.correctionPackets += players.size();
    gProjectilePerf.correctionBytes += players.size() * sizeof(packet);
    // Never send the server's state of a projectile back to its OWNER — the
    // shooter's client simulates its own rocket/grenade, so receiving the
    // server copy here is what caused the "two rockets" duplicate on badconn.
    broadcastPacket(sock, players, packet, totalPacketsOut, projectile.ownerPlayerId);
}

glm::vec3 playerDamageCenter(const ServerPlayer& player)
{
    return player.pos + glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT * 0.25f);
}

// One per-tick actor capsule snapshot shared by every projectile step. Actor
// positions change once per server tick, so rebuilding them per projectile per
// substep was pure repetition (24 actors x 12 steps).
struct CachedActorCapsule {
    SweptPlayerCapsule cap;
    int team = -1;
    bool isPlayer = false;
};

class ServerProjectileWorldView final : public CollisionWorldView
{
public:
    ServerProjectileWorldView(const HeadlessWorld& world,
                              const std::unordered_map<uint32_t, ServerPlayer>& players,
                              const std::unordered_map<uint32_t, ServerNpc>& npcs,
                              uint32_t ownerPlayerId,
                              uint32_t ownerNpcId,
                              bool skipOwner,
                              uint32_t targetTick = 0,
                              int ownerTeam = -1)
        : mWorld(world),
          mPlayers(players),
          mNpcs(npcs),
          mOwnerPlayerId(ownerPlayerId),
          mOwnerNpcId(ownerNpcId),
          mSkipOwner(skipOwner),
          mTargetTick(targetTick),
          mOwnerTeam(ownerTeam)
    {
    }

    void queryTrianglesSwept(const glm::vec3& from,
                             const glm::vec3& to,
                             float radius,
                             std::vector<int>& outIndices) const override
    {
        AABB queryBounds;
        queryBounds.min = glm::min(from, to) - glm::vec3(radius);
        queryBounds.max = glm::max(from, to) + glm::vec3(radius);
        gatherHeadlessTrianglesForAABB(mWorld, queryBounds,
                                       radius * 0.1f, outIndices);
        std::sort(outIndices.begin(), outIndices.end());
        outIndices.erase(std::unique(outIndices.begin(), outIndices.end()),
                         outIndices.end());
    }

    const CollisionTriangle& triangleAt(int index) const override
    {
        return mWorld.triangles[(size_t)index];
    }

    int triangleCount() const override
    {
        return (int)mWorld.triangles.size();
    }

    bool pointInsideSolidCell(const glm::vec3& point) const override
    {
        if (mWorld.collisionChunkSize <= 0.001f)
            return false;
        const glm::ivec3 cell =
            collisionChunkCoord(point, mWorld.collisionChunkSize);
        auto it = mWorld.collisionChunks.find(cell);
        return it != mWorld.collisionChunks.end() && !it->second.empty();
    }

    void queryPlayerCapsulesSwept(const glm::vec3& from,
                                  const glm::vec3& to,
                                  float radius,
                                  std::vector<SweptPlayerCapsule>& out) const override
    {
        AABB projectileBounds;
        projectileBounds.min = glm::min(from, to) - glm::vec3(radius);
        projectileBounds.max = glm::max(from, to) + glm::vec3(radius);

        const auto capsuleBoundsOf = [](const SweptPlayerCapsule& cap) {
            AABB b;
            b.min = glm::min(cap.a, cap.b) - glm::vec3(cap.radius);
            b.max = glm::max(cap.a, cap.b) + glm::vec3(cap.radius);
            return b;
        };

        // Build the per-tick snapshot once. Key 0 means "current positions" and
        // is not cached because the caller may be client prediction.
        static thread_local uint32_t cachedTick = 0xFFFFFFFFu;
        static thread_local const void* cachedPlayers = nullptr;
        static thread_local const void* cachedNpcs = nullptr;
        static thread_local std::vector<CachedActorCapsule> cachedCapsules;
        if (mTargetTick != 0 &&
            (cachedTick != mTargetTick || cachedPlayers != &mPlayers ||
             cachedNpcs != &mNpcs))
        {
            cachedTick = mTargetTick;
            cachedPlayers = &mPlayers;
            cachedNpcs = &mNpcs;
            cachedCapsules.clear();
            cachedCapsules.reserve(mPlayers.size() + mNpcs.size());

            for (const auto& entry : mPlayers)
            {
                const ServerPlayer& player = entry.second;
                if (player.dead)
                    continue;
                CachedActorCapsule cached{};
                cached.isPlayer = true;
                cached.team = player.matchTeam;
                cached.cap.playerId = player.id;
                cached.cap.spawnGeneration = player.spawnGeneration;
                glm::vec3 targetPos = player.pos;
                getPositionAtTick(player, mTargetTick, targetPos);
                const bool crouching =
                    (player.inputStateFlags & NET_STATE_CROUCHING) != 0;
                const float crouchScale = crouching
                    ? animationRuntimeSettings().crouchHeightScale : 1.0f;
                const int anchorMode = crouching
                    ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
                const ActorCollisionProfile& profile =
                    ActorCollisionConfig::instance().profileFor(player.actorPresetId);
                const float actorScale = std::max(player.sizeScale, 0.001f);
                const float standingHeight = profile.capsuleHeightM * actorScale;
                const float radius = profile.capsuleRadiusM * actorScale;
                const Capsule shape = makeCrouchAnchoredCapsule(
                    targetPos, standingHeight, radius,
                    crouchScale, anchorMode);
                cached.cap.a = shape.a;
                cached.cap.b = shape.b;
                cached.cap.radius = shape.r;
                const float bottom = std::min(shape.a.z, shape.b.z) - shape.r;
                const float top = std::max(shape.a.z, shape.b.z) + shape.r;
                const float centerZ = (shape.a.z + shape.b.z) * 0.5f;
                const float expectedAnchorZ = anchorMode == 1
                    ? targetPos.z - standingHeight * 0.5f
                    : anchorMode == 2
                        ? targetPos.z
                        : targetPos.z + standingHeight * 0.5f;
                const float actualAnchorZ = anchorMode == 1 ? bottom
                    : anchorMode == 2 ? centerZ : top;
                const std::uint64_t signature =
                    (static_cast<std::uint64_t>(player.spawnGeneration) << 32) |
                    (static_cast<std::uint64_t>(anchorMode) << 1) |
                    static_cast<std::uint64_t>(crouching);
                static thread_local std::unordered_map<std::uint32_t, std::uint64_t>
                    lastCrouchCapsuleSignature;
                const auto previous = lastCrouchCapsuleSignature.find(player.id);
                if (crouching && (previous == lastCrouchCapsuleSignature.end() ||
                                  previous->second != signature)) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "crouch.capsule", "server",
                        "authoritative projectile crouch capsule anchor",
                        mTargetTick,
                        {{"actor_id", player.id},
                         {"spawn_generation", player.spawnGeneration},
                         {"crouching", true}, {"authority", "server_projectile"},
                         {"anchor_mode", anchorMode},
                         {"capsule_center_z", centerZ},
                         {"capsule_bottom_z", bottom}, {"capsule_top_z", top},
                         {"capsule_height_m", (shape.b.z - shape.a.z) + shape.r * 2.0f},
                         {"anchor_error_m", std::abs(actualAnchorZ - expectedAnchorZ)}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                lastCrouchCapsuleSignature[player.id] = signature;
                cachedCapsules.push_back(cached);
            }

            for (const auto& entry : mNpcs)
            {
                const ServerNpc& npc = entry.second;
                if (npc.health <= 0)
                    continue;
                CachedActorCapsule cached{};
                cached.isPlayer = false;
                cached.team = npc.matchTeam;
                cached.cap.playerId = npc.entityId;
                cached.cap.spawnGeneration = 0;
                glm::vec3 targetPos = npc.pos;
                getNpcPositionAtTick(npc, mTargetTick, targetPos);
                cached.cap.a = targetPos + glm::vec3(
                    0.0f, 0.0f, -PLAYER_HEIGHT * 0.5f + PLAYER_RADIUS);
                cached.cap.b = targetPos + glm::vec3(
                    0.0f, 0.0f, PLAYER_HEIGHT * 0.5f - PLAYER_RADIUS);
                cached.cap.radius = PLAYER_RADIUS;
                cachedCapsules.push_back(cached);
            }
        }

        const auto appendIfEligible = [&](const CachedActorCapsule& cached) {
            if (cached.isPlayer)
            {
                if (mSkipOwner && cached.cap.playerId == mOwnerPlayerId)
                    return;
                // Team-based friendly fire filtering: skip friendly players.
                if (!serverFriendlyFireEnabled() && mOwnerTeam >= 0 &&
                    cached.team >= 0 && mOwnerTeam == cached.team)
                    return;
            }
            else if (mSkipOwner && cached.cap.playerId == mOwnerNpcId)
            {
                return;
            }
            if (overlaps(projectileBounds, capsuleBoundsOf(cached.cap)))
                out.push_back(cached.cap);
        };

        if (mTargetTick != 0)
        {
            for (const CachedActorCapsule& cached : cachedCapsules)
                appendIfEligible(cached);
        }
        else
        {
            // Client/prediction path: no tick key, build current capsules.
            for (const auto& entry : mPlayers)
            {
                const ServerPlayer& player = entry.second;
                if (player.dead)
                    continue;
                CachedActorCapsule cached{};
                cached.isPlayer = true;
                cached.team = player.matchTeam;
                cached.cap.playerId = player.id;
                cached.cap.spawnGeneration = player.spawnGeneration;
                const bool crouching =
                    (player.inputStateFlags & NET_STATE_CROUCHING) != 0;
                const float crouchScale = crouching
                    ? animationRuntimeSettings().crouchHeightScale : 1.0f;
                const int anchorMode = crouching
                    ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
                const ActorCollisionProfile& profile =
                    ActorCollisionConfig::instance().profileFor(player.actorPresetId);
                const float actorScale = std::max(player.sizeScale, 0.001f);
                const Capsule shape = makeCrouchAnchoredCapsule(
                    player.pos, profile.capsuleHeightM * actorScale,
                    profile.capsuleRadiusM * actorScale,
                    crouchScale, anchorMode);
                cached.cap.a = shape.a;
                cached.cap.b = shape.b;
                cached.cap.radius = shape.r;
                appendIfEligible(cached);
            }
            for (const auto& entry : mNpcs)
            {
                const ServerNpc& npc = entry.second;
                if (npc.health <= 0)
                    continue;
                CachedActorCapsule cached{};
                cached.isPlayer = false;
                cached.team = npc.matchTeam;
                cached.cap.playerId = npc.entityId;
                cached.cap.a = npc.pos + glm::vec3(
                    0.0f, 0.0f, -PLAYER_HEIGHT * 0.5f + PLAYER_RADIUS);
                cached.cap.b = npc.pos + glm::vec3(
                    0.0f, 0.0f, PLAYER_HEIGHT * 0.5f - PLAYER_RADIUS);
                cached.cap.radius = PLAYER_RADIUS;
                appendIfEligible(cached);
            }
        }

        std::sort(out.begin(), out.end(),
                  [](const SweptPlayerCapsule& a, const SweptPlayerCapsule& b) {
                      if (a.playerId != b.playerId)
                          return a.playerId < b.playerId;
                      return a.spawnGeneration < b.spawnGeneration;
                  });
    }

    void queryEntityTrianglesSwept(const glm::vec3& from,
                                   const glm::vec3& to,
                                   float radius,
                                   std::vector<SweptEntityTriangle>& out) const override
    {
        AABB queryBounds;
        queryBounds.min = glm::min(from, to) - glm::vec3(radius);
        queryBounds.max = glm::max(from, to) + glm::vec3(radius);

        static thread_local std::vector<int> triHits;
        for (const PhysicalEntity& entity : PhysicalEntitySystem::instance().entities())
        {
            if (entity.localTriangles.empty())
                continue;
            // Cheap reject: transform the entity centre and compare against a
            // padded sphere radius derived from its half extents.
            const glm::vec3 centre(entity.transform[3]);
            const float entityRadius = glm::length(entity.halfExtents) + radius + 0.05f;
            const glm::vec3 closest = glm::clamp(centre, queryBounds.min, queryBounds.max);
            if (glm::length(centre - closest) > entityRadius)
                continue;

            // localTriangles already holds the destructible surface once cut.
            // Reuse the shared cached world expansion + AABB tree so a sweep
            // near a cut crate transforms and indexes the surface once per
            // geometry revision instead of once per substep.
            const EntitySurfaceCacheView view = cachedEntitySurface(entity);
            triHits.clear();
            view.tree->query(queryBounds, triHits);
            // Restore local-triangle order so the deterministic first-hit
            // tie-break stays identical to the previous linear scan.
            std::sort(triHits.begin(), triHits.end());
            for (int idx : triHits)
            {
                SweptEntityTriangle swept;
                swept.entityId = entity.id;
                swept.triangle = view.meshCache->triangles[idx];
                out.push_back(swept);
            }
        }
    }

private:
    const HeadlessWorld& mWorld;
    const std::unordered_map<uint32_t, ServerPlayer>& mPlayers;
    const std::unordered_map<uint32_t, ServerNpc>& mNpcs;
    uint32_t mOwnerPlayerId = 0;
    uint32_t mOwnerNpcId = 0;
    bool mSkipOwner = false;
    uint32_t mTargetTick = 0;
    int mOwnerTeam = -1;  // -1 = no team, 0 = red, 1 = blue
};

ProjectilePhysicsState makePhysicsState(const ServerProjectile& projectile)
{
    ProjectilePhysicsState state;
    state.position = projectile.position;
    state.velocity = projectile.velocity;
    state.rotation = projectile.rotation;
    state.angularVelocity = projectile.angularVelocity;
    state.age = projectile.age;
    state.bounceCount = projectile.bounceCount;
    state.exploded = projectile.exploded;
    state.sleeping = projectileIsSleeping(projectile);
    return state;
}

ProjectilePhysicsConfig makePhysicsConfig(const ServerProjectile& projectile)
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

void applyPhysicsState(ServerProjectile& projectile,
                       const ProjectilePhysicsState& state)
{
    projectile.position = state.position;
    projectile.velocity = state.velocity;
    projectile.rotation = state.rotation;
    projectile.angularVelocity = state.angularVelocity;
    projectile.age = state.age;
    projectile.bounceCount = state.bounceCount;
}

void explodeProjectile(SOCKET sock,
                       const HeadlessWorld& world,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       ServerProjectile& projectile,
                       const glm::vec3& position,
                       const glm::vec3& surfaceNormal,
                       const char* impactType,
                       uint32_t directTargetId,
                       uint32_t tick,
                       uint32_t targetTick,
                       uint64_t& totalPacketsOut)
{
    if (projectile.exploded)
        return;
    projectile.exploded = true;
    projectile.position = position;

    // Named grenades leave their configured persistent area effect at the
    // authoritative detonation point. Frag has no area effect and is a no-op.
    if (const std::string* grenadeId = weaponIdForDefNetworkId(projectile.weaponDefNetworkId)) {
        const auto& mode = serverGamemodeState();
        const uint32_t ownerActorId = projectile.ownerPlayerId != 0
            ? projectile.ownerPlayerId : projectile.ownerNpcId;
        const auto teamIt = mode.matchTeams.find(ownerActorId);
        const int ownerTeam = teamIt != mode.matchTeams.end() ? teamIt->second : -1;
        serverSpawnGrenadeAreaEffect(*grenadeId, ownerActorId, ownerTeam, position);
        // Frag has no lingering damage volume, but NPCs still need a short
        // hazard marker so they run out of the blast area. This deals no damage.
        if (*grenadeId == "frag") {
            serverSpawnAreaEffect(AreaEffectKind::Danger, ownerActorId, ownerTeam,
                position, projectile.splashRadius, 0.0f, /*durationTicks=*/30,
                0, 1, false);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.frag.blast", std::to_string(projectile.id),
                "terminal", tick,
                nlohmann::json{{"projectile", projectile.id},
                               {"radius_m", projectile.splashRadius},
                               {"center_damage", projectile.splashDamage},
                               {"edge_damage", projectile.splashEdgeDamage},
                               {"damage_ticks", 1}});
        }
    }

    ProjectileExplodeEventPacket packet{};
    packet.header.type = PACKET_PROJECTILE_EXPLODE_EVENT;
    packet.header.tick = tick;
    packet.eventId = nextReliableGameplayEventId();
    packet.projectileId = projectile.id;
    packet.ownerPlayerId = projectile.ownerPlayerId;
    packet.fireSerial = projectile.fireSerial;
    packet.weapon = projectile.weaponType;
    packet.weaponDefNetworkId = projectile.weaponDefNetworkId;
    packet.posX = position.x;
    packet.posY = position.y;
    packet.posZ = position.z;
    packet.normalX = surfaceNormal.x;
    packet.normalY = surfaceNormal.y;
    packet.normalZ = surfaceNormal.z;
    // The terminal packet already carries two reserved bytes. Preserve whether
    // this contact was a validated world collision so clients never infer a
    // decal anchor from an actor hit or an in-air/lifetime explosion.
    packet.reserved[0] = std::strcmp(impactType, "world") == 0 ? 1 : 0;
    const bool directBullet = projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE;
    packet.radius = directBullet ? 0.0f : projectile.splashRadius;

    if (!directBullet && projectile.splashRadius > 0.0f)
    {
        const std::string* weaponId =
            weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
        const WeaponDefinition* def = weaponId
            ? WeaponRegistry::instance().get(*weaponId) : nullptr;
        const float mass = def ? def->resolvedWorldImpactMassKg() : 0.02f;
        const float speed = def
            ? std::max(glm::length(projectile.velocity),
                       def->resolvedWorldImpactSpeedMps())
            : glm::length(projectile.velocity);
        const float energy = 0.5f * mass * speed * speed;
        submitExplosionWorldImpacts(
            world, position, projectile.splashRadius, energy, mass,
            def ? def->resolvedWorldImpactRadiusM() : 0.01f,
            def ? def->resolvedWorldImpactPenetrationM() : 0.0f,
            projectile.id, tick);
    }

    // The projectile rifle uses the same direct damage/knockback contract as
    // revolver and shotgun hitscan, but keeps the projectile's travel and
    // fixed-tick collision. It is a bullet terminal, not an explosion.
    if (directBullet)
    {
        const std::string* weaponId =
            weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
        const WeaponDefinition* def = weaponId
            ? WeaponRegistry::instance().get(*weaponId) : nullptr;
        if (!def)
            def = WeaponRegistry::instance().get("projectile_rifle");
        const float impactSpeed = glm::length(projectile.velocity);
        const float referenceSpeed = def
            ? def->resolvedWorldImpactSpeedMps() : impactSpeed;
        const float mass = def ? def->resolvedWorldImpactMassKg() : 0.02f;
        const float impactEnergy = 0.5f * mass * impactSpeed * impactSpeed;
        const float referenceEnergy = 0.5f * mass * referenceSpeed * referenceSpeed;
        const float energyScale = referenceEnergy > 1e-6f
            ? impactEnergy / referenceEnergy : 1.0f;
        // Classify the projectile impact into the shared six-part body so
        // limbs can take damage and expose their meat/bone layers. The
        // projectile kernel returns a point, not a part, so use the victim's
        // local height/lateral offset. This is intentionally conservative and
        // never expands the hit volume.
        ActorBodyPart bodyPart = ActorBodyPart::Unknown;
        glm::vec3 victimBase(0.0f);
        bool haveVictim = false;
        auto playerIt = players.find(directTargetId);
        if (playerIt != players.end()) {
            victimBase = playerIt->second.pos;
            haveVictim = true;
        } else {
            auto npcIt = npcs.find(directTargetId);
            if (npcIt != npcs.end()) {
                victimBase = npcIt->second.pos;
                haveVictim = true;
            }
        }
        if (haveVictim) {
            const glm::vec3 local = position - victimBase;
            const float height = local.z;
            const glm::vec3 flat(local.x, local.y, 0.0f);
            const float radial = glm::length(flat);
            const glm::vec3 up(0.0f, 0.0f, 1.0f);
            const glm::vec3 shotDir = glm::length(projectile.velocity) > 0.001f
                ? glm::normalize(projectile.velocity) : glm::vec3(0.0f, 1.0f, 0.0f);
            glm::vec3 right = glm::cross(shotDir, up);
            if (glm::length(right) < 0.001f) right = glm::vec3(1.0f, 0.0f, 0.0f);
            else right = glm::normalize(right);
            const float lateral = glm::dot(flat, right);
            if (height >= 1.35f)
                bodyPart = ActorBodyPart::Head;
            else if (height < 0.85f)
                bodyPart = lateral >= 0.0f ? ActorBodyPart::RightLeg : ActorBodyPart::LeftLeg;
            else if (radial > 0.22f)
                bodyPart = lateral >= 0.0f ? ActorBodyPart::RightArm : ActorBodyPart::LeftArm;
            else
                bodyPart = ActorBodyPart::Torso;
        }
        if (bodyPart == ActorBodyPart::Unknown)
            bodyPart = ActorBodyPart::Torso;
        const std::string bodyPartName = actorBodyPartName(bodyPart);
        float shotDistance = 0.0f;
        bool haveShotDistance = false;
        if (projectile.ownerPlayerId != 0) {
            auto ownerIt = players.find(projectile.ownerPlayerId);
            if (ownerIt != players.end()) {
                shotDistance = glm::length(position - ownerIt->second.pos);
                haveShotDistance = true;
            }
        }
        int damageValue = 1;
        if (def) {
            damageValue = std::max(1, WeaponExecution::computeHitscanDamage(
                *def, bodyPartName, haveShotDistance ? shotDistance : 0.0f, 1.0f));
            // A weapon with an authored two-point damage curve already owns its
            // damage. Scaling it again by physical impact energy double-counts
            // speed/mass and turned the AK's 65 torso hit into 22.
            const bool hasDamageCurve =
                WeaponExecution::paramOr(*def, "damage_close", 0.0f) > 0.0f &&
                WeaponExecution::paramOr(*def, "damage_far", 0.0f) > 0.0f;
            if (haveShotDistance && !hasDamageCurve)
                damageValue = std::max(1, (int)std::llround(
                    damageValue * energyScale));
        } else {
            damageValue = std::max(1, (int)std::round(projectile.splashDamage));
        }
        const glm::vec3 shotDir = glm::length(projectile.velocity) > 0.001f
            ? glm::normalize(projectile.velocity)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        const float victimImpulse = def
            ? def->victimKnockback + damageValue * def->victimKnockbackPerDamage
            : 0.0f;
        glm::vec3 victimKnockback = shotDir * victimImpulse *
            (def ? def->enemyImpulseMultiplier : 1.0f);
        victimKnockback.z += victimImpulse *
            (def ? def->victimKnockbackVerticalFraction : 0.0f);

        auto npcIt = npcs.find(directTargetId);
        const bool directNpcTarget = directTargetId != 0 &&
            npcIt != npcs.end() && npcIt->second.health > 0;
        const bool npcFriendlyFire = NpcDifficultyConfig::instance().settings().damageOtherNpcs;
        if (directNpcTarget && (projectile.ownerNpcId == 0 || npcFriendlyFire))
        {
            ServerNpc& npc = npcIt->second;
            ServerActorRef attackerRef{};
            if (projectile.ownerNpcId != 0)
            {
                auto ownerIt = npcs.find(projectile.ownerNpcId);
                if (ownerIt != npcs.end())
                    attackerRef = {ownerIt->first, ServerActorKind::Npc, nullptr, &ownerIt->second};
            }
            else
            {
                auto ownerIt = players.find(projectile.ownerPlayerId);
                if (ownerIt != players.end())
                    attackerRef = {ownerIt->first, ServerActorKind::Player, &ownerIt->second, nullptr};
            }
            ServerContactRequest contact;
            contact.attacker = attackerRef;
            contact.victimId = npc.entityId;
            contact.victimKind = ServerActorKind::Npc;
            contact.victimGeneration = npc.transformEpoch;
            contact.kind = ServerContactKind::Projectile;
            contact.origin = position;
            contact.point = position;
            contact.normal = -shotDir;
            contact.bodyPart = bodyPart;
            contact.damage = damageValue;
            contact.knockback = victimKnockback;
            contact.source = ServerDamageSource::Hitscan;
            contact.weaponId = def ? def->id : "projectile_rifle";
            contact.weaponDisplayName = def ? def->displayName : "Projectile Rifle";
            contact.serverTick = tick;
            contact.contactTick = targetTick != 0 ? targetTick : tick;
            contact.maxContactAgeTicks = 600;
            contact.contactId = projectile.id;
            contact.hitTolerance = std::max(0.2f, projectile.radius + 0.5f);
            contact.validateHitVolume = true;
            contact.dedupe = true;
            const ServerContactResult contactResult =
                resolveServerContact(players, npcs, contact);
            if (!contactResult.accepted)
                return;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "combat.hit.resolved", std::to_string(directTargetId),
                "authoritative projectile body-part hit", tick,
                nlohmann::json{{"attacker_id", projectile.ownerPlayerId},
                               {"victim_id", directTargetId},
                               {"weapon", def ? def->id : std::string()},
                               {"body_part", bodyPartName},
                               {"damage", damageValue},
                               {"shot_distance_m", shotDistance},
                               {"impact_speed_mps", impactSpeed},
                               {"def_damage", def ? def->damage : 0.0f},
                               {"def_damage_scale", def ? def->damageScale : 0.0f},
                               {"def_headshot", def ? def->headshotMultiplier : 0.0f},
                               {"limb_multiplier", def ? WeaponExecution::paramOr(
                                    *def, "limbDamageMultiplier", 0.75f) : 0.0f},
                               {"curve_close", def ? WeaponExecution::paramOr(
                                    *def, "damage_close", 0.0f) : 0.0f},
                               {"curve_far", def ? WeaponExecution::paramOr(
                                    *def, "damage_far", 0.0f) : 0.0f},
                               {"curve_start", def ? WeaponExecution::paramOr(
                                    *def, "damage_falloff_start_m", 0.0f) : 0.0f},
                               {"curve_end", def ? WeaponExecution::paramOr(
                                    *def, "damage_falloff_end_m", 0.0f) : 0.0f},
                               {"energy_scale", energyScale},
                               {"aim_direction", {shotDir.x, shotDir.y, shotDir.z}},
                               {"impact_position", {position.x, position.y, position.z}}});
            const bool killed = contactResult.damage.killed;
            if (killed)
            {
                const uint32_t ownerId = projectile.ownerNpcId != 0
                    ? projectile.ownerNpcId : projectile.ownerPlayerId;
                const uint8_t ownerKind = projectile.ownerNpcId != 0
                    ? ENTITY_NPC : ENTITY_PLAYER;
                glm::vec3 killerPos = position;
                auto ownerIt = players.find(projectile.ownerPlayerId);
                if (ownerIt != players.end()) killerPos = ownerIt->second.pos;
                serverGamemodeRecordKill(sock, players, &npcs,
                    ownerId, ownerKind, npc.entityId, ENTITY_NPC,
                    def ? def->id.c_str() : "projectile_rifle",
                    def ? def->displayName.c_str() : "Projectile Rifle",
                    projectile.fireSerial, killerPos, npc.pos,
                    tick, totalPacketsOut);
            }
            broadcastNpcDamageEvent(
                sock, players, tick, totalPacketsOut, projectile.ownerPlayerId,
                npc, damageValue, killed, position, npc.pos,
                shotDir, -shotDir, projectile.weaponType, ENTITY_PLAYER,
                (float)damageValue, (uint8_t)bodyPart,
                bodyPart == ActorBodyPart::Torso &&
                    (damageValue >= 60 || killed));
        }
        else if (directTargetId != 0 && !directNpcTarget)
        {
            auto playerIt = players.find(directTargetId);
            if (playerIt != players.end() && !playerIt->second.dead)
            {
                ServerPlayer& victim = playerIt->second;
                ServerActorRef attackerRef{};
                if (projectile.ownerNpcId != 0)
                {
                    auto ownerIt = npcs.find(projectile.ownerNpcId);
                    if (ownerIt != npcs.end())
                        attackerRef = {ownerIt->first, ServerActorKind::Npc, nullptr, &ownerIt->second};
                }
                else
                {
                    auto ownerIt = players.find(projectile.ownerPlayerId);
                    if (ownerIt != players.end())
                        attackerRef = {ownerIt->first, ServerActorKind::Player, &ownerIt->second, nullptr};
                }
                ServerContactRequest contact;
                contact.attacker = attackerRef;
                contact.victimId = victim.id;
                contact.victimKind = ServerActorKind::Player;
                contact.victimGeneration = victim.spawnGeneration;
                contact.kind = ServerContactKind::Projectile;
                contact.origin = position;
                contact.point = position;
                contact.normal = -shotDir;
                contact.bodyPart = bodyPart;
                contact.damage = damageValue;
                contact.knockback = victimKnockback;
                contact.source = ServerDamageSource::Hitscan;
                contact.weaponId = def ? def->id : "projectile_rifle";
                contact.weaponDisplayName = def ? def->displayName : "Projectile Rifle";
                contact.serverTick = tick;
                contact.contactTick = targetTick != 0 ? targetTick : tick;
                contact.maxContactAgeTicks = 600;
                contact.contactId = projectile.id;
                contact.hitTolerance = std::max(0.2f, projectile.radius + 0.5f);
                contact.validateHitVolume = true;
                contact.dedupe = true;
                const ServerContactResult contactResult =
                    resolveServerContact(players, npcs, contact);
                const ServerDamageResult& damage = contactResult.damage;
                if (!contactResult.accepted)
                    return;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "combat.hit.resolved", std::to_string(directTargetId),
                    "authoritative projectile body-part hit", tick,
                    nlohmann::json{{"attacker_id", projectile.ownerPlayerId},
                                   {"victim_id", directTargetId},
                                   {"weapon", def ? def->id : std::string()},
                                   {"body_part", bodyPartName},
                                   {"damage", damageValue},
                                   {"shot_distance_m", shotDistance},
                                   {"impact_speed_mps", impactSpeed},
                                   {"def_damage", def ? def->damage : 0.0f},
                                   {"def_damage_scale", def ? def->damageScale : 0.0f},
                                   {"def_headshot", def ? def->headshotMultiplier : 0.0f},
                                   {"limb_multiplier", def ? WeaponExecution::paramOr(
                                        *def, "limbDamageMultiplier", 0.75f) : 0.0f},
                                   {"curve_close", def ? WeaponExecution::paramOr(
                                        *def, "damage_close", 0.0f) : 0.0f},
                                   {"curve_far", def ? WeaponExecution::paramOr(
                                        *def, "damage_far", 0.0f) : 0.0f},
                                   {"curve_start", def ? WeaponExecution::paramOr(
                                        *def, "damage_falloff_start_m", 0.0f) : 0.0f},
                                   {"curve_end", def ? WeaponExecution::paramOr(
                                        *def, "damage_falloff_end_m", 0.0f) : 0.0f},
                                   {"energy_scale", energyScale},
                                   {"aim_direction", {shotDir.x, shotDir.y, shotDir.z}},
                                   {"impact_position", {position.x, position.y, position.z}}});
                queueServerDamageConfirmedEvent(
                    sock, players, tick, totalPacketsOut,
                    projectile.ownerPlayerId, victim, damageValue, damage,
                    position, -shotDir, victimKnockback,
                    ServerDamageSource::Hitscan, projectile.weaponType,
                    projectile.fireSerial, projectile.id,
                    projectile.ownerNpcId, def ? def->id : "projectile_rifle");
                if (damage.applied && packet.victimCount < MAX_PROJECTILE_DAMAGE_RESULTS)
                {
                    auto& out = packet.victims[packet.victimCount++];
                    out.victimPlayerId = victim.id;
                    out.damage = damageValue;
                    out.healthAfter = damage.healthAfter;
                    out.knockX = victimKnockback.x;
                    out.knockY = victimKnockback.y;
                    out.knockZ = victimKnockback.z;
                    out.killed = damage.killed ? 1 : 0;
                    out.targetSpawnGeneration = victim.spawnGeneration;
                }
            }
        }

        printf("%s [PROJECTILE BULLET IMPACT] projectileId=%u targetId=%u damage=%d "
               "knockback=(%.2f,%.2f,%.2f) position=(%.2f,%.2f,%.2f)\n",
               serverTimestamp(), projectile.id, directTargetId, damageValue,
               victimKnockback.x, victimKnockback.y, victimKnockback.z,
               position.x, position.y, position.z);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "server.projectile.contact", std::to_string(projectile.id),
            "authoritative projectile contacted an actor or world terminal", tick,
            {{"projectile_id", projectile.id},
             {"owner_player_id", projectile.ownerPlayerId},
             {"owner_npc_id", projectile.ownerNpcId},
             {"weapon", def ? def->id : ""},
             {"weapon_def_network_id", projectile.weaponDefNetworkId},
             {"target_id", directTargetId},
             {"damage", damageValue},
             {"impact_speed_mps", impactSpeed},
             {"position", {position.x, position.y, position.z}},
             {"direction", {shotDir.x, shotDir.y, shotDir.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        queueReliableGameplayEventToAll(sock, players, &packet, sizeof(packet),
                                        packet.eventId, packet.eventSessionId,
                                        totalPacketsOut);
        return;
    }

    if (directTargetId != 0)
    {
        auto directIt = players.find(directTargetId);
        if (directIt != players.end() && !directIt->second.dead)
        {
            ServerPlayer& target = directIt->second;
            MovementLifecycleIdentity lifecycle{
                target.spawnGeneration,
                static_cast<uint32_t>(target.transformEpoch)};
            const glm::vec3 normal = glm::length(target.pos - position) > 0.001f
                ? glm::normalize(target.pos - position)
                : glm::vec3(0.0f, 0.0f, 1.0f);
            MovementContact contact = makeProjectileMovementContact(
                projectile.id, packet.eventId, tick, lifecycle,
                position, normal);
            target.movement.contactHistory.recordStable(contact);
        }
    }

    uint8_t victimsLogged = 0;
    const ServerDamageSource source =
        projectile.weaponType == NETWORK_WEAPON_GRENADE_LAUNCHER
        ? ServerDamageSource::GrenadeExplosion
        : ServerDamageSource::RocketExplosion;

    // The authoritative owner: a player or an NPC. NPC-fired rockets carry
    // ownerPlayerId=0 and ownerNpcId set, so all attribution must use this
    // resolved owner rather than ownerPlayerId alone.
    const uint32_t ownerId = projectile.ownerNpcId != 0
        ? projectile.ownerNpcId : projectile.ownerPlayerId;
    const uint8_t ownerKind = projectile.ownerNpcId != 0
        ? ENTITY_NPC : ENTITY_PLAYER;

    ServerActorRef attackerRef{};
    if (projectile.ownerNpcId != 0)
    {
        auto ownerIt = npcs.find(projectile.ownerNpcId);
        if (ownerIt != npcs.end())
            attackerRef = {ownerIt->first, ServerActorKind::Npc, nullptr,
                           &ownerIt->second};
    }
    else
    {
        auto ownerIt = players.find(projectile.ownerPlayerId);
        if (ownerIt != players.end())
            attackerRef = {ownerIt->first, ServerActorKind::Player,
                           &ownerIt->second, nullptr};
    }

    const std::string* splashWeaponIdPtr =
        weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
    const std::string splashWeaponId = splashWeaponIdPtr
        ? *splashWeaponIdPtr : networkWeaponTypeName(projectile.weaponType);
    std::string splashWeaponDisplay = splashWeaponId;
    if (const WeaponDefinition* wd = WeaponRegistry::instance().get(splashWeaponId))
        if (!wd->displayName.empty()) splashWeaponDisplay = wd->displayName;

    const uint32_t contactTick = targetTick != 0 ? targetTick : tick;

    for (auto& entry : players)
    {
        ServerPlayer& victim = entry.second;
        if (victim.dead)
            continue;

        glm::vec3 historicalPos = victim.pos;
        float historicalYaw = victim.yaw;
        if (targetTick != 0)
            getPlayerPoseAtTick(victim, targetTick, historicalPos, historicalYaw);
        const glm::vec3 center = historicalPos + glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT * 0.25f);
        const glm::vec3 toVictim = center - position;
        const float dist = glm::length(toVictim);
        if (dist >= projectile.splashRadius)
            continue;

        glm::vec3 targetPoint = center;
        nearestServerActorBodyPoint(players, npcs, victim.id,
                                    ServerActorKind::Player, position,
                                    contactTick, targetPoint);

        const glm::vec3 dir = dist > 0.001f
            ? toVictim / dist
            : glm::vec3(0.0f, 1.0f, 0.0f);
        float damageValue = splashDamageAt(projectile, dist);
        if (victim.id == directTargetId && dist < 1.5f)
            damageValue = std::max(damageValue, projectile.splashDamage);
        const bool isSelfDamage = (victim.id == projectile.ownerPlayerId);
        if (isSelfDamage)
            damageValue *= std::max(0.0f, projectile.selfDamageMultiplier);
        const int finalDamage = std::max(1, (int)std::round(damageValue));

        const float t = dist / projectile.splashRadius;
        const float knockScale = (1.0f - t * t) * 0.85f + 0.15f;
        const float ownerMul = isSelfDamage
            ? projectile.selfKnockbackMultiplier
            : 1.0f;
        const glm::vec3 knockback =
            dir * projectile.knockbackStrength * knockScale * ownerMul;

        printf("%s [SELF_DAMAGE] ownerId=%u victimId=%u isSelf=%d "
               "baseDmg=%.1f mul=%.2f finalDmg=%d\n",
               serverTimestamp(), projectile.ownerPlayerId, victim.id,
               (int)isSelfDamage, projectile.splashDamage,
               isSelfDamage ? projectile.selfDamageMultiplier : 1.0f,
               finalDamage);

        ServerContactRequest contact;
        contact.attacker = attackerRef;
        contact.victimId = victim.id;
        contact.victimKind = ServerActorKind::Player;
        contact.victimGeneration = victim.spawnGeneration;
        contact.kind = ServerContactKind::Explosion;
        contact.origin = position;
        contact.point = targetPoint;
        contact.normal = dir;
        contact.damage = finalDamage;
        contact.knockback = knockback;
        contact.source = source;
        contact.weaponId = splashWeaponId;
        contact.weaponDisplayName = splashWeaponDisplay;
        contact.serverTick = tick;
        contact.contactTick = contactTick;
        contact.maxContactAgeTicks = 600;
        contact.eventId = packet.eventId;
        contact.contactId = projectile.id;
        contact.maxDistance = projectile.splashRadius;
        contact.hitTolerance = 0.35f;
        contact.validateHitVolume = true;
        contact.requireWorldLineOfSight = projectile.splashLineOfSight;
        contact.world = &world;
        contact.dedupe = true;
        contact.allowSelfDamage = isSelfDamage;

        const ServerContactResult contactResult =
            resolveServerContact(players, npcs, contact);
        const ServerDamageResult& damage = contactResult.damage;
        if (!contactResult.accepted)
        {
            printf("%s [EXPLOSION CONTACT REJECT] projectileId=%u victimPlayerId=%u "
                   "reason=%s\n", serverTimestamp(), projectile.id, victim.id,
                   contactResult.rejectionReason.c_str());
            continue;
        }

        {
            MovementLifecycleIdentity lifecycle{
                victim.spawnGeneration,
                static_cast<uint32_t>(victim.transformEpoch)};
            MovementContact movementContact = makeExplosionMovementContact(
                packet.eventId, ownerId, tick, lifecycle, position,
                glm::length(knockback));
            victim.movement.contactHistory.recordStable(movementContact);
        }
        queueServerDamageConfirmedEvent(
            sock, players, tick, totalPacketsOut, projectile.ownerPlayerId, victim,
            finalDamage, damage, center, dir, knockback, source,
            projectile.weaponType, projectile.fireSerial, projectile.id,
            projectile.ownerNpcId, splashWeaponId);

        if (packet.victimCount < MAX_PROJECTILE_DAMAGE_RESULTS)
        {
            ProjectileDamageResultPacket& out = packet.victims[packet.victimCount++];
            out.victimPlayerId = victim.id;
            out.damage = finalDamage;
            out.healthAfter = damage.healthAfter;
            out.knockX = knockback.x;
            out.knockY = knockback.y;
            out.knockZ = knockback.z;
            out.killed = damage.killed ? 1 : 0;
            out.targetSpawnGeneration = victim.spawnGeneration;
        }

        ++victimsLogged;
        printf("%s [EXPLOSION DAMAGE] projectileId=%u ownerPlayerId=%u "
               "victimPlayerId=%u distance=%.2f damage=%d healthBefore=%d "
               "healthAfter=%d knockback=(%.2f,%.2f,%.2f) killed=%d\n",
               serverTimestamp(), projectile.id, projectile.ownerPlayerId,
               victim.id, dist, finalDamage, damage.healthBefore,
               damage.healthAfter, knockback.x, knockback.y, knockback.z,
               (int)damage.killed);
    }

    for (auto& npcEntry : npcs)
    {
        ServerNpc& npc = npcEntry.second;
        if (npc.health <= 0)
            continue;
        // Skip the NPC that fired this projectile (no self-damage)
        if (projectile.ownerNpcId != 0 && npc.entityId == projectile.ownerNpcId)
            continue;
        // The live NPC difficulty policy controls NPC-owned splash damage too.
        if (projectile.ownerNpcId != 0 &&
            !NpcDifficultyConfig::instance().settings().damageOtherNpcs)
            continue;

        glm::vec3 historicalNpcPos = npc.pos;
        float historicalNpcYaw = npc.yaw;
        if (targetTick != 0)
            getNpcPoseAtTick(npc, targetTick, historicalNpcPos, historicalNpcYaw);
        const glm::vec3 npcCenter = historicalNpcPos +
            glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT * 0.25f);
        const glm::vec3 toNpc = npcCenter - position;
        const float dist = glm::length(toNpc);
        if (dist >= projectile.splashRadius)
            continue;

        glm::vec3 targetPoint = npcCenter;
        nearestServerActorBodyPoint(players, npcs, npc.entityId,
                                    ServerActorKind::Npc, position,
                                    contactTick, targetPoint);

        const glm::vec3 dir = dist > 0.001f
            ? toNpc / dist
            : glm::vec3(0.0f, 1.0f, 0.0f);
        float damageValue = splashDamageAt(projectile, dist);
        const int finalDamage = std::max(1, (int)std::round(damageValue));

        const float t = dist / projectile.splashRadius;
        const float knockScale = (1.0f - t * t) * 0.85f + 0.15f;
        const glm::vec3 knockback =
            dir * projectile.knockbackStrength * knockScale;

        ServerContactRequest contact;
        contact.attacker = attackerRef;
        contact.victimId = npc.entityId;
        contact.victimKind = ServerActorKind::Npc;
        contact.victimGeneration = npc.transformEpoch;
        contact.kind = ServerContactKind::Explosion;
        contact.origin = position;
        contact.point = targetPoint;
        contact.normal = dir;
        contact.damage = finalDamage;
        contact.knockback = knockback;
        contact.source = source;
        contact.weaponId = splashWeaponId;
        contact.weaponDisplayName = splashWeaponDisplay;
        contact.serverTick = tick;
        contact.contactTick = contactTick;
        contact.maxContactAgeTicks = 600;
        contact.eventId = packet.eventId;
        contact.contactId = projectile.id;
        contact.maxDistance = projectile.splashRadius;
        contact.hitTolerance = 0.35f;
        contact.validateHitVolume = true;
        contact.requireWorldLineOfSight = projectile.splashLineOfSight;
        contact.world = &world;
        contact.dedupe = true;

        const ServerContactResult contactResult =
            resolveServerContact(players, npcs, contact);
        const ServerDamageResult& damage = contactResult.damage;
        if (!contactResult.accepted)
        {
            printf("%s [EXPLOSION NPC CONTACT REJECT] projectileId=%u npcId=%u "
                   "reason=%s\n", serverTimestamp(), projectile.id, npc.entityId,
                   contactResult.rejectionReason.c_str());
            continue;
        }

        const bool killed = damage.killed;
        if (killed)
        {
            glm::vec3 killerPos = position;
            auto killerIt = players.find(ownerId);
            if (killerIt != players.end()) killerPos = killerIt->second.pos;
            serverGamemodeRecordKill(sock, players, &npcs,
                ownerId, ownerKind,
                npc.entityId, ENTITY_NPC,
                splashWeaponId.c_str(), splashWeaponDisplay, projectile.fireSerial,
                killerPos, npc.pos, tick, totalPacketsOut);
        }

        broadcastNpcDamageEvent(
            sock, players, tick, totalPacketsOut, projectile.ownerPlayerId,
            npc, finalDamage, killed,
            position, npcCenter, dir, -dir, projectile.weaponType);

        printf("%s [EXPLOSION NPC DAMAGE] projectileId=%u ownerPlayerId=%u "
               "npcId=%u distance=%.2f damage=%d healthAfter=%d killed=%d\n",
               serverTimestamp(), projectile.id, projectile.ownerPlayerId,
               npc.entityId, dist, finalDamage, damage.healthAfter, (int)killed);
    }
    printf("%s [PROJECTILE SERVER IMPACT] projectileId=%u weapon=%s "
           "impactType=%s position=(%.2f,%.2f,%.2f) directTargetId=%u\n",
           serverTimestamp(), projectile.id,
           networkWeaponTypeName(projectile.weaponType), impactType,
           position.x, position.y, position.z, directTargetId);
    {
        auto& _log = ::StructuredLogger::instance();
        if (_log.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important)) {
            ::StructuredLogger::Entry e;
            e.category = ::StructuredCategory::GrenadeLauncher;
            e.level = ::StructuredLevel::Important;
            e.eventId = "GRENADE_SERVER_EXPLODE";
            e.correlationId = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
                + "_F" + std::to_string(projectile.fireSerial)
                + "_J" + std::to_string(projectile.id);
            e.reason = impactType;
            char buf[512]; std::snprintf(buf, sizeof(buf),
                "position=(%.2f,%.2f,%.2f) age=%.2f splashRadius=%.2f splashDamage=%.1f "
                "victimCount=%u bounceCount=%d distanceTraveled=%.1f",
                position.x, position.y, position.z, projectile.age,
                projectile.splashRadius, projectile.splashDamage,
                victimsLogged, projectile.bounceCount, projectile.distanceTraveled);
            e.message = buf;
            _log.write(e);
        }
    }

    printf("%s [PROJECTILE SERVER EXPLOSION] projectileId=%u ownerPlayerId=%u "
           "weapon=%s position=(%.2f,%.2f,%.2f) radius=%.2f victimCount=%u\n",
           serverTimestamp(), projectile.id, projectile.ownerPlayerId,
           networkWeaponTypeName(projectile.weaponType),
           position.x, position.y, position.z, projectile.splashRadius,
           victimsLogged);

    queueReliableGameplayEventToAll(sock, players, &packet, sizeof(packet),
                                    packet.eventId, packet.eventSessionId,
                                    totalPacketsOut);
}

} // namespace

ServerProjectileAttackResult handleGenericProjectileAttack(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t& nextProjectileId,
    ServerPlayer& shooter,
    const WeaponDefinition& definition,
    uint32_t requestId,
    const glm::vec3& origin,
    const glm::vec3& direction,
    uint32_t clientSimulationTick,
    uint32_t tick,
    uint64_t& totalPacketsOut)
{
    ServerProjectileAttackResult result;

    auto rtIt = shooter.weaponRuntimes.find(definition.id);
    if (rtIt != shooter.weaponRuntimes.end())
    {
        result.magazineAmmo = rtIt->second.magazineAmmo;
        result.reserveAmmo = rtIt->second.reserveAmmo;
        result.nextAllowedFireTick = rtIt->second.nextAllowedFireTick;
        result.stateRevision = rtIt->second.stateRevision;
    }

    const uint8_t networkWeapon = networkWeaponTypeForDefinition(definition);
    const bool scheduledRelease =
        shooter.scheduledReleaseRequestId != 0 &&
        shooter.scheduledReleaseRequestId == requestId;
    const uint32_t fireViewTick = estimateServerRewindTick(
        shooter, clientSimulationTick, tick);
    // A queued shot must be measured against the pose the shooter had when it
    // was requested, not wherever they have moved during the wait.
    glm::vec3 referencePos = shooter.pos;
    if (scheduledRelease)
    {
        glm::vec3 queuedPos;
        float queuedYaw = shooter.yaw;
        if (getPlayerPoseAtTick(shooter, fireViewTick, queuedPos, queuedYaw))
            referencePos = queuedPos;
    }
    const float originDistance = finiteVec(origin)
        ? glm::length(origin - referencePos)
        : 99999.0f;
    const float directionLength = finiteVec(direction)
        ? glm::length(direction)
        : 0.0f;

    if (shooter.dead)
    {
        result.reason = 2;
        return result;
    }
    if (requestId == 0)
    {
        result.reason = 8;
        return result;
    }
    if (definition.executionType != WeaponExecutionType::Projectile ||
        !networkWeaponTypeIsProjectile(networkWeapon))
    {
        result.reason = 7;
        return result;
    }
    if (rtIt == shooter.weaponRuntimes.end() || !rtIt->second.initialized)
    {
        result.reason = 7;
        return result;
    }
    if (!finiteVec(origin) || originDistance > 12.0f ||
        directionLength < 0.5f || directionLength > 1.5f)
    {
        result.reason = 5;
        return result;
    }

    ServerPlayer::ServerWeaponRuntime& runtime = rtIt->second;
    // Ammo is client-authoritative: the client owns its clip and never gets
    // rejected for ammo. The server-side counter stays informational.
    const bool consumesAmmo = definition.magazineSize > 0;

    // Wall-clock cadence owner. The outer attack path already queued or
    // released this request; this guard protects direct callers and keeps the
    // rounds-per-second independent of the server tick rate.
    const uint32_t cadenceMs = definition.fireDelay > 0.0f
        ? (uint32_t)std::max(1.0, std::round(definition.fireDelay * 1000.0))
        : 0u;
    const uint64_t now = attackSimNow();
    if (!scheduledRelease && cadenceMs > 0 && runtime.lastFireMs != 0 &&
        now < runtime.lastFireMs + cadenceMs)
    {
        result.reason = 1;
        result.magazineAmmo = runtime.magazineAmmo;
        result.reserveAmmo = runtime.reserveAmmo;
        result.nextAllowedFireTick = runtime.nextAllowedFireTick;
        result.stateRevision = runtime.stateRevision;
        return result;
    }

    auto cfgOpt = projectileConfigFromDefinition(definition, networkWeapon);
    if (!cfgOpt)
    {
        result.reason = 7;
        result.magazineAmmo = runtime.magazineAmmo;
        result.reserveAmmo = runtime.reserveAmmo;
        result.nextAllowedFireTick = runtime.nextAllowedFireTick;
        result.stateRevision = runtime.stateRevision;
        return result;
    }
    const ProjectileConfig& cfg = *cfgOpt;
    const glm::vec3 dir = glm::normalize(direction);

    auto cp = [&](const char* key, float fallback) -> float {
        auto it = definition.customParams.find(key);
        return it != definition.customParams.end() ? it->second : fallback;
    };
    const int pelletCapacity = std::clamp(definition.pelletCount, 1,
                                          MAX_PELLETS_PER_BLAST);
    glm::vec3 pelletDirections[MAX_PELLETS_PER_BLAST]{};
    const int pelletCount = WeaponExecution::buildPelletDirections(
        definition, dir, requestId * 73856093u, pelletDirections,
        pelletCapacity);
    if (pelletCount <= 0)
    {
        result.reason = 7;
        return result;
    }

    Debug::logThrottled(Debug::Category::Weapons, "projectile-replay", 1.0,
        "[PROJECTILE REPLAY] playerId=%u requestId=%u receiveTick=%u "
        "clientFireTick=%u mappedFireTick=%u replayTicks=%u weapon=%s\n",
        shooter.id, requestId, tick, clientSimulationTick, fireViewTick,
        fireViewTick > 0 && fireViewTick < tick ? tick - fireViewTick : 0,
        networkWeaponTypeName(networkWeapon));

    if (!scheduledRelease && consumesAmmo && runtime.magazineAmmo > 0)
        --runtime.magazineAmmo;
    runtime.lastFireMs = scheduledRelease ? shooter.scheduledReleaseMs : now;
    runtime.nextAllowedFireTick = cadenceMs > 0
        ? (uint64_t)tick + (uint64_t)std::ceil(
              (double)cadenceMs * (double)SERVER_TICK_RATE / 1000.0)
        : (uint64_t)tick;
    runtime.reloading = false;
    runtime.reloadCompleteTick = 0;
    ++runtime.stateRevision;

    shooter.lastProjectileFireSerial = requestId;
    shooter.nextProjectileFireTick = runtime.nextAllowedFireTick;
    shooter.projectileFireCooldown = cfg.fireDelay;

    uint32_t firstProjectileId = 0;
    ServerProjectile firstProjectile;
    for (int pellet = 0; pellet < pelletCount; ++pellet)
    {
        ServerProjectile projectile;
        projectile.id = nextProjectileId++;
        if (nextProjectileId == 0)
            nextProjectileId = 1;
        projectile.ownerPlayerId = shooter.id;
        projectile.fireSerial = requestId;
        projectile.weaponType = networkWeapon;
        projectile.weaponDefNetworkId = weaponDefNetworkIdFor(definition.id);
        projectile.position = origin;
        projectile.previousPosition = origin;
        projectile.velocity = pelletDirections[pellet] * cfg.speed +
            glm::vec3(0.0f, 0.0f, cfg.upBias);
        projectile.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        if (networkWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
        {
            const glm::vec3 forward = pelletDirections[pellet];
            const glm::vec3 refUp = std::fabs(forward.z) < 0.99f
                ? glm::vec3(0.0f, 0.0f, 1.0f)
                : glm::vec3(1.0f, 0.0f, 0.0f);
            projectile.angularVelocity =
                glm::normalize(glm::cross(forward, refUp)) * cfg.angularSpeed;
        }
        projectile.lifetime = cfg.lifetime;
        projectile.radius = cfg.radius;
        projectile.splashRadius = cfg.splashRadius;
        projectile.splashDamage = cfg.splashDamage;
        projectile.splashEdgeDamage = cfg.splashEdgeDamage;
        projectile.splashExponent = cfg.splashExponent;
        projectile.knockbackStrength = cfg.knockbackStrength;
        projectile.selfKnockbackMultiplier = cfg.selfKnockbackMultiplier;
        projectile.selfDamageMultiplier = cfg.selfDamageMultiplier;
        projectile.gravity = cfg.gravity;
        projectile.drag = cfg.drag;
        projectile.restitution = cfg.restitution;
        projectile.friction = cfg.friction;
        projectile.armingDistance = cfg.armingDistance;
        projectile.armingTime = cfg.armingTime;
        projectile.minBounceSpeed = cfg.minBounceSpeed;
        projectile.angularDrag = cfg.angularDrag;
        projectile.maxBounceCount = cfg.maxBounceCount;
        projectile.explodeOnPlayerImpact = cp("explodeOnPlayerImpact", 1.0f) > 0.0f;
        projectile.explodeOnWorldImpact = cp("explodeOnWorldImpact", 0.0f) > 0.0f;
        projectile.explodeOnLifetime = cp("explodeOnLifetime", 1.0f) > 0.0f;
        // R-UPGRADE-HOMING-01: resolve ownership once at spawn so the fixed-tick
        // steering path never locks the profile store.
        projectile.homing = definition.id == "rocket_launcher" &&
            RpgProfileStore::instance().sessionProfileOwnsItem(
                getServerMapId(), shooter.id, "upgrade_rocket_homing");
        projectile.penetrationsRemaining = std::max(1, definition.penetrationCount);
        projectile.splashLineOfSight = cfg.splashLineOfSight;
        projectile.spawnTick = tick;
        projectile.fireViewTick = fireViewTick;
        projectile.simulationTick = fireViewTick > 0 ? fireViewTick : tick;

        if (pellet == 0)
        {
            firstProjectileId = projectile.id;
            firstProjectile = projectile;
            if (const std::string* weaponId =
                    weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
                weaponId && *weaponId == "deathball")
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "deathball.spawn", std::to_string(projectile.id),
                    "deathball spawned with configured projectile radius", tick,
                    {{"projectile", projectile.id}, {"weapon", *weaponId},
                     {"radius_m", projectile.radius},
                     {"visual_radius_m", cfg.radius},
                     {"lifetime_s", projectile.lifetime}});
            }
            if (definition.grenadeEffect.enabled)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                    "grenade.spawn", std::to_string(projectile.id),
                    "authoritative throwable projectile created", tick,
                    {{"projectile_id", projectile.id}, {"weapon_id", definition.id},
                     {"position", {projectile.position.x, projectile.position.y, projectile.position.z}},
                     {"velocity", {projectile.velocity.x, projectile.velocity.y, projectile.velocity.z}},
                     {"speed_mps", glm::length(projectile.velocity)},
                     {"forward_speed_mps", cfg.speed}, {"upward_bias_mps", cfg.upBias},
                     {"collision_shape", "sphere"}, {"collision_radius_m", projectile.radius},
                     {"gravity_mps2", projectile.gravity}, {"drag", projectile.drag},
                     {"restitution", projectile.restitution}, {"friction", projectile.friction},
                     {"fuse_ticks", definition.grenadeEffect.fuseTicks},
                     {"thrower_impulse_mps", 0.0f}});
            }
        }
        projectiles[projectile.id] = projectile;
        ProjectileSpawnEventPacket spawn{};
        spawn.header.type = PACKET_PROJECTILE_SPAWN_EVENT;
        spawn.header.tick = tick;
        fillProjectilePose(spawn, projectile);
        if (pelletCount == 1) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "server.projectile.spawn", std::to_string(projectile.id),
                "authoritative physical projectile spawned", tick,
                {{"projectile_id", projectile.id},
                 {"owner_player_id", projectile.ownerPlayerId},
                 {"owner_npc_id", projectile.ownerNpcId},
                 {"weapon", networkWeaponTypeName(projectile.weaponType)},
                 {"weapon_def_network_id", projectile.weaponDefNetworkId},
                 {"speed_mps", projectile.velocity.length()},
                 {"configured_speed_mps", cfg.speed},
                 {"definition_speed_mps", definition.projectileSpeed},
                 {"definition_id", definition.id},
                 {"position", {projectile.position.x, projectile.position.y,
                               projectile.position.z}},
                 {"gravity_mps2", projectile.gravity}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        // Pellet volleys are authoritative and are sent to their owner too;
        // single projectiles retain the existing prediction/adoption contract.
        broadcastPacket(sock, players, spawn, totalPacketsOut,
                        pelletCount == 1 ? projectile.ownerPlayerId : 0);
    }

    printf("%s [PROJECTILE GENERIC ACCEPT] playerId=%u requestId=%u "
           "projectileId=%u weapon=%s ammo=%d/%d nextAllowedTick=%llu "
           "position=(%.2f,%.2f,%.2f) velocity=(%.2f,%.2f,%.2f)\n",
           serverTimestamp(), shooter.id, requestId, firstProjectileId,
           networkWeaponTypeName(networkWeapon),
           runtime.magazineAmmo, runtime.reserveAmmo,
           (unsigned long long)runtime.nextAllowedFireTick,
           firstProjectile.position.x, firstProjectile.position.y, firstProjectile.position.z,
           firstProjectile.velocity.x, firstProjectile.velocity.y, firstProjectile.velocity.z);

    result.accepted = true;
    result.reason = 0;
    result.projectileId = firstProjectileId;
    result.magazineAmmo = runtime.magazineAmmo;
    result.reserveAmmo = runtime.reserveAmmo;
    result.nextAllowedFireTick = runtime.nextAllowedFireTick;
    result.stateRevision = runtime.stateRevision;
    return result;
}

// Builds and submits the generalized impact event for a projectile that hit a
// physical entity. Every projectile uses its configured physical profile.
void submitEntityImpact(const ServerProjectile& projectile,
                        const ProjectileStepResult& step,
                        uint32_t tick)
{
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(step.hitEntityId);
    if (!entity)
        return;

    const std::string* weaponId =
        weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
    const WeaponDefinition* def = weaponId
        ? WeaponRegistry::instance().get(*weaponId) : nullptr;

    MimitaImpact::ImpactEvent impact;
    impact.simulationTick = tick;
    impact.source = projectile.splashRadius > 0.0f
        ? MimitaImpact::ImpactSource::Explosion
        : MimitaImpact::ImpactSource::Projectile;
    impact.target = MimitaImpact::ImpactTarget::PhysicalEntity;
    impact.sourceEntityId = projectile.id;
    impact.targetEntityId = entity->id;
    impact.worldPoint = step.hitPosition;
    impact.worldNormal = step.hitNormal;
    impact.worldDirection = glm::length(projectile.velocity) > 0.001f
        ? glm::normalize(projectile.velocity)
        : glm::vec3(0.0f, 1.0f, 0.0f);
    impact.speed = def
        ? std::max(glm::length(projectile.velocity),
                   def->resolvedWorldImpactSpeedMps())
        : glm::length(projectile.velocity);
    if (def)
    {
        impact.mass = def->resolvedWorldImpactMassKg();
        impact.density = def->resolvedWorldImpactDensityKgM3();
        impact.radius = def->resolvedWorldImpactRadiusM();
        impact.boreLength = def->resolvedWorldImpactPenetrationM();
        impact.shapeId = def->projectileShapeId;
        impact.damage = def->damage;
    }
    else
    {
        impact.mass = 0.02f;
        impact.radius = 0.01f;
    }
    impact.materialId = entity->materialId;

    MimitaImpact::ImpactSystem::instance().submit(impact);
}

void submitWorldImpact(const HeadlessWorld& world,
                       const ServerProjectile& projectile,
                       const ProjectileStepResult& step, uint32_t tick)
{
    const std::string* weaponId =
        weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
    const WeaponDefinition* def = weaponId
        ? WeaponRegistry::instance().get(*weaponId) : nullptr;
    MimitaImpact::ImpactEvent impact;
    impact.simulationTick = tick;
    impact.source = projectile.splashRadius > 0.0f
        ? MimitaImpact::ImpactSource::Explosion
        : MimitaImpact::ImpactSource::Projectile;
    impact.target = MimitaImpact::ImpactTarget::WorldGeometry;
    impact.sourceEntityId = projectile.id;
    impact.targetEntityId = step.hitWorldTriangleIndex >= 0
        ? (uint32_t)step.hitWorldTriangleIndex + 1u : 0u;
    impact.worldSolidId = step.hitWorldTriangleIndex >= 0
        ? serverWorldSolidIdAtTriangle(world, (size_t)step.hitWorldTriangleIndex)
        : 0u;
    impact.worldPoint = step.hitPosition;
    impact.worldNormal = step.hitNormal;
    impact.worldDirection = step.hitDirection;
    const bool directBullet = projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE;
    impact.speed = directBullet && step.impactSpeed > 0.0f
        ? step.impactSpeed
        : std::max(step.impactSpeed,
                   def ? def->resolvedWorldImpactSpeedMps() : 0.0f);
    impact.mass = def ? def->resolvedWorldImpactMassKg() : 0.02f;
    impact.density = def ? def->resolvedWorldImpactDensityKgM3() : 7800.0f;
    impact.radius = def ? def->resolvedWorldImpactRadiusM() : 0.01f;
    impact.boreLength = def ? def->resolvedWorldImpactPenetrationM() : 0.0f;
    impact.damage = def ? def->damage : projectile.splashDamage;
    MimitaImpact::ImpactSystem::instance().submit(impact);
}

void tickServerProjectiles(SOCKET sock,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           std::unordered_map<uint32_t, ServerNpc>& npcs,
                           std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                           const HeadlessWorld& world,
                           float /*dt*/, uint32_t tick, uint64_t& totalPacketsOut)
{
    constexpr float tickDt = GAMEPLAY_FIXED_DT;
    const auto tickStart = std::chrono::steady_clock::now();
    uint32_t activeCount = 0;
    uint32_t movingCount = 0;
    uint32_t sleepingCount = 0;
    uint32_t worstProjectileId = 0;
    uint32_t worstStepProjectileId = 0;
    uint32_t worstExplosionProjectileId = 0;
    uint32_t simulationSteps = 0;
    uint32_t budgetSkipped = 0;
    constexpr uint32_t kMaxStepsPerProjectile = 2;
    constexpr uint32_t kMaxStepsPerTick = 12;
    uint64_t triangleQueries = 0;
    uint64_t triangleCandidates = 0;
    uint64_t playerCapsuleCandidates = 0;
    uint64_t entityCandidates = 0;
    uint32_t entityCandidateMax = 0;
    uint64_t passThroughFastPath = 0;
    double worstProjectileMs = 0.0;
    double worstSimulationStepMs = 0.0;
    double worstExplosionMs = 0.0;
    double simulationMs = 0.0;
    double explosionMs = 0.0;
    uint32_t explosions = 0;

    auto timedExplode = [&](ServerProjectile& target,
                            const glm::vec3& position,
                            const glm::vec3& normal,
                            const char* impactType,
                            uint32_t directTargetId,
                            uint32_t targetTick) {
        const auto started = std::chrono::steady_clock::now();
        explodeProjectile(sock, world, players, npcs, target, position, normal,
                          impactType, directTargetId, tick, targetTick,
                          totalPacketsOut);
        const double elapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        explosionMs += elapsedMs;
        ++explosions;
        if (elapsedMs > worstExplosionMs)
        {
            worstExplosionMs = elapsedMs;
            worstExplosionProjectileId = target.id;
        }
    };

    auto sendTerminalDespawn = [&](const ServerProjectile& projectile,
                                   uint8_t reason) {
        ProjectileDespawnEventPacket event{};
        event.header.type = PACKET_PROJECTILE_DESPAWN_EVENT;
        event.header.tick = tick;
        event.eventId = nextReliableGameplayEventId();
        event.eventSessionId = serverReliableEventSessionId();
        event.projectileId = projectile.id;
        event.weapon = projectile.weaponType;
        event.weaponDefNetworkId = projectile.weaponDefNetworkId;
        event.reason = reason;
        queueReliableGameplayEventToAll(
            sock, players, &event, sizeof(event), event.eventId,
            event.eventSessionId, totalPacketsOut);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "server.projectile.terminal", std::to_string(projectile.id),
            "authoritative projectile removed without explosion", tick,
            {{"projectile_id", projectile.id},
             {"owner_player_id", projectile.ownerPlayerId},
             {"owner_npc_id", projectile.ownerNpcId},
             {"weapon", networkWeaponTypeName(projectile.weaponType)},
             {"weapon_def_network_id", projectile.weaponDefNetworkId},
             {"reason", (int)reason},
             {"age", projectile.age},
             {"lifetime", projectile.lifetime}},
            __FILE__, __LINE__, __FUNCTION__);
    };

    for (auto it = projectiles.begin(); it != projectiles.end(); )
    {
        ServerProjectile& projectile = it->second;
        ProjectileIterationTimer projectileTimer{
            projectile.id, worstProjectileMs, worstProjectileId};
        ++activeCount;
        if (projectileIsSleeping(projectile))
            ++sleepingCount;
        else
            ++movingCount;

        const bool sharedProjectile =
            projectile.weaponType == NETWORK_WEAPON_ROCKET_LAUNCHER ||
            projectile.weaponType == NETWORK_WEAPON_GRENADE_LAUNCHER ||
            projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE;

        if (sharedProjectile)
        {
            uint32_t firstStepTick = projectile.simulationTick != 0
                ? projectile.simulationTick + 1 : tick;
            if (tick >= firstStepTick &&
                (tick - firstStepTick) + 1 > kMaxStepsPerProjectile)
            {
                firstStepTick = tick - kMaxStepsPerProjectile + 1;
                projectile.simulationTick = firstStepTick - 1;
            }
            for (uint32_t stepTick = firstStepTick;
                 stepTick <= tick && !projectile.exploded; ++stepTick)
            {
                if (simulationSteps >= kMaxStepsPerTick)
                {
                    ++budgetSkipped;
                    projectile.simulationTick = tick;
                    break;
                }
                projectile.previousPosition = projectile.position;
                projectile.stateAccumulator += tickDt;
                const int previousBounceCount = projectile.bounceCount;
                ProjectilePhysicsState state = makePhysicsState(projectile);
                ProjectilePhysicsConfig config = makePhysicsConfig(projectile);
                // R-UPGRADE-HOMING-01: the shared kernel steers this projectile
                // toward the owner's latest camera forward. Both the server copy
                // and the owner's local prediction run the same kernel rule.
                if (projectile.homing)
                {
                    auto homingOwner = players.find(projectile.ownerPlayerId);
                    if (homingOwner != players.end())
                    {
                        config.homing = true;
                        config.homingTurnRateDeg = projectile.homingTurnRateDeg;
                        config.homingTarget = homingOwner->second.input.camForward;
                        if ((stepTick % 10) == 0)
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Weapons,
                                StructuredLevel::Important,
                                "weapon.projectile.steer",
                                std::to_string(projectile.id),
                                "aim-steered homing rocket steering",
                                stepTick,
                                {{"owner", projectile.ownerPlayerId},
                                 {"projectile", projectile.id},
                                 {"turn_rate_deg_s",
                                  projectile.homingTurnRateDeg},
                                 {"aim", {config.homingTarget.x,
                                          config.homingTarget.y,
                                          config.homingTarget.z}},
                                 {"speed_mps", glm::length(state.velocity)}});
                    }
                }
                // Look up owner's team for friendly fire filtering
                int ownerTeam = -1;
                auto ownerIt = players.find(projectile.ownerPlayerId);
                if (ownerIt != players.end())
                    ownerTeam = ownerIt->second.matchTeam;
                ServerProjectileWorldView physicsWorld(
                    world, players, npcs, projectile.ownerPlayerId,
                    projectile.ownerNpcId,
                    projectile.distanceTraveled < projectile.armingDistance,
                    stepTick, ownerTeam);

                auto simStart = std::chrono::steady_clock::now();
                ProjectileStepResult step =
                    simulateProjectileTick(state, config, physicsWorld, tickDt);
                const double stepSimMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - simStart).count();
                simulationMs += stepSimMs;
                ++simulationSteps;
                if (stepSimMs > worstSimulationStepMs)
                {
                    worstSimulationStepMs = stepSimMs;
                    worstStepProjectileId = projectile.id;
                }
                triangleQueries += step.triangleQueryCount;
                triangleCandidates += step.triangleCandidateTotal;
                playerCapsuleCandidates += step.playerCapsuleCandidateTotal;
                entityCandidates += step.entityCandidateTotal;
                entityCandidateMax = std::max(entityCandidateMax, step.entityCandidateMax);
                if (step.passThroughFastPath)
                    ++passThroughFastPath;
                gProjectilePerf.projectileSimUs += (uint64_t)(stepSimMs * 1000.0);
                gProjectilePerf.triangleQueryCount += step.triangleQueryCount;
                gProjectilePerf.triangleCandidateTotal += step.triangleCandidateTotal;
                gProjectilePerf.triangleCandidateMax = std::max(
                    gProjectilePerf.triangleCandidateMax, step.triangleCandidateMax);
                gProjectilePerf.playerCapsuleCandidateTotal += step.playerCapsuleCandidateTotal;
                gProjectilePerf.playerCapsuleCandidateMax = std::max(
                    gProjectilePerf.playerCapsuleCandidateMax, step.playerCapsuleCandidateMax);
                applyPhysicsState(projectile, state);
                projectile.distanceTraveled += step.travelDistance;
                projectile.simulationTick = stepTick;

                const WeaponDefinition* stepDef = nullptr;
                if (const std::string* stepId =
                        weaponIdForDefNetworkId(projectile.weaponDefNetworkId))
                    stepDef = WeaponRegistry::instance().get(*stepId);
                const auto stepParam = [stepDef](const char* key, float fallback) {
                    if (!stepDef) return fallback;
                    auto it = stepDef->customParams.find(key);
                    return it != stepDef->customParams.end() ? it->second : fallback;
                };

                if (stepDef && stepDef->grenadeEffect.enabled &&
                    step.type == ProjectileCollisionType::WorldBounce) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                        "grenade.bounce", std::to_string(projectile.id),
                        "authoritative grenade bounced from world geometry", stepTick,
                        {{"projectile_id", projectile.id}, {"weapon_id", stepDef->id},
                         {"bounce_count", projectile.bounceCount},
                         {"speed_before_mps", glm::length(step.incomingVelocity)},
                         {"speed_after_mps", glm::length(projectile.velocity)},
                         {"restitution", projectile.restitution},
                         {"friction", projectile.friction},
                         {"position", {projectile.position.x, projectile.position.y, projectile.position.z}},
                         {"contact_normal", {step.hitNormal.x, step.hitNormal.y, step.hitNormal.z}}});
                }

                if (step.passedThroughWorld) {
                    const float wallDecay = std::max(1.0f,
                        stepParam("wallDecayMultiplier", 3.0f));
                    projectile.age += tickDt * (wallDecay - 1.0f);
                    uint32_t& lastLog = sLastDeathballWallLogTick[projectile.id];
                    if (lastLog == 0 || stepTick >= lastLog + 30) {
                        lastLog = stepTick;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Weapons, StructuredLevel::Important,
                            "deathball.wall-pass", std::to_string(projectile.id),
                            "projectile passed through world geometry and lost extra lifetime",
                            stepTick,
                            {{"projectile", projectile.id},
                             {"weapon", stepDef ? stepDef->id : ""},
                             {"wall_decay_multiplier", wallDecay},
                             {"age", projectile.age},
                             {"lifetime", projectile.lifetime},
                             {"hit", {step.hitPosition.x, step.hitPosition.y, step.hitPosition.z}}});
                    }
                }
                if (step.type == ProjectileCollisionType::PlayerPassThrough &&
                           stepDef && stepDef->id == "deathball") {
                    const uint32_t targetId = step.hitPlayerId;
                    ServerActorRef attackerRef{};
                    ServerActorRef victimRef{};
                    glm::vec3 victimPos{0.0f};
                    bool found = false;
                    const bool ownerIsPlayer = projectile.ownerPlayerId != 0;
                    const uint32_t ownerId = ownerIsPlayer
                        ? projectile.ownerPlayerId : projectile.ownerNpcId;
                    if (ownerIsPlayer) {
                        auto it = players.find(ownerId);
                        if (it != players.end()) {
                            attackerRef = {ownerId, ServerActorKind::Player, &it->second, nullptr};
                        }
                    } else {
                        auto it = npcs.find(ownerId);
                        if (it != npcs.end()) {
                            attackerRef = {ownerId, ServerActorKind::Npc, nullptr, &it->second};
                        }
                    }
                    auto playerTarget = players.find(targetId);
                    if (playerTarget != players.end() && !playerTarget->second.dead) {
                        victimRef = {targetId, ServerActorKind::Player, &playerTarget->second, nullptr};
                        victimPos = playerTarget->second.pos;
                        found = true;
                    } else {
                        auto npcTarget = npcs.find(targetId);
                        if (npcTarget != npcs.end() && npcTarget->second.health > 0) {
                            victimRef = {targetId, ServerActorKind::Npc, nullptr, &npcTarget->second};
                            victimPos = npcTarget->second.pos;
                            found = true;
                        }
                    }
                    if (found && attackerRef.id != 0) {
                        const glm::vec3 center = projectile.position;
                        const float radius = std::max(0.01f, projectile.radius);
                        const float dist = glm::length(victimPos - center);
                        const float t = glm::clamp(dist / radius, 0.0f, 1.0f);
                        const int damage = std::max(1, (int)std::lround(glm::mix(
                            stepParam("deathballDamageCenter", 10.0f),
                            stepParam("deathballDamageEdge", 1.0f), t)));
                        glm::vec3 push = victimPos - center;
                        if (glm::length(push) < 0.001f) push = step.hitNormal;
                        push = glm::normalize(push);
                        const glm::vec3 impulse = push * (float)damage *
                            std::max(0.0f, stepParam("deathballKnockbackPerDamage", 0.1f));
                        glm::vec3 contactPoint = victimPos;
                        if (!nearestServerActorBodyPoint(players, npcs, victimRef.id,
                                victimRef.kind, center, stepTick, contactPoint)) {
                            contactPoint = victimPos;
                        }
                        ServerContactRequest contact;
                        contact.attacker = attackerRef;
                        contact.victimId = victimRef.id;
                        contact.victimKind = victimRef.kind;
                        contact.victimGeneration = victimRef.kind == ServerActorKind::Npc
                            ? victimRef.npc->transformEpoch : victimRef.player->spawnGeneration;
                        contact.kind = ServerContactKind::Deathball;
                        contact.origin = center;
                        contact.point = contactPoint;
                        contact.normal = step.hitNormal;
                        contact.damage = damage;
                        contact.knockback = impulse;
                        contact.source = ServerDamageSource::PhysicalContact;
                        contact.weaponId = stepDef->id;
                        contact.weaponDisplayName = stepDef->displayName;
                        contact.serverTick = stepTick;
                        contact.contactTick = stepTick;
                        contact.maxContactAgeTicks = 2;
                        contact.contactId = projectile.id;
                        contact.maxDistance = glm::length(contactPoint - center) + 0.5f;
                        contact.hitTolerance = 0.25f;
                        contact.validateHitVolume = true;
                        contact.dedupe = true;
                        const ServerContactResult contactResult =
                            resolveServerContact(players, npcs, contact);
                        const auto& result = contactResult.damage;
                        if (result.applied) {
                            if (victimRef.kind == ServerActorKind::Player && victimRef.player) {
                                queueServerDamageConfirmedEvent(sock, players, stepTick,
                                    totalPacketsOut,
                                    attackerRef.kind == ServerActorKind::Player ? attackerRef.id : 0,
                                    *victimRef.player, damage, result, contactPoint,
                                    step.hitNormal, impulse, ServerDamageSource::PhysicalContact,
                                    networkWeaponTypeForDefinition(*stepDef),
                                    projectile.id, projectile.id,
                                    attackerRef.kind == ServerActorKind::Npc ? attackerRef.id : 0,
                                    stepDef->id, 0.0f);
                            } else if (victimRef.kind == ServerActorKind::Npc && victimRef.npc) {
                                broadcastNpcDamageEvent(sock, players, stepTick, totalPacketsOut,
                                    attackerRef.id, *victimRef.npc, damage, result.killed,
                                    center, contactPoint, push, step.hitNormal,
                                    networkWeaponTypeForDefinition(*stepDef),
                                    (uint8_t)attackerRef.kind, 0.0f);
                            }
                        }
                        if (result.applied && (result.killed || stepTick % 10 == 0)) {
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Weapons, StructuredLevel::Important,
                                "deathball.contact", std::to_string(projectile.id),
                                "deathball tick damage applied", stepTick,
                                {{"projectile", projectile.id},
                                 {"attacker", attackerRef.id},
                                 {"target", victimRef.id},
                                 {"target_type", (int)victimRef.kind},
                                 {"damage", damage},
                                 {"distance_fraction", t},
                                 {"radius_m", radius},
                                 {"distance_m", dist},
                                 {"knockback", {impulse.x, impulse.y, impulse.z}},
                                 {"contact_point", {contactPoint.x, contactPoint.y, contactPoint.z}},
                                 {"passed_through_world", step.passedThroughWorld},
                                 {"health_before", result.healthBefore},
                                 {"health_after", result.healthAfter},
                                 {"killed", result.killed}});
                        }
                    }
                }

                if (state.sleeping || state.bounceCount > previousBounceCount ||
                    step.type == ProjectileCollisionType::WorldBounce ||
                    step.type == ProjectileCollisionType::WorldImpact ||
                    step.type == ProjectileCollisionType::EntityImpact)
                {
                    projectile.worldTouched = true;
                }

                if (step.type != ProjectileCollisionType::None &&
                    step.type != ProjectileCollisionType::WorldPassThrough &&
                    step.type != ProjectileCollisionType::PlayerPassThrough)
                {
                auto& _lg = ::StructuredLogger::instance();
                if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Important)) {
                    ::StructuredLogger::Entry e;
                    e.category = ::StructuredCategory::GrenadeLauncher;
                    e.level = ::StructuredLevel::Important;
                    e.eventId = "PROJECTILE_POLICY_EVENT";
                    e.correlationId = "PROJECTILE_" + std::to_string(projectile.id);
                    e.reason =
                        (step.type == ProjectileCollisionType::LifetimeExpired && projectile.explodeOnLifetime) ? "explode-lifetime" :
                        (step.type == ProjectileCollisionType::PlayerImpact && projectile.explodeOnPlayerImpact) ? "explode-player" :
                        (step.type == ProjectileCollisionType::WorldImpact && projectile.explodeOnWorldImpact) ? "explode-world" :
                        (step.type == ProjectileCollisionType::WorldBounce) ? "continue-bounce" :
                        "continue-event";
                    char b[256]; std::snprintf(b, sizeof(b),
                        "projectileId=%u weapon=%s stepType=%d hitPlayerId=%u age=%.2f bounceCount=%d",
                        projectile.id, networkWeaponTypeName(projectile.weaponType),
                        (int)step.type, step.hitPlayerId, projectile.age,
                        projectile.bounceCount);
                    e.message = b;
                    _lg.write(e);
                }
                }

                if (step.type == ProjectileCollisionType::LifetimeExpired)
                {
                    if (projectile.explodeOnLifetime)
                        timedExplode(projectile, projectile.position,
                                     glm::vec3(0.0f, 0.0f, 1.0f),
                                     "lifetime", 0, stepTick);
                    else
                    {
                        sendTerminalDespawn(projectile, 1); // lifetime
                        projectile.exploded = true;
                    }
                }
                else if (step.type == ProjectileCollisionType::PlayerImpact && projectile.explodeOnPlayerImpact)
                {
                    timedExplode(projectile, step.hitPosition, step.hitNormal,
                                 "player", step.hitPlayerId, stepTick);
                }
                else if (step.type == ProjectileCollisionType::WorldImpact && projectile.explodeOnWorldImpact)
                {
                    submitWorldImpact(world, projectile, step, stepTick);
                    timedExplode(projectile, step.hitPosition, step.hitNormal,
                                 "world", 0, stepTick);
                }
                else if (step.type == ProjectileCollisionType::EntityImpact && projectile.explodeOnWorldImpact)
                {
                    submitEntityImpact(projectile, step, stepTick);

                    // Penetration: a bolt with penetrations left cuts this
                    // surface and continues past it instead of stopping, so one
                    // shot can bore through several walls (spec 17/19). Default
                    // penetrationsRemaining == 1 still stops here.
                    bool continues = false;
                    if (projectile.weaponType == NETWORK_WEAPON_PROJECTILE_RIFLE &&
                        projectile.penetrationsRemaining > 1 &&
                        glm::length(projectile.velocity) > 0.001f)
                    {
                        --projectile.penetrationsRemaining;
                        const glm::vec3 dir = glm::normalize(projectile.velocity);
                        projectile.position = step.hitPosition +
                            dir * (projectile.radius * 2.0f + 0.05f);
                        projectile.previousPosition = projectile.position;
                        continues = true;
                    }

                    if (!continues)
                        timedExplode(projectile, step.hitPosition, step.hitNormal,
                                     "entity", 0, stepTick);
                }

                if (!projectile.exploded &&
                    projectile.weaponType == NETWORK_WEAPON_ROCKET_LAUNCHER &&
                    glm::length(projectile.velocity) > 0.001f)
                {
                    projectile.rotation = glm::rotation(
                        glm::vec3(0.0f, 0.0f, 1.0f),
                        glm::normalize(projectile.velocity));
                }
            }
        }
        else
        {
            projectile.previousPosition = projectile.position;
            projectile.stateAccumulator += tickDt;
            projectile.age += tickDt;
            projectile.simulationTick = tick;
            if (projectile.age >= projectile.lifetime)
            {
                if (projectile.explodeOnLifetime)
                    timedExplode(projectile, projectile.position,
                                 glm::vec3(0.0f, 0.0f, 1.0f),
                                 "lifetime", 0, tick);
                else
                {
                    sendTerminalDespawn(projectile, 1); // lifetime
                    projectile.exploded = true;
                }
            }
        }

        // Rate-limited tick log
        if (projectile.weaponType == NETWORK_WEAPON_GRENADE_LAUNCHER && (tick % 15) == 0)
        {
            auto& _lg = ::StructuredLogger::instance();
            if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose)) {
                ::StructuredLogger::Entry e;
                e.category = ::StructuredCategory::GrenadeLauncher;
                e.level = ::StructuredLevel::Verbose;
                e.eventId = "GRENADE_SERVER_TICK";
                e.correlationId = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
                    + "_F" + std::to_string(projectile.fireSerial)
                    + "_J" + std::to_string(projectile.id);
                e.reason = "sim";
                char b[512]; std::snprintf(b, sizeof(b),
                    "tick=%u age=%.2f pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f) speed=%.2f "
                    "angVel=(%.2f,%.2f,%.2f) bounceCount=%d distanceTraveled=%.1f",
                    tick, projectile.age,
                    projectile.position.x, projectile.position.y, projectile.position.z,
                    projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
                    glm::length(projectile.velocity),
                    projectile.angularVelocity.x, projectile.angularVelocity.y, projectile.angularVelocity.z,
                    projectile.bounceCount, projectile.distanceTraveled);
                e.message = b;
                _lg.write(e);
            }
        }

        if (projectile.exploded)
        {
            {
                auto& _lg = ::StructuredLogger::instance();
                if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose)) {
                    ::StructuredLogger::Entry e;
                    e.category = ::StructuredCategory::GrenadeLauncher;
                    e.level = ::StructuredLevel::Verbose;
                    e.eventId = "GRENADE_SERVER_REMOVE";
                    e.correlationId = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
                        + "_F" + std::to_string(projectile.fireSerial)
                        + "_J" + std::to_string(projectile.id);
                    e.reason = "exploded";
                    char b[256]; std::snprintf(b, sizeof(b),
                        "tick=%u age=%.2f pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f) bounceCount=%d",
                        tick, projectile.age,
                        projectile.position.x, projectile.position.y, projectile.position.z,
                        projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
                        projectile.bounceCount);
                    e.message = b;
                    _lg.write(e);
                }
            }
            it = projectiles.erase(it);
            continue;
        }

        const bool sleepingNow = projectileIsSleeping(projectile);
        const float stateInterval = sleepingNow ? 1.0f : 0.05f;
        if (projectile.stateAccumulator >= stateInterval)
        {
            projectile.stateAccumulator = 0.0f;
            broadcastProjectileState(sock, players, projectile,
                                     tick, totalPacketsOut);
            {
                auto& _lg = ::StructuredLogger::instance();
                if (_lg.shouldLog(::StructuredCategory::GrenadeLauncher, ::StructuredLevel::Verbose)) {
                    ::StructuredLogger::Entry e;
                    e.category = ::StructuredCategory::GrenadeLauncher;
                    e.level = ::StructuredLevel::Verbose;
                    e.eventId = "GRENADE_SERVER_STATE_SEND";
                    e.correlationId = "GRENADE_P" + std::to_string(projectile.ownerPlayerId)
                        + "_F" + std::to_string(projectile.fireSerial)
                        + "_J" + std::to_string(projectile.id);
                    e.reason = "broadcast";
                    char b[256]; std::snprintf(b, sizeof(b),
                        "tick=%u pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f) age=%.2f players=%zu",
                        tick, projectile.position.x, projectile.position.y, projectile.position.z,
                        projectile.velocity.x, projectile.velocity.y, projectile.velocity.z,
                        projectile.age, players.size());
                    e.message = b;
                    _lg.write(e);
                }
            }
        }
        ++it;
    }

    gProjectilePerf.activeProjectiles = activeCount;
    gProjectilePerf.movingProjectiles = movingCount;
    gProjectilePerf.sleepingProjectiles = sleepingCount;

    const double totalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - tickStart).count();
    if (totalMs >= 50.0 || worstProjectileMs >= 25.0 || budgetSkipped > 0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "server.projectile.tick-cost", "server",
            "projectile simulation or one projectile exceeded its cost budget", tick,
            nlohmann::json{{"total_ms", totalMs},
                           {"active_projectiles", activeCount},
                           {"moving_projectiles", movingCount},
                           {"sleeping_projectiles", sleepingCount},
                           {"worst_projectile_ms", worstProjectileMs},
                           {"worst_projectile_id", worstProjectileId},
                           {"simulation_steps", simulationSteps},
                           {"budget_skipped", budgetSkipped},
                           {"max_steps_per_projectile", kMaxStepsPerProjectile},
                           {"max_steps_per_tick", kMaxStepsPerTick},
                           {"simulation_ms", simulationMs},
                           {"worst_simulation_step_ms", worstSimulationStepMs},
                           {"worst_step_projectile_id", worstStepProjectileId},
                           {"triangle_queries", triangleQueries},
                           {"triangle_candidates", triangleCandidates},
                           {"player_capsule_candidates", playerCapsuleCandidates},
                           {"entity_candidates", entityCandidates},
                           {"entity_candidate_max", entityCandidateMax},
                           {"pass_through_fast_path", passThroughFastPath},
                           {"explosion_count", explosions},
                           {"explosion_ms", explosionMs},
                           {"worst_explosion_ms", worstExplosionMs},
                           {"worst_explosion_projectile_id", worstExplosionProjectileId},
                           {"players", players.size()},
                           {"npcs", npcs.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

void cancelDeadNpcProjectiles(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t tick,
    uint64_t& totalPacketsOut)
{
    for (auto it = projectiles.begin(); it != projectiles.end(); )
    {
        const ServerProjectile& projectile = it->second;
        if (projectile.ownerNpcId == 0)
        {
            ++it;
            continue;
        }

        const auto npcIt = npcs.find(projectile.ownerNpcId);
        if (npcIt != npcs.end() && npcIt->second.health > 0)
        {
            ++it;
            continue;
        }

        ProjectileDespawnEventPacket event{};
        event.header.type = PACKET_PROJECTILE_DESPAWN_EVENT;
        event.header.tick = tick;
        event.eventId = nextReliableGameplayEventId();
        event.eventSessionId = serverReliableEventSessionId();
        event.projectileId = projectile.id;
        event.weapon = projectile.weaponType;
        event.weaponDefNetworkId = projectile.weaponDefNetworkId;
        event.reason = 2; // owner NPC died or was removed
        queueReliableGameplayEventToAll(
            sock, players, &event, sizeof(event), event.eventId,
            event.eventSessionId, totalPacketsOut);
        Debug::log(Debug::Category::Networking,
            "[NPC PROJECTILE CANCEL] projectileId=%u ownerNpcId=%u tick=%u reason=owner-dead",
            projectile.id, projectile.ownerNpcId, tick);
        it = projectiles.erase(it);
    }
}

} // namespace MimitaNet


