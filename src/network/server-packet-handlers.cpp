// 07 21 2026, 21 30
/* purpose
* Implements miscellaneous legacy and utility server packet handlers.
* Keeps non-migrated packet handling for chat, ping, NPC, reload, spawn, and compatibility paths.
* Keeps compatibility packet handlers while sharing authoritative weapon-set slot resolution.
* Does NOT own generic AttackRequest execution, projectile ticking, or transport receive loops.
* Does NOT trust client weapon damage, target, health, death, or contact claims.
* Does NOT implement client rendering, audio, or local prediction.
*/

#include "physics/collision-primitives.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <nlohmann/json.hpp>
#include "network/schema/packet-session.h"
#include "network/schema/packet-ids.h"
#include "network/server.h"
#include "network/server-contact.h"
#include "network/server-gamemode.h"
#include "network/multiplayer-context.h"
#include "network/network-weapons.h"
#include "network/disagreement-visuals.h"
#include "network/simulation-constants.h"
#include "config/networking-config.h"
#include "void-death/void-death.h"
#include "combat/pellet-pattern.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-fire.h"
#include "combat/weapon-godball.h"
#include "persistence/persistence-emit.h"
#include "combat/weapon-execution.h"
#include "combat/weapon-melee-config.h"
#include "combat/spyknife-damage.h"
#include "physics/movement/physics-collision.h"
#include "ragdoll/ragdoll-replication.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace MimitaNet {

static bool spyKnifeObbSphereOverlap(const glm::vec3& center,
                                     const glm::vec3& half,
                                     const glm::vec3 axes[3],
                                     const glm::vec3& sphereCenter,
                                     float sphereRadius)
{
    const glm::vec3 delta = sphereCenter - center;
    const float x = std::clamp(glm::dot(delta, axes[0]), -half.x, half.x);
    const float y = std::clamp(glm::dot(delta, axes[1]), -half.y, half.y);
    const float z = std::clamp(glm::dot(delta, axes[2]), -half.z, half.z);
    const glm::vec3 closest = center + axes[0] * x + axes[1] * y + axes[2] * z;
    return glm::length(sphereCenter - closest) <= sphereRadius;
}

void handleShotRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       const HeadlessWorld& world,
                       uint32_t tick, uint64_t& totalPacketsOut,
                       DisagreementRetransmitState* retransmitState)
{
    if (bytes < (int)sizeof(ShotRequestPacket))
        return;
    const ShotRequestPacket* shot =
        reinterpret_cast<const ShotRequestPacket*>(buffer);
    (void)sock;
    (void)from;
    (void)players;
    (void)world;
    (void)tick;
    (void)totalPacketsOut;
    (void)retransmitState;
    (void)shot;
    return;
    auto shooterIt = players.find(shot->header.playerId);
    const bool ownsShooter =
        shooterIt != players.end() &&
        sameAddress(shooterIt->second.addr, from);
    if (!ownsShooter)
    {
        printf("%s [NET SHOT OWNERSHIP] claimedShooter=%u "
               "accepted=0 reason=sender-address-mismatch\n",
               serverTimestamp(), shot->header.playerId);
        return;
    }

    ServerPlayer& shooter = shooterIt->second;
    if (shooter.dead ||
        (shooter.lastShotSerial != 0 &&
         (int32_t)(shot->shotSerial - shooter.lastShotSerial) <= 0))
    {
        printf("%s [NET SHOT FILTER] shooter=%u serial=%u "
               "accepted=0 reason=%s lastSerial=%u\n",
               serverTimestamp(), shooter.id, shot->shotSerial,
               shooter.dead ? "dead" : "duplicate-or-stale",
               shooter.lastShotSerial);
        return;
    }

    const bool validWeapon =
        std::strcmp(networkWeaponTypeName(shot->weapon), "unknown") != 0 &&
        shot->weapon != NETWORK_WEAPON_NONE &&
        !networkWeaponTypeIsProjectile(shot->weapon);
    const bool validImpact =
        shot->impactType <= SHOT_IMPACT_ENTITY;
    const glm::vec3 origin{
        shot->originX, shot->originY, shot->originZ};
    const glm::vec3 position{
        shot->hitX, shot->hitY, shot->hitZ};
    const glm::vec3 direction{
        shot->dirX, shot->dirY, shot->dirZ};
    const glm::vec3 normal{
        shot->normalX, shot->normalY, shot->normalZ};
    const bool finite =
        std::isfinite(origin.x) && std::isfinite(origin.y) &&
        std::isfinite(origin.z) && std::isfinite(position.x) &&
        std::isfinite(position.y) && std::isfinite(position.z) &&
        std::isfinite(direction.x) && std::isfinite(direction.y) &&
        std::isfinite(direction.z) &&
        std::isfinite(normal.x) && std::isfinite(normal.y) &&
        std::isfinite(normal.z) && std::isfinite(shot->power);
    const float shotDistance = finite
        ? glm::length(position - origin)
        : std::numeric_limits<float>::infinity();
    const float originDistance = finite
        ? glm::length(origin - shooter.pos)
        : std::numeric_limits<float>::infinity();
    const float directionLength = finite
        ? glm::length(direction)
        : 0.0f;
    const bool validGeometry =
        finite && shotDistance <= 150.0f &&
        originDistance <= 8.0f &&
        directionLength >= 0.5f && directionLength <= 1.5f;
    if (!validWeapon || !validImpact || !validGeometry ||
        shot->shotSerial == 0)
    {
        printf("%s [NET SHOT FILTER] shooter=%u serial=%u "
               "accepted=0 weapon=%u weaponName=%s impact=%u finite=%d "
               "distance=%.2f originDistance=%.2f dirLength=%.2f\n",
               serverTimestamp(), shooter.id, shot->shotSerial,
               shot->weapon, networkWeaponTypeName(shot->weapon),
               shot->impactType, (int)finite,
               shotDistance, originDistance, directionLength);
        return;
    }
    shooter.lastShotSerial = shot->shotSerial;

    constexpr uint16_t ALLOWED_EFFECT_FLAGS =
        SHOT_EFFECT_MUZZLE |
        SHOT_EFFECT_TRACER |
        SHOT_EFFECT_SHOOT_SOUND |
        SHOT_EFFECT_WORLD_IMPACT |
        SHOT_EFFECT_DEBRIS |
        SHOT_EFFECT_ENTITY_IMPACT |
        SHOT_EFFECT_BLOOD |
        SHOT_EFFECT_HIT_SOUND |
        SHOT_EFFECT_WEAPON_TRIGGER;

    ShotEventPacket event{};
    event.header.type = PACKET_SHOT_EVENT;
    event.header.tick = tick;
    event.header.playerId = shooter.id;
    event.shotSerial = shot->shotSerial;
    event.clientTimeMs = shot->clientTimeMs;
    event.shooterPlayerId = shooter.id;
    event.targetPlayerId = shot->targetPlayerId;
    event.power = std::clamp(shot->power, 0.0f, 999.0f);
    event.effectFlags = shot->effectFlags & ALLOWED_EFFECT_FLAGS;
    event.weapon = shot->weapon;
    event.impactType = shot->impactType;
    if (event.impactType == SHOT_IMPACT_NONE)
    {
        event.effectFlags &= ~(
            SHOT_EFFECT_WORLD_IMPACT |
            SHOT_EFFECT_DEBRIS |
            SHOT_EFFECT_ENTITY_IMPACT |
            SHOT_EFFECT_BLOOD |
            SHOT_EFFECT_HIT_SOUND);
    }
    else if (event.impactType == SHOT_IMPACT_WORLD)
    {
        event.effectFlags &= ~(
            SHOT_EFFECT_ENTITY_IMPACT |
            SHOT_EFFECT_BLOOD);
    }
    else
    {
        event.effectFlags &= ~(
            SHOT_EFFECT_WORLD_IMPACT |
            SHOT_EFFECT_DEBRIS);
    }
    event.originX = origin.x;
    event.originY = origin.y;
    event.originZ = origin.z;
    event.hitX = position.x;
    event.hitY = position.y;
    event.hitZ = position.z;
    const glm::vec3 normalizedDirection =
        glm::normalize(direction);
    event.dirX = normalizedDirection.x;
    event.dirY = normalizedDirection.y;
    event.dirZ = normalizedDirection.z;
    const glm::vec3 normalizedNormal =
        glm::length(normal) > 0.001f
        ? glm::normalize(normal)
        : -normalizedDirection;
    event.normalX = normalizedNormal.x;
    event.normalY = normalizedNormal.y;
    event.normalZ = normalizedNormal.z;
    event.knockX = shot->knockX;
    event.knockY = shot->knockY;
    event.knockZ = shot->knockZ;
    // Stamp the true server shot tick (not the client's pose tick) so the
    // observer event-timeline holds the visual until the body renders this
    // tick — attacks and movement render in the same step.
    event.lastServerTick = tick;

    auto targetIt = players.find(shot->targetPlayerId);
    bool damageConfirmed = false;

    // ── Track detailed rejection state for disagreement broadcasts ──
    DisagreementReason rejectionReason = DISAGREEMENT_INVALID_DAMAGE;
    const char* rejectionDescription = "REJECTED: INVALID DAMAGE";
    glm::vec3 authoritativePosition = position;

    if (shot->weapon == NETWORK_WEAPON_SHOTGUN)
    {
        printf("%s [SHOTGUN SERVER REQUEST] shooter=%u serial=%u target=%u "
               "claimedDamage=%d accepted=pending reason=validation-start\n",
               serverTimestamp(), shooter.id, shot->shotSerial,
               shot->targetPlayerId, shot->damage);
    }

    if (MimitaNet::gNetDamageDebug)
    {
        printf("[NET DAMAGE] shooter=%u target=%u impactType=%u "
               "damage=%d shooterDead=%d targetDead=%d "
               "shooterHealth=%d targetHealth=%d\n",
               shooter.id, shot->targetPlayerId, shot->impactType,
               shot->damage, (int)shooter.dead,
               (int)(targetIt != players.end() && targetIt->second.dead),
               shooter.health,
               targetIt != players.end() ? targetIt->second.health : -1);
    }

    // Shotgun aggregates 15 pellet damages; set adequate per-weapon cap.
    constexpr int MAX_HITSCAN_DAMAGE = 200;
    constexpr int MAX_SHOTGUN_DAMAGE = 400;
    const int damageCap = (shot->weapon == NETWORK_WEAPON_SHOTGUN)
        ? MAX_SHOTGUN_DAMAGE : MAX_HITSCAN_DAMAGE;

    // Determine exact rejection reason before validation
    if (shot->impactType == SHOT_IMPACT_ENTITY)
    {
        if (targetIt == players.end())
        {
            rejectionReason = DISAGREEMENT_TARGET_NOT_FOUND;
            rejectionDescription = "REJECTED: TARGET NOT FOUND";
        }
        else if (shooterIt == targetIt)
        {
            rejectionReason = DISAGREEMENT_SELF_TARGET;
            rejectionDescription = "REJECTED: INVALID SELF TARGET";
        }
        else if (targetIt->second.dead)
        {
            rejectionReason = DISAGREEMENT_TARGET_DEAD;
            rejectionDescription = "REJECTED: TARGET ALREADY DEAD";
        }
        else if (shot->damage <= 0 || shot->damage > damageCap)
        {
            rejectionReason = DISAGREEMENT_INVALID_DAMAGE;
            rejectionDescription = "REJECTED: INVALID DAMAGE";
        }
    }

    // Debug flag: reject all hits to force disagreement VFX
    if (isRejectAllHitsEnabled() && shot->impactType == SHOT_IMPACT_ENTITY)
    {
        rejectionReason = DISAGREEMENT_INVALID_DAMAGE;
        rejectionDescription = "REJECTED: ALL HITS REJECTED (debug)";
    }

    if (shot->impactType == SHOT_IMPACT_ENTITY &&
        targetIt != players.end() &&
        shooterIt != targetIt &&
        !targetIt->second.dead &&
        shot->damage > 0 && shot->damage <= damageCap &&
        !isRejectAllHitsEnabled())
    {
        ServerPlayer& target = targetIt->second;
        event.targetTransformEpoch = target.transformEpoch;

        // Same rewind compensation as estimateServerRewindTick: shift the
        // pellet path's rewind tick by the tunable rewind_compensation_ms so
        // hits land on the body the shooter rendered under jitter/smoothing.
        const int64_t compTicks = (int64_t)std::llround(
            NetworkingConfig::instance().data().remotePlayers
                .rewindCompensationSeconds * (double)GAMEPLAY_SIMULATION_HZ);
        const int64_t rawRewind = (int64_t)shot->lastServerTick - compTicks;
        const uint32_t rewindTick = (uint32_t)std::clamp<int64_t>(
            rawRewind, 0, (int64_t)shot->lastServerTick);

        glm::vec3 rewoundPos;
        bool hasRewound = getPositionAtTick(target, rewindTick, rewoundPos);

        glm::vec3 checkPos = hasRewound
            ? rewoundPos
            : target.pos;

        const float rewindDistance = glm::length(
            position - (checkPos + glm::vec3(0.0f, 0.0f, 0.8f)));

        if (gNetHitDebug)
        {
            printf("[NET HIT] shooter=%u target=%u "
                   "origin=(%.2f,%.2f,%.2f) dir=(%.2f,%.2f,%.2f) "
                   "claimedHit=(%.2f,%.2f,%.2f) "
                   "rewindTick=%u rewindDist=%.2f "
                   "targetRewoundPos=(%.2f,%.2f,%.2f) "
                   "targetCurrentPos=(%.2f,%.2f,%.2f)\n",
                   shooter.id, shot->targetPlayerId,
                   origin.x, origin.y, origin.z,
                   direction.x, direction.y, direction.z,
                   position.x, position.y, position.z,
                   rewindTick, rewindDistance,
                   checkPos.x, checkPos.y, checkPos.z,
                   target.pos.x, target.pos.y, target.pos.z);
        }

        const float hitTolerance =
            NetworkingConfig::instance().data().remotePlayers.rewindHitTolerance;
        if (rewindDistance <= hitTolerance)
        {
            glm::vec3 shotDir = glm::normalize(direction);
            glm::vec3 worldHit, worldNormal;
            bool hitWorld = serverRaycastWorld(
                origin, shotDir, shotDistance, world, worldHit, worldNormal);

            bool occluded = hitWorld && glm::length(worldHit - origin) < shotDistance - 0.1f;

            if (gNetHitDebug)
            {
                printf("[NET HIT OCCLUSION] hitWorld=%d occluded=%d "
                       "worldHitDist=%.2f claimedDist=%.2f\n",
                       (int)hitWorld, (int)occluded,
                       hitWorld ? glm::length(worldHit - origin) : 0.0f,
                       rewindDistance);
            }

            if (!occluded)
            {
                damageConfirmed = true;
                event.damage = shot->damage;
                ServerDamageResult damage = applyServerDamage(
                    players, target, shooter.id, shot->damage,
                    glm::vec3(shot->knockX, shot->knockY, shot->knockZ),
                    ServerDamageSource::Hitscan);
                queueServerDamageConfirmedEvent(
                    sock, players, tick, totalPacketsOut, shooter.id, target,
                    shot->damage, damage, position, normalizedNormal,
                    glm::vec3(shot->knockX, shot->knockY, shot->knockZ),
                    ServerDamageSource::Hitscan, shot->weapon, shot->shotSerial);
                event.targetHealth = damage.healthAfter;
                event.damageConfirmed = 1;
                if (damage.killed)
                    event.killed = 1;

                printf("%s [NET SHOT REWIND] shooter=%u target=%u "
                       "rewoundTick=%u rewindDist=%.2f occluded=%d "
                       "hasHistory=%d\n",
                       serverTimestamp(), shooter.id, target.id,
                       shot->lastServerTick, rewindDistance,
                       (int)occluded, (int)hasRewound);
            }
            else
            {
                rejectionReason = DISAGREEMENT_OCCLUDED_SHOT;
                rejectionDescription = "REJECTED: WORLD BLOCKED SHOT";
                authoritativePosition = worldHit;
                printf("%s [NET SHOT OCCLUDED] shooter=%u target=%u "
                       "worldHit=%.2f < hitDist=%.2f\n",
                       serverTimestamp(), shooter.id, target.id,
                       glm::length(worldHit - origin), rewindDistance);
            }
        }
        else
        {
            rejectionReason = DISAGREEMENT_REWIND_MISS;
            rejectionDescription = "REJECTED: TARGET NOT AT HIT POSITION";
            authoritativePosition = checkPos + glm::vec3(0.0f, 0.0f, 0.8f);
            printf("%s [NET SHOT REWIND MISS] shooter=%u target=%u "
                   "rewoundTick=%u rewindDist=%.2f (<=2.5f required) "
                   "currentDist=%.2f hasHistory=%d\n",
                   serverTimestamp(), shooter.id, target.id,
                   shot->lastServerTick, rewindDistance,
                   glm::length(position - (target.pos + glm::vec3(0,0,0.8f))),
                   (int)hasRewound);
        }
    }

    if (shot->weapon == NETWORK_WEAPON_SHOTGUN)
    {
        printf("%s [SHOTGUN SERVER REQUEST] shooter=%u serial=%u target=%u "
               "claimedDamage=%d accepted=%d reason=%s\n",
               serverTimestamp(), shooter.id, shot->shotSerial,
               shot->targetPlayerId, shot->damage, (int)damageConfirmed,
               damageConfirmed ? "accepted" : "validation-failed");
    }

    if (!damageConfirmed && event.impactType == SHOT_IMPACT_ENTITY)
    {
        printf("%s [SERVER HIT DISAGREEMENT] eventId=%u shotSerial=%u "
               "shooter=%u target=%u reason=%s "
               "claimedHit=(%.2f,%.2f,%.2f) "
               "authoritative=(%.2f,%.2f,%.2f) "
               "correction=(%.2f,%.2f,%.2f) "
               "rewindTick=%u serverTick=%u\n",
               serverTimestamp(), 0u, shot->shotSerial,
               shooter.id, shot->targetPlayerId, rejectionDescription,
               position.x, position.y, position.z,
               authoritativePosition.x, authoritativePosition.y, authoritativePosition.z,
               authoritativePosition.x - position.x,
               authoritativePosition.y - position.y,
               authoritativePosition.z - position.z,
               shot->lastServerTick, tick);

        glm::vec3 correction = authoritativePosition - position;

        // Generate a unique event ID from serial + tick
        static uint32_t localEventCounter = 0;
        ++localEventCounter;
        uint32_t disagreementEventId = localEventCounter;

        sendDisagreementToAll(sock, players,
                              rejectionReason,
                              disagreementEventId,
                              shot->shotSerial,
                              shooter.id,
                              shot->targetPlayerId,
                              position,
                              correction,
                              rejectionDescription,
                              tick, totalPacketsOut,
                              retransmitState);

        event.targetPlayerId = 0;
        event.impactType = SHOT_IMPACT_NONE;
        event.effectFlags &= ~(
            SHOT_EFFECT_ENTITY_IMPACT |
            SHOT_EFFECT_BLOOD |
            SHOT_EFFECT_HIT_SOUND);
    }

    printf("%s [NET SHOT RELAY] shooter=%u serial=%u target=%u "
           "weapon=%u impact=%u flags=0x%03x damageConfirmed=%d\n",
           serverTimestamp(), shooter.id, event.shotSerial,
           event.targetPlayerId, event.weapon, event.impactType,
           event.effectFlags, (int)event.damageConfirmed);

    for (const auto& playerEntry : players)
    {
        serverSendToPlayer(sock, playerEntry.second, &event, sizeof(event));
        ++totalPacketsOut;
    }
}

void handlePing(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                uint32_t tick, const ServerPlayer* authenticatedPlayer)
{
    if (bytes < (int)sizeof(PingPacket))
        return;
    PingPacket pong =
        *reinterpret_cast<const PingPacket*>(buffer);
    pong.header.tick = tick;
    if (authenticatedPlayer)
        serverSendToPlayer(sock, *authenticatedPlayer, &pong, sizeof(pong));
    else
        serverSendToEndpoint(sock, from, &pong, sizeof(pong));
}

// ── Pellet blast request handler ─────────────────────────────────────
void handlePelletBlastRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               const HeadlessWorld& world,
                               uint32_t tick, uint64_t& totalPacketsOut,
                               DisagreementRetransmitState* retransmitState)
{
    (void)retransmitState;
    if (bytes < (int)sizeof(PelletBlastRequestPacket))
        return;
    const PelletBlastRequestPacket* request =
        reinterpret_cast<const PelletBlastRequestPacket*>(buffer);
    (void)sock;
    (void)from;
    (void)players;
    (void)world;
    (void)tick;
    (void)totalPacketsOut;
    (void)retransmitState;
    (void)request;
    return;
    auto shooterIt = players.find(request->header.playerId);
    const bool ownsShooter =
        shooterIt != players.end() &&
        sameAddress(shooterIt->second.addr, from);
    if (!ownsShooter)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u accepted=0 reason=sender-address-mismatch\n",
               serverTimestamp(), request->header.playerId);
        return;
    }
    ServerPlayer& shooter = shooterIt->second;
    if (shooter.dead)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 reason=dead\n",
               serverTimestamp(), shooter.id, request->shotSerial);
        return;
    }
    // Serial dedup
    if (request->shotSerial != 0 &&
        shooter.lastShotSerial != 0 &&
        (int32_t)(request->shotSerial - shooter.lastShotSerial) <= 0)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 reason=duplicate-or-stale\n",
               serverTimestamp(), shooter.id, request->shotSerial);
        return;
    }
    shooter.lastShotSerial = request->shotSerial;

    const glm::vec3 origin(request->originX, request->originY, request->originZ);
    const glm::vec3 baseDir(request->baseDirX, request->baseDirY, request->baseDirZ);
    const float originDist = glm::length(origin - shooter.pos);
    const float dirLen = glm::length(baseDir);
    if (originDist > 8.0f || dirLen < 0.5f || dirLen > 1.5f)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 "
               "reason=invalid-geometry originDist=%.2f dirLen=%.2f\n",
               serverTimestamp(), shooter.id, request->shotSerial, originDist, dirLen);
        return;
    }

    uint8_t equippedWeapon = networkWeaponTypeForSlot(shooter.equippedSlot);
    if (equippedWeapon != request->weapon)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 "
               "reason=weapon-mismatch requested=%u equipped=%u\n",
               serverTimestamp(), shooter.id, request->shotSerial,
               request->weapon, equippedWeapon);
        return;
    }

    const char* weaponId = nullptr;
    if (request->weapon == NETWORK_WEAPON_SHOTGUN)
        weaponId = "shotgun";
    else if (request->weapon == NETWORK_WEAPON_AA12)
        weaponId = "aa12";
    else
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 reason=unsupported-weapon\n",
               serverTimestamp(), shooter.id, request->shotSerial);
        return;
    }

    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    if (!def)
    {
        printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u accepted=0 reason=weapon-not-found\n",
               serverTimestamp(), shooter.id, request->shotSerial);
        return;
    }

    printf("%s [PELLET BLAST SERVER REQUEST] shooter=%u serial=%u weapon=%s accepted=1 "
           "originDist=%.2f dirLen=%.2f\n",
           serverTimestamp(), shooter.id, request->shotSerial, weaponId, originDist, dirLen);

    const glm::vec3 dir = glm::normalize(baseDir);
    constexpr float MAX_SHOT_DISTANCE = 100.0f;
    const int pelletCount = std::max(1, def->pelletCount);
    const float beamThickness = def->beamThickness;

    // Generate pellet directions (same pattern as client)
    PelletPatternConfig ppc;
    ppc.pelletCount = pelletCount;
    ppc.spreadDegrees = def->spread;
    ppc.spreadSeed = request->spreadSeed;
    glm::vec3 pelletDirs[MAX_PELLETS_PER_BLAST];
    int generated = generatePelletDirections(dir, ppc, pelletDirs, MAX_PELLETS_PER_BLAST);

    // Push origin forward slightly
    glm::vec3 rayOrigin = origin + dir * 0.01f;
    const bool useSphereCast = beamThickness > 0.0f;

    // Use authoritative server player dimensions
    const float kPlayerRadius = PLAYER_RADIUS;
    const float kPlayerHeight = PLAYER_HEIGHT;

    // Per-target accumulator
    struct TargetAccum {
        uint32_t id = 0;
        int pelletsHit = 0;
        int headPellets = 0;
        int torsoPellets = 0;
        int totalDamage = 0;
        glm::vec3 totalKnockback{0.0f};
        int healthAfter = 0;
        bool killed = false;
    };
    TargetAccum targets[MAX_PLAYERS];
    int targetCount = 0;

    NetworkPelletResult results[MAX_NETWORK_PELLETS] = {};
    int worldHits = 0, playerHits = 0, misses = 0;

    for (int p = 0; p < generated && p < MAX_NETWORK_PELLETS; ++p)
    {
        NetworkPelletResult& r = results[p];
        r.pelletIndex = (uint8_t)p;
        r.impactType = PELLET_IMPACT_NONE;
        const glm::vec3& pelletDir = pelletDirs[p];

        float nearest = MAX_SHOT_DISTANCE;
        glm::vec3 hitPos = rayOrigin + pelletDir * MAX_SHOT_DISTANCE;
        glm::vec3 hitNml = -pelletDir;
        uint32_t hitPlayerId = 0;

        // ── Player collision — ray vs axis-aligned bounding box ──
        for (auto& entry : players)
        {
            const ServerPlayer& target = entry.second;
            if (target.id == shooter.id || target.dead) continue;
            // Team-based friendly fire filtering: skip friendly players
            if (!serverFriendlyFireEnabled() && shooter.matchTeam >= 0 && target.matchTeam >= 0 &&
                shooter.matchTeam == target.matchTeam)
                continue;

            glm::vec3 mn(
                target.pos.x - kPlayerRadius,
                target.pos.y - kPlayerRadius,
                target.pos.z - kPlayerHeight * 0.5f);
            glm::vec3 mx(
                target.pos.x + kPlayerRadius,
                target.pos.y + kPlayerRadius,
                target.pos.z + kPlayerHeight * 0.5f);

            float d = 0.0f;
            glm::vec3 nml;
            if (WeaponFire::rayAabb(rayOrigin, pelletDir, mn, mx, d, nml) &&
                d > 0.01f && d < nearest)
            {
                nearest = d;
                hitPos = rayOrigin + pelletDir * d;
                hitPlayerId = target.id;
                hitNml = nml;
                float hitFrac = (hitPos.z - mn.z) / (mx.z - mn.z);
                r.bodyPart = hitFrac > 0.78f ? 0       // head
                           : hitFrac > 0.32f ? 1       // torso
                           : hitFrac > 0.15f ? 2       // arms
                           : (uint8_t)3;               // legs
            }
        }

        // ── World collision — iterate all world triangles ──
        for (const CollisionTriangle& tri : world.triangles)
        {
            float d = 0.0f;
            glm::vec3 n(0.0f), p(0.0f);

            if (useSphereCast)
            {
                if (::sweptSphereTriangle(rayOrigin, pelletDir, beamThickness,
                                         tri, nearest, d, n, p) && d < nearest)
                {
                    nearest = d;
                    hitPos = p;
                    hitNml = n;
                    hitPlayerId = 0;
                }
            }
            else
            {
                if (WeaponFire::rayTriangle(rayOrigin, pelletDir, tri, d) && d >= 0.01f && d < nearest)
                {
                    nearest = d;
                    hitPos = rayOrigin + pelletDir * d;
                    hitNml = tri.normal;
                    hitPlayerId = 0;
                }
            }
        }

        if (hitPlayerId != 0)
            r.bodyPart = r.bodyPart;
        else
            r.bodyPart = 0;

        r.hitX = hitPos.x; r.hitY = hitPos.y; r.hitZ = hitPos.z;
        r.normalX = hitNml.x; r.normalY = hitNml.y; r.normalZ = hitNml.z;
        r.targetPlayerId = hitPlayerId;

        printf("[PELLET COLLISION DEBUG] serial=%u pellet=%d dir=(%.4f,%.4f,%.4f) "
               "hitType=%s target=%d dist=%.2f hitPos=(%.2f,%.2f,%.2f)\n",
               request->shotSerial, p,
               pelletDir.x, pelletDir.y, pelletDir.z,
               hitPlayerId ? "player" : (nearest < MAX_SHOT_DISTANCE ? "world" : "miss"),
               hitPlayerId, nearest, hitPos.x, hitPos.y, hitPos.z);

        r.hitX = hitPos.x; r.hitY = hitPos.y; r.hitZ = hitPos.z;
        r.normalX = hitNml.x; r.normalY = hitNml.y; r.normalZ = hitNml.z;
        r.targetPlayerId = hitPlayerId;

        if (hitPlayerId != 0)
        {
            r.impactType = PELLET_IMPACT_PLAYER;

            // Per-pellet damage with body-part multiplier
            const std::string bodyPart =
                r.bodyPart == 0 ? "head" : (r.bodyPart == 2 || r.bodyPart == 3 ? "leg" : "torso");
            const float dmgF = (float)WeaponExecution::computeHitscanDamage(
                *def, bodyPart, nearest, 1.0f);
            int pelletDamage = dmgF <= 0.0f
                ? 0 : std::max(1, (int)std::round(dmgF));

            // Accumulate per target
            bool found = false;
            for (int t = 0; t < targetCount; ++t)
            {
                if (targets[t].id == hitPlayerId)
                {
                    targets[t].pelletsHit++;
                    if (r.bodyPart == 0) targets[t].headPellets++;
                    else targets[t].torsoPellets++;
                    targets[t].totalDamage += pelletDamage;
                    targets[t].totalKnockback += pelletDir * (float)pelletDamage * 0.08f;
                    found = true;
                    break;
                }
            }
            if (!found && targetCount < MAX_PLAYERS)
            {
                targets[targetCount].id = hitPlayerId;
                targets[targetCount].pelletsHit = 1;
                if (r.bodyPart == 0) targets[targetCount].headPellets = 1;
                else targets[targetCount].torsoPellets = 1;
                targets[targetCount].totalDamage = pelletDamage;
                targets[targetCount].totalKnockback = pelletDir * (float)pelletDamage * 0.08f;
                targetCount++;
            }
            playerHits++;
        }
        else if (nearest < MAX_SHOT_DISTANCE)
        {
            r.impactType = PELLET_IMPACT_WORLD;
            worldHits++;
        }
        else
        {
            misses++;
        }
    }

    // Apply accumulated damage per target and store results for event
    for (int t = 0; t < targetCount && t < MAX_PELLET_BLAST_TARGETS; ++t)
    {
        int damage = std::min(targets[t].totalDamage, 400);
        glm::vec3 knockback = targets[t].totalKnockback;
        ServerDamageResult dmg = applyServerDamage(
            players, players[targets[t].id], shooter.id,
            damage, knockback, ServerDamageSource::Hitscan);
        queueServerDamageConfirmedEvent(
            sock, players, tick, totalPacketsOut, shooter.id, players[targets[t].id],
            damage, dmg, players[targets[t].id].pos + glm::vec3(0.0f, 0.0f, 0.8f),
            dir, knockback, ServerDamageSource::Hitscan,
            request->weapon, request->shotSerial);
        targets[t].healthAfter = dmg.healthAfter;
        targets[t].killed = dmg.killed;

        printf("[PELLET TARGET RESULT] serial=%u target=%u pelletsHit=%d "
               "head=%d torso=%d damage=%d healthBefore=%d healthAfter=%d "
               "knockback=(%.2f,%.2f,%.2f) killed=%d\n",
               request->shotSerial, targets[t].id, targets[t].pelletsHit,
               targets[t].headPellets, targets[t].torsoPellets,
               damage, dmg.healthBefore, dmg.healthAfter,
               knockback.x, knockback.y, knockback.z, (int)dmg.killed);
    }

    // Build and broadcast event
    PelletBlastEventPacket event{};
    event.header.type = PACKET_PELLET_BLAST_EVENT;
    event.header.tick = tick;
    event.shotSerial = request->shotSerial;
    event.clientTimeMs = request->clientTimeMs;
    event.shooterPlayerId = shooter.id;
    event.spreadSeed = request->spreadSeed;
    event.lastServerTick = tick;
    event.originX = origin.x; event.originY = origin.y; event.originZ = origin.z;
    event.baseDirX = dir.x; event.baseDirY = dir.y; event.baseDirZ = dir.z;
    event.weapon = request->weapon;
    event.pelletCount = (uint8_t)generated;
    event.targetCount = (uint8_t)std::min(targetCount, MAX_PELLET_BLAST_TARGETS);
    memcpy(event.pellets, results, sizeof(NetworkPelletResult) * generated);
    for (int t = 0; t < event.targetCount; ++t)
    {
        event.targets[t].targetPlayerId = targets[t].id;
        event.targets[t].totalDamage = (int16_t)std::min(targets[t].totalDamage, 32767);
        event.targets[t].healthAfter = (int16_t)std::clamp(targets[t].healthAfter, -32768, 32767);
        event.targets[t].knockX = (int16_t)std::clamp((int)targets[t].totalKnockback.x, -32768, 32767);
        event.targets[t].knockY = (int16_t)std::clamp((int)targets[t].totalKnockback.y, -32768, 32767);
        event.targets[t].knockZ = (int16_t)std::clamp((int)targets[t].totalKnockback.z, -32768, 32767);
        event.targets[t].pelletsHit = (uint8_t)targets[t].pelletsHit;
        event.targets[t].killed = targets[t].killed ? 1 : 0;
        auto victimIt = players.find(targets[t].id);
        event.targets[t].targetSpawnGeneration =
            victimIt != players.end() ? victimIt->second.spawnGeneration : 0;
    }

    for (const auto& kv : players)
    {
        serverSendToPlayer(sock, kv.second, &event, sizeof(event));
        ++totalPacketsOut;
    }

    printf("[PELLET BLAST SERVER RESULT] shooter=%u serial=%u weapon=%s "
           "pelletsGenerated=%d misses=%d worldHits=%d playerHits=%d "
           "targetsHit=%d eventBytes=%zu\n",
           shooter.id, request->shotSerial, weaponId,
           generated, misses, worldHits, playerHits, targetCount,
           sizeof(event));

    int totalDamage = 0;
    for (int i = 0; i < targetCount; ++i) totalDamage += targets[i].totalDamage;
    printf("[PELLET BLAST SERVER DAMAGE] serial=%u total=%d\n",
           request->shotSerial, totalDamage);
}

void handleGodballState(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        char* buffer, int bytes) {
    if (bytes < (int)sizeof(GodballStatePacket)) return;
    GodballStatePacket* pkt = reinterpret_cast<GodballStatePacket*>(buffer);
    auto it = players.find(pkt->ownerPlayerId);
    if (it == players.end()) return;
    ServerPlayer& p = it->second;
    p.godballX = pkt->posX;
    p.godballY = pkt->posY;
    p.godballZ = pkt->posZ;
    p.godballVx = pkt->velX;
    p.godballVy = pkt->velY;
    p.godballVz = pkt->velZ;
    p.godballActive = pkt->active != 0;
    for (auto& kv : players) {
        if (kv.first == pkt->ownerPlayerId) continue;
        serverSendToPlayer(sock, kv.second, buffer, bytes);
    }
}

void handleRagdollState(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        char* buffer, int bytes) {
    if (bytes < (int)sizeof(RagdollStatePacket)) return;
    RagdollStatePacket* pkt = reinterpret_cast<RagdollStatePacket*>(buffer);

    // The owning client is the authenticated sender. Normalize the ownership
    // field so receivers always attribute the pose to the sender.
    const uint32_t ownerId = pkt->header.playerId;
    auto it = players.find(ownerId);
    if (it == players.end()) return;
    pkt->ownerPlayerId = ownerId;

    // Store the pose for authoritative hit validation rewind. Mode-5 Luau rig
    // chunks beyond the first six slots are presentation channels only and are
    // not stored in the legacy six-limb RagdollReplicationPose history.
    ServerPlayer& p = it->second;
    const bool luauExtensionChunk =
        pkt->mode == RAGDOLL_NET_LUAU && pkt->header.reserved != 0;
    if (!luauExtensionChunk) {
        RagdollReplicationPose pose;
        pose.active = pkt->active != 0;
        pose.mode = pkt->mode;
        pose.sourceTick = pkt->sourceTick;
        pose.serverTick = pkt->header.tick;
        pose.ownershipRevision = pkt->ownershipRevision;
        pose.ownedMask = pkt->ownedMask;
        pose.rootPosition = {pkt->rootX, pkt->rootY, pkt->rootZ};
        pose.rootYaw = pkt->rootYaw;
        pose.count = static_cast<uint8_t>(
            pkt->count > kRagdollLimbCount ? kRagdollLimbCount : pkt->count);
        for (int i = 0; i < pose.count; ++i) {
            pose.limbs[i].position = {pkt->limbs[i].px, pkt->limbs[i].py, pkt->limbs[i].pz};
            pose.limbs[i].orientation = glm::normalize(glm::quat(
                pkt->limbs[i].qw, pkt->limbs[i].qx,
                pkt->limbs[i].qy, pkt->limbs[i].qz));
            pose.limbs[i].hitCenter = {pkt->limbs[i].hx, pkt->limbs[i].hy, pkt->limbs[i].hz};
            // The hitbox comes from the owning client; clamp the extents so a
            // malformed or hostile packet cannot claim an oversized hitbox.
            pose.limbs[i].hitHalf = glm::clamp(
                glm::vec3(pkt->limbs[i].hhx, pkt->limbs[i].hhy, pkt->limbs[i].hhz),
                glm::vec3(0.0f), glm::vec3(1.0f));
        }
        if (pose.active) {
            p.hasRagdollPose = true;
            ServerPlayer::RagdollPoseSample sample;
            sample.pose = pose;
            sample.tick = pkt->sourceTick;
            p.ragdollHistory.push_back(sample);
            while (p.ragdollHistory.size() > 32)
                p.ragdollHistory.pop_front();
        } else {
            p.hasRagdollPose = false;
            p.ragdollHistory.clear();
        }
    }

    for (auto& kv : players) {
        if (kv.first == ownerId) continue;
        serverSendToPlayer(sock, kv.second, buffer, bytes);
    }
}

void handleGodballHitClaim(SOCKET sock,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           std::unordered_map<uint32_t, ServerNpc>& npcs,
                           const HeadlessWorld& world,
                           char* buffer, int bytes,
                           uint32_t tick, uint64_t& totalPacketsOut) {
    if (bytes < (int)sizeof(GodballHitClaimPacket)) return;
    GodballHitClaimPacket* pkt = reinterpret_cast<GodballHitClaimPacket*>(buffer);

    auto attackerIt = players.find(pkt->attackerId);
    if (attackerIt == players.end()) {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_CLAIM_REJECT reason=attacker-not-found attacker=%u",
            pkt->attackerId);
        return;
    }
    ServerPlayer& attacker = attackerIt->second;
    if (attacker.dead || attacker.spawnState != ServerPlayer::Active) {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_CLAIM_REJECT reason=attacker-inactive attacker=%u dead=%d state=%d",
            pkt->attackerId, (int)attacker.dead, (int)attacker.spawnState);
        return;
    }

    const WeaponDefinition* def = WeaponRegistry::instance().get("godball");
    if (!def) {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_CLAIM_REJECT reason=definition-missing");
        return;
    }

    const int intDamage = std::max(1, (int)std::round(
        WeaponGodball::damageFromSpeed(*def, pkt->ballSpeed)));
    const glm::vec3 normal = glm::length(glm::vec3(pkt->normalX, pkt->normalY, pkt->normalZ)) > 0.001f
        ? glm::normalize(glm::vec3(pkt->normalX, pkt->normalY, pkt->normalZ))
        : glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 knockback = normal * std::max(1.0f, intDamage * 0.75f);
    const glm::vec3 hitPos(pkt->hitX, pkt->hitY, pkt->hitZ);
    const uint32_t contactTick = pkt->simulationTick != 0
        ? pkt->simulationTick : tick;
    const uint32_t contactId = pkt->contactSerial != 0
        ? pkt->contactSerial : contactTick;

    ServerContactRequest contact;
    contact.attacker = {attacker.id, ServerActorKind::Player, &attacker, nullptr};
    contact.victimId = pkt->targetId;
    contact.kind = ServerContactKind::Deathball;
    contact.origin = hitPos;
    contact.point = hitPos;
    contact.normal = normal;
    contact.damage = intDamage;
    contact.knockback = knockback;
    contact.source = ServerDamageSource::PhysicalContact;
    contact.weaponId = def->id;
    contact.weaponDisplayName = def->displayName;
    contact.serverTick = tick;
    contact.contactTick = contactTick;
    contact.maxContactAgeTicks = 600;
    contact.eventId = pkt->contactSerial;
    contact.contactId = contactId;
    contact.hitTolerance = 0.75f;
    contact.validateHitVolume = true;
    contact.world = &world;
    contact.dedupe = true;

    // NPC entity IDs are authoritative. Resolve NPCs before players so an
    // accidental ID overlap cannot route an NPC hit through player damage.
    auto npcIt = npcs.find(pkt->targetId);
    if (npcIt != npcs.end()) {
        ServerNpc& npc = npcIt->second;
        contact.victimKind = ServerActorKind::Npc;
        contact.victimGeneration = npc.transformEpoch;
        const ServerContactResult contactResult =
            resolveServerContact(players, npcs, contact);
        if (!contactResult.accepted) {
            Debug::warn(Debug::Category::Weapons,
                "[GODBALL_DBG] SERVER_CLAIM_REJECT targetNpc=%u reason=%s",
                npc.entityId, contactResult.rejectionReason.c_str());
            return;
        }
        const ServerDamageResult& result = contactResult.damage;

        const glm::vec3 origin = attacker.pos;
        const glm::vec3 dir = glm::length(hitPos - origin) > 0.001f
            ? glm::normalize(hitPos - origin) : normal;

        broadcastNpcDamageEvent(
            sock, players, tick, totalPacketsOut,
            pkt->attackerId, npc, intDamage, result.killed,
            origin, hitPos, dir, normal, NETWORK_WEAPON_GODBALL);

        if (result.killed) {
            const char* killWeaponId = networkWeaponTypeName(NETWORK_WEAPON_GODBALL);
            std::string killWeaponDisplay = killWeaponId;
            if (const WeaponDefinition* wd = WeaponRegistry::instance().get(killWeaponId))
                if (!wd->displayName.empty()) killWeaponDisplay = wd->displayName;
            serverGamemodeRecordKill(sock, players, &npcs,
                pkt->attackerId, ENTITY_PLAYER, npc.entityId, ENTITY_NPC,
                killWeaponId, killWeaponDisplay, contactId,
                attacker.pos, npc.pos, tick, totalPacketsOut);
        }
        return;
    }

    // No NPC matched, so now try a player target.
    auto targetIt = players.find(pkt->targetId);
    if (targetIt == players.end()) {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_CLAIM_REJECT reason=npc-not-found attacker=%u targetNpc=%u serverNpcCount=%zu",
            pkt->attackerId, pkt->targetId, npcs.size());
        return;
    }

    ServerPlayer& target = targetIt->second;
    contact.victimKind = ServerActorKind::Player;
    contact.victimGeneration = pkt->spawnGeneration;
    const ServerContactResult contactResult =
        resolveServerContact(players, npcs, contact);
    if (!contactResult.accepted) {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_CLAIM_REJECT target=%u reason=%s",
            target.id, contactResult.rejectionReason.c_str());
        return;
    }

    queueServerDamageConfirmedEvent(
        sock, players, tick, totalPacketsOut,
        pkt->attackerId, target, intDamage, contactResult.damage,
        hitPos, normal, knockback, ServerDamageSource::PhysicalContact,
        NETWORK_WEAPON_GODBALL, contactId, 0, 0, def->id);
}
static float pointSegmentDistance(const glm::vec3& point,
                                  const glm::vec3& a,
                                  const glm::vec3& b)
{
    const glm::vec3 ab = b - a;
    const float lengthSq = glm::dot(ab, ab);
    if (lengthSq <= 0.000001f)
        return glm::length(point - a);
    const float t = glm::clamp(glm::dot(point - a, ab) / lengthSq, 0.0f, 1.0f);
    return glm::length(point - (a + ab * t));
}

static bool handleGenericMeleeContactBatch(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    const HeadlessWorld& world,
    const SpyKnifeContactBatchPacket& batch,
    ServerPlayer& attacker,
    const WeaponDefinition& def,
    uint32_t tick,
    uint64_t& totalPacketsOut)
{
    const WeaponData::MeleeMoveSet* set =
        WeaponData::MeleeMoveSetRegistry::instance().get(def.id);
    if (!set)
        return false;

    const float tolerance = std::max(0.0f, def.meleeContact.claimToleranceM);
    const float targetBodyRadius = std::max(0.05f,
        def.meleeContact.targetRadiusM);
    const float maxBoxHalf = 8.0f;
    const float maxBoxDiagonal = 24.0f;
    const float maxImpactSpeed = std::max(1.0f,
        WeaponExecution::paramOr(def, "maxImpactSpeed", 250.0f));
    const uint8_t count = std::min<uint8_t>(batch.contactCount,
                                            SPYKNIFE_CONTACT_BATCH_MAX);

    ServerActorRef attackerRef{attacker.id, ServerActorKind::Player, &attacker, nullptr};

    for (uint8_t i = 0; i < count; ++i)
    {
        const SpyKnifeContact& pkt = batch.contacts[i];
        const bool boxClaim = (pkt.reserved & 1u) != 0;
        constexpr uint32_t kMaxFutureContactTicks = 120;
        const bool futureContact =
            pkt.contactTick > tick + kMaxFutureContactTicks;
        const bool staleContact =
            pkt.contactTick <= tick && tick - pkt.contactTick > 600;
        if (pkt.targetId == 0 || pkt.contactId == 0 ||
            futureContact || staleContact ||
            !std::isfinite(pkt.hitX) || !std::isfinite(pkt.hitY) ||
            !std::isfinite(pkt.hitZ) ||
            !std::isfinite(pkt.impactSpeed) ||
            !std::isfinite(pkt.impactDirectness) ||
            pkt.actionElapsedTicks > 600)
        {
            const char* reason = futureContact ? "future_contact"
                : (staleContact ? "stale_contact" : "invalid_contact");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "malformed, future, or stale melee contact claim", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"contact_tick", pkt.contactTick},
                               {"server_tick", tick},
                               {"delta_ticks", (int64_t)pkt.contactTick - (int64_t)tick},
                               {"stage", "claim_time"},
                               {"reason", reason}});
            continue;
        }
        const uint32_t contactTick = std::min(pkt.contactTick, tick);

        const uint64_t dedupeKey =
            (static_cast<uint64_t>(pkt.targetId) << 32) | pkt.contactTick;
        if (attacker.meleeClaimedTargetTicks.count(dedupeKey))
            continue;

        const glm::vec3 center(pkt.boxCenterX, pkt.boxCenterY, pkt.boxCenterZ);
        const glm::vec3 half(std::max(0.001f, pkt.boxHalfX),
                             std::max(0.001f, pkt.boxHalfY),
                             std::max(0.001f, pkt.boxHalfZ));
        glm::vec3 axes[3] = {
            glm::vec3(pkt.boxAxis0X, pkt.boxAxis0Y, pkt.boxAxis0Z),
            glm::vec3(pkt.boxAxis1X, pkt.boxAxis1Y, pkt.boxAxis1Z),
            glm::vec3(pkt.boxAxis2X, pkt.boxAxis2Y, pkt.boxAxis2Z)
        };
        for (glm::vec3& axis : axes)
        {
            if (glm::length(axis) < 0.001f)
                axis = glm::vec3(0, 0, 1);
            axis = glm::normalize(axis);
        }
        const float boxDiagonal = glm::length(half) * 2.0f;
        if (!std::isfinite(center.x) || !std::isfinite(center.y) ||
            !std::isfinite(center.z) || !std::isfinite(half.x) ||
            !std::isfinite(half.y) || !std::isfinite(half.z) ||
            half.x > maxBoxHalf || half.y > maxBoxHalf ||
            half.z > maxBoxHalf || boxDiagonal > maxBoxDiagonal ||
            pkt.impactSpeed < 0.0f || pkt.impactSpeed > maxImpactSpeed ||
            pkt.impactDirectness < 0.0f || pkt.impactDirectness > 1.0f)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "claimed melee contact volume exceeds configured bounds", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"half", {half.x, half.y, half.z}},
                               {"diagonal", boxDiagonal},
                               {"max_diagonal", maxBoxDiagonal},
                               {"box_claim", boxClaim},
                               {"stage", "bounds"},
                               {"reason", "invalid_contact_bounds"}});
            continue;
        }

        // Honor the client's target namespace. Player and NPC ids come from
        // different allocators and must not be resolved by lookup order.
        ServerNpc* npc = nullptr;
        ServerPlayer* playerTarget = nullptr;
        if (pkt.targetIsNpc)
        {
            auto npcIt = npcs.find(pkt.targetId);
            if (npcIt != npcs.end())
                npc = &npcIt->second;
        }
        else
        {
            auto playerIt = players.find(pkt.targetId);
            if (playerIt != players.end())
                playerTarget = &playerIt->second;
        }
        if (!npc && !playerTarget)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "melee claim target not found", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"stage", "eligibility"},
                               {"reason", "target_not_found"}});
            continue;
        }
        if (npc && npc->health <= 0)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "melee claim target is dead", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"stage", "eligibility"},
                               {"reason", "target_dead"}});
            continue;
        }
        if (npc && serverFriendlyFireBlocks(attacker.id, false, npc->entityId, true,
                                            players, npcs, "melee-melee-claim", tick))
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "melee claim target is friendly", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"target_health", npc->health},
                               {"stage", "eligibility"},
                               {"reason", "friendly_fire"}});
            continue;
        }
        if (playerTarget && (playerTarget->dead ||
                             playerTarget->spawnState != ServerPlayer::Active))
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "melee claim player target is not active", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"stage", "eligibility"},
                               {"reason", "target_inactive"}});
            continue;
        }

        const uint32_t targetGeneration = npc
            ? npc->transformEpoch : playerTarget->spawnGeneration;
        if (pkt.targetGeneration != 0 && pkt.targetGeneration != targetGeneration)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "melee claim target generation changed", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"claimed_generation", pkt.targetGeneration},
                               {"server_generation", targetGeneration},
                               {"stage", "generation"},
                               {"reason", "target_generation_changed"}});
            continue;
        }

        glm::vec3 targetPos = npc ? npc->pos : playerTarget->pos;
        float targetYaw = npc ? npc->yaw : playerTarget->yaw;
        if (npc)
            getNpcPoseAtTick(*npc, contactTick, targetPos, targetYaw);
        else
            getPlayerPoseAtTick(*playerTarget, contactTick, targetPos, targetYaw);
        const glm::vec3 hitPos(pkt.hitX, pkt.hitY, pkt.hitZ);
        const float targetRadius = targetBodyRadius + tolerance;
        const float allowedDistance = glm::length(half) + targetRadius;
        const float bodyHeights[] = {0.35f, 0.95f, 1.55f};
        auto targetOverlapAt = [&](const glm::vec3& pose, float& distance) {
            bool overlap = false;
            distance = std::numeric_limits<float>::max();
            for (float height : bodyHeights)
            {
                const glm::vec3 bodyPoint = pose + glm::vec3(0.0f, 0.0f, height);
                overlap = overlap ||
                    spyKnifeObbSphereOverlap(center, half, axes, bodyPoint,
                                               targetRadius);
                distance = std::min(distance, glm::length(bodyPoint - center));
                if (glm::length(bodyPoint - hitPos) <= targetRadius)
                    overlap = true;
            }
            return overlap;
        };
        bool contactOverlap = false;
        float contactDistance = std::numeric_limits<float>::max();
        uint32_t validationTick = contactTick;
        bool currentPoseFallback = false;
        contactOverlap = targetOverlapAt(targetPos, contactDistance);
        if (!contactOverlap)
        {
            const glm::vec3 currentPose = npc ? npc->pos : playerTarget->pos;
            float currentDistance = std::numeric_limits<float>::max();
            if (targetOverlapAt(currentPose, currentDistance))
            {
                contactOverlap = true;
                contactDistance = currentDistance;
                validationTick = tick;
                currentPoseFallback = true;
            }
        }
        if (!contactOverlap && contactDistance > allowedDistance)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "claimed contact volume is outside the target collision radius", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"distance", contactDistance},
                               {"allowed_distance", allowedDistance},
                               {"tolerance", tolerance},
                               {"box_claim", boxClaim},
                               {"stage", "shape"},
                               {"reason", "outside_claim_radius"}});
            continue;
        }
        glm::vec3 attackerContactPos = attacker.pos;
        float attackerContactYaw = attacker.yaw;
        getPlayerPoseAtTick(attacker, contactTick, attackerContactPos,
                            attackerContactYaw);
        float reach = glm::length(hitPos - attackerContactPos);
        const float maxReach = std::max(
            def.meleeContact.maxReachM,
            glm::length(half) + targetRadius + 2.0f);
        bool currentReachFallback = false;
        if (reach > maxReach)
        {
            const float currentReach = glm::length(hitPos - attacker.pos);
            if (currentReach <= maxReach)
            {
                reach = currentReach;
                attackerContactPos = attacker.pos;
                currentReachFallback = true;
            }
        }
        if (reach > maxReach)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "claimed blade target is beyond the weapon reach", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"reach", reach},
                               {"max_reach", maxReach},
                               {"stage", "reach"},
                               {"reason", "out_of_reach"}});
            continue;
        }
        {
            const glm::vec3 toTarget = hitPos - attackerContactPos;
            const float distance = glm::length(toTarget);
            glm::vec3 blockedPos{0.0f};
            glm::vec3 blockedNormal{0.0f};
            if (def.meleeContact.occlusion && distance > 0.5f &&
                serverRaycastWorld(attackerContactPos, toTarget / distance,
                                   distance - 0.1f, world,
                                   blockedPos, blockedNormal))
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Errors,
                    "melee.contact.claim.rejected", std::to_string(attacker.id),
                    "claimed melee contact is blocked by world geometry", tick,
                    nlohmann::json{{"attacker", attacker.id},
                                   {"target", pkt.targetId},
                                   {"contact_id", pkt.contactId},
                                   {"distance", distance},
                                   {"stage", "occlusion"},
                                   {"reason", "world_occluded"}});
                continue;
            }
        }

        const int elapsed = pkt.actionElapsedTicks != 0
            ? (int)pkt.actionElapsedTicks
            : (int)(pkt.contactTick - attacker.meleeActionStartTick);
        const WeaponData::MeleeAction* action = nullptr;
        if (set && pkt.actionIndex < set->actions.size())
        {
            action = &set->actions[pkt.actionIndex];
        }
        else
        {
            const std::string& claimActionId = attacker.meleeActionActive
                ? attacker.meleeActionId : attacker.lastMeleeActionId;
            action = set && !claimActionId.empty()
                ? set->find(claimActionId) : nullptr;
        }
        const bool actionActive = action &&
            elapsed >= action->windup.ticks &&
            elapsed < action->windup.ticks + action->active.ticks &&
            (!def.meleeContact.enabled || action->contactDamageMultiplier > 1.0f);
        const float force = glm::clamp(pkt.impactSpeed /
            std::max(1.0f, action && action->contactMaxForceSpeed >= 0.0f
                ? action->contactMaxForceSpeed
                : WeaponExecution::paramOr(def, "contactMaxForceSpeed", 22.0f)),
            0.0f, 1.0f) * glm::clamp(pkt.impactDirectness, 0.0f, 1.0f);
        float minDamage = WeaponExecution::paramOr(def, "contactMinDamage", 1.0f);
        float maxDamage = WeaponExecution::paramOr(def, "contactMaxDamage",
                                                   (float)def.damage);
        float minKnockback = WeaponExecution::paramOr(def, "contactMinKnockback", 0.5f);
        float maxKnockback = WeaponExecution::paramOr(def, "contactMaxKnockback", 40.0f);
        float multiplier = 1.0f;
        if (action && actionActive)
        {
            if (action->contactMinDamage >= 0.0f) minDamage = action->contactMinDamage;
            if (action->contactMaxDamage >= 0.0f) maxDamage = action->contactMaxDamage;
            if (action->contactMinKnockback >= 0.0f) minKnockback = action->contactMinKnockback;
            if (action->contactMaxKnockback >= 0.0f) maxKnockback = action->contactMaxKnockback;
            multiplier = std::max(0.0f, action->contactDamageMultiplier);
        }
        float revMultiplier = 1.0f;
        {
            const float revMax = WeaponExecution::paramOr(def, "revDamageMultiplier", 1.0f);
            const float revDecay = WeaponExecution::paramOr(def, "revDecayTicks", 0.0f);
            if (revMax > 1.0f && revDecay > 0.0f && elapsed > 0)
            {
                const float t = glm::clamp(
                    (float)elapsed / revDecay, 0.0f, 1.0f);
                revMultiplier = 1.0f + (revMax - 1.0f) * (1.0f - t);
            }
        }
        const int damage = WeaponExecution::computeMeleeContactDamage(
            minDamage, maxDamage, force, multiplier, revMultiplier,
            def.meleeContact.damageScale);
        glm::vec3 kbDir = hitPos - attacker.pos;
        if (glm::length(kbDir) < 0.001f)
            kbDir = axes[0];
        kbDir = glm::normalize(kbDir);
        const glm::vec3 knockback = WeaponExecution::computeMeleeContactKnockback(
            kbDir, minKnockback, maxKnockback, force,
            def.meleeContact.forceScale);

        ServerContactRequest contact;
        contact.attacker = attackerRef;
        contact.victimId = npc ? npc->entityId : playerTarget->id;
        contact.victimKind = npc ? ServerActorKind::Npc : ServerActorKind::Player;
        contact.victimGeneration = npc ? npc->transformEpoch : playerTarget->spawnGeneration;
        contact.kind = ServerContactKind::Melee;
        contact.origin = attacker.pos;
        contact.point = hitPos;
        contact.normal = kbDir;
        contact.damage = damage;
        contact.knockback = knockback;
        contact.source = ServerDamageSource::PhysicalContact;
        contact.weaponId = def.id;
        contact.weaponDisplayName = def.displayName;
        contact.serverTick = tick;
        contact.contactTick = contactTick;
        contact.maxContactAgeTicks = 600;
        contact.eventId = pkt.contactId;
        contact.contactId = pkt.contactId;
        contact.hitTolerance = 0.5f;
        contact.validateHitVolume = false;
        const ServerContactResult contactResult =
            resolveServerContact(players, npcs, contact);
        const ServerDamageResult result = contactResult.damage;
        if (!result.applied)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "melee.contact.claim.rejected", std::to_string(attacker.id),
                "authoritative damage owner rejected the melee claim", tick,
                nlohmann::json{{"attacker", attacker.id},
                               {"target", pkt.targetId},
                               {"contact_id", pkt.contactId},
                               {"contact_tick", pkt.contactTick},
                               {"damage", damage},
                               {"stage", "contact_resolution"},
                               {"reason", contactResult.rejectionReason},
                               {"damage_rejection", result.rejectionReason}});
            continue;
        }


        attacker.meleeClaimedTargetTicks.insert(dedupeKey);
        attacker.meleeClaimedTargetTickOrder.push_back(dedupeKey);
        while (attacker.meleeClaimedTargetTickOrder.size() > 512)
        {
            attacker.meleeClaimedTargetTicks.erase(
                attacker.meleeClaimedTargetTickOrder.front());
            attacker.meleeClaimedTargetTickOrder.pop_front();
        }

        if (npc)
        {
            const bool killed = result.killed;
            broadcastNpcDamageEvent(
                sock, players, tick, totalPacketsOut,
                attacker.id, *npc, damage, killed,
                attacker.pos, hitPos, kbDir, kbDir,
                networkWeaponTypeForDefinition(def));
            if (killed)
                serverGamemodeRecordKill(
                    sock, players, &npcs, attacker.id, ENTITY_PLAYER,
                    npc->entityId, ENTITY_NPC, def.id, def.displayName,
                    pkt.contactId, attacker.pos, npc->pos, tick,
                    totalPacketsOut);
        }
        else
        {
            queueServerDamageConfirmedEvent(
                sock, players, tick, totalPacketsOut,
                attacker.id, *playerTarget, damage, result,
                hitPos, kbDir, knockback, ServerDamageSource::PhysicalContact,
                networkWeaponTypeForDefinition(def), pkt.contactId,
                0, 0, def.id);
        }

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "melee.contact.claim.accepted", std::to_string(attacker.id),
            "client melee claimed shape accepted and applied", tick,
            nlohmann::json{{"attacker", attacker.id},
                           {"target", pkt.targetId},
                           {"target_kind", npc ? "npc" : "player"},
                           {"target_generation", targetGeneration},
                           {"contact_id", pkt.contactId},
                           {"contact_tick", pkt.contactTick},
                           {"validation_tick", validationTick},
                           {"current_pose_fallback", currentPoseFallback},
                           {"current_reach_fallback", currentReachFallback},
                           {"stage", "accepted"},
                           {"box_claim", boxClaim},
                           {"claimed_center", {center.x, center.y, center.z}},
                           {"claimed_half", {half.x, half.y, half.z}},
                           {"validate_hit_volume", false},
                           {"hit_tolerance", contact.hitTolerance},
                           {"client_action_elapsed", pkt.actionElapsedTicks},
                           {"server_action_elapsed", (int)(tick - attacker.meleeActionStartTick)},
                           {"weapon", def.id},
                           {"action", action ? action->id : ""},
                           {"server_action_active", attacker.meleeActionActive},
                           {"action_active", actionActive},
                           {"force", force},
                           {"damage_multiplier", multiplier},
                           {"rev_multiplier", revMultiplier},
                           {"distance", contactDistance},
                           {"allowed_distance", allowedDistance},
                           {"tolerance", tolerance},
                           {"damage", damage},
                           {"health_before", result.healthBefore},
                           {"health_after", result.healthAfter},
                           {"killed", result.killed}});
    }
    return true;
}

// Cache repair 2026-11-28: this TU's object was skipped by the incremental
// build while server-packets.cpp still referenced the handler, producing an
// undefined-symbol link. A content edit forces this translation unit to rebuild.
// The shared object cache was also quarantined after a second distinct missing
// symbol in the next attempt (build/game/objects/b10e3a31b3ae8637 ->
// b10e3a31b3ae8637.bak-20261128T174023Z), so this build is intentionally cold.
void handleSpyKnifeHitClaim(SOCKET sock,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            const HeadlessWorld& world,
                            char* buffer, int bytes,
                            uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(SpyKnifeContactBatchPacket)) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=short_batch bytes=%d expected=%zu serverTick=%u",
            bytes, sizeof(SpyKnifeContactBatchPacket), tick);
        return;
    }
    SpyKnifeContactBatchPacket* batch = reinterpret_cast<SpyKnifeContactBatchPacket*>(buffer);

    auto attackerIt = players.find(batch->attackerId);
    if (attackerIt == players.end()) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=attacker_not_found attacker=%u serverTick=%u",
            batch->attackerId, tick);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "melee.contact.batch.rejected", std::to_string(batch->attackerId),
            "melee contact batch attacker was not found", tick,
            nlohmann::json{{"attacker", batch->attackerId},
                           {"batch_id", batch->batchId},
                           {"count", (int)batch->contactCount},
                           {"stage", "attacker"},
                           {"reason", "attacker_not_found"}});
        return;
    }
    ServerPlayer& attacker = attackerIt->second;

    if (attacker.dead || attacker.spawnState != ServerPlayer::Active) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=attacker_inactive attacker=%u dead=%d spawnState=%d serverTick=%u",
            batch->attackerId, (int)attacker.dead, (int)attacker.spawnState, tick);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "melee.contact.batch.rejected", std::to_string(attacker.id),
            "melee contact batch attacker was inactive", tick,
            nlohmann::json{{"attacker", attacker.id},
                           {"batch_id", batch->batchId},
                           {"count", (int)batch->contactCount},
                           {"dead", attacker.dead},
                           {"spawn_state", (int)attacker.spawnState},
                           {"stage", "attacker"},
                           {"reason", "attacker_inactive"}});
        return;
    }

    if (batch->attackerSpawnGeneration != attacker.spawnGeneration) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=spawn_generation attacker=%u claimed=%u server=%u serverTick=%u",
            batch->attackerId, batch->attackerSpawnGeneration,
            attacker.spawnGeneration, tick);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "melee.contact.batch.rejected", std::to_string(attacker.id),
            "melee contact batch claimed a stale attacker generation", tick,
            nlohmann::json{{"attacker", attacker.id},
                           {"batch_id", batch->batchId},
                           {"count", (int)batch->contactCount},
                           {"claimed_generation", batch->attackerSpawnGeneration},
                           {"server_generation", attacker.spawnGeneration},
                           {"stage", "attacker_generation"},
                           {"reason", "attacker_spawn_generation_changed"}});
        return;
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "melee.contact.batch.received", std::to_string(attacker.id),
        "server received a melee contact batch", tick,
        nlohmann::json{{"attacker", attacker.id},
                       {"batch_id", batch->batchId},
                       {"count", (int)batch->contactCount},
                       {"equipped_weapon", attacker.equippedWeaponId},
                       {"attacker_spawn_generation", attacker.spawnGeneration},
                       {"batch_spawn_generation", batch->attackerSpawnGeneration}});

    // Generic physical-contact melee claims (SwordSword/mace/chainsaw) share
    // the existing contact-batch transport but use the lenient blade claim
    // validator instead of Spy Knife's OBB/sphere model.
    const WeaponDefinition* equippedDef =
        WeaponRegistry::instance().get(attacker.equippedWeaponId);
    if (equippedDef &&
        equippedDef->behaviorType == WeaponBehaviorType::Swordsword &&
        equippedDef->executionType == WeaponExecutionType::PhysicalContact)
    {
        if (handleGenericMeleeContactBatch(sock, players, npcs, world, *batch,
                                           attacker, *equippedDef, tick,
                                           totalPacketsOut))
            return;
    }

    bool hasSpyKnife = false;
    for (const std::string& id : attacker.ownedWeaponIds) {
        const WeaponDefinition* d = WeaponRegistry::instance().get(id);
        if (!d || d->behaviorType != WeaponBehaviorType::SpyKnife)
            continue;
        const int logicalSlot = serverCommunityWeaponLogicalSlot(attacker, d->id);
        const int nativeSlot = logicalSlot > 0
            ? serverCommunityWeaponNativeSlot(attacker, logicalSlot) : d->slot;
        // Community weapon sets use logical slots (Stable Weapons puts the
        // knife in slot 4), while the weapon definition uses its native slot
        // (Spy Knife is native slot 12). Accept either representation because
        // the replicated player state may be before or after equip reconcile.
        if (attacker.equippedSlot == d->slot ||
            attacker.equippedSlot == logicalSlot ||
            attacker.equippedSlot == nativeSlot) {
            hasSpyKnife = true;
            Debug::log(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] EQUIP_RESOLVED attacker=%u weapon=%s equippedSlot=%d logicalSlot=%d nativeSlot=%d",
                batch->attackerId, d->id.c_str(), attacker.equippedSlot,
                logicalSlot, nativeSlot);
            break;
        }
    }
    if (!hasSpyKnife) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=knife_not_equipped attacker=%u equippedSlot=%d ownedWeapons=%zu serverTick=%u",
            batch->attackerId, attacker.equippedSlot, attacker.ownedWeaponIds.size(), tick);
        return;
    }

    const WeaponDefinition* def = nullptr;
    for (const std::string& id : attacker.ownedWeaponIds) {
        const WeaponDefinition* d = WeaponRegistry::instance().get(id);
        if (!d || d->behaviorType != WeaponBehaviorType::SpyKnife)
            continue;
        const int logicalSlot = serverCommunityWeaponLogicalSlot(attacker, d->id);
        const int nativeSlot = logicalSlot > 0
            ? serverCommunityWeaponNativeSlot(attacker, logicalSlot) : d->slot;
        if (attacker.equippedSlot == d->slot ||
            attacker.equippedSlot == logicalSlot ||
            attacker.equippedSlot == nativeSlot) {
            def = d;
            break;
        }
    }
    if (!def) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] REJECT reason=knife_definition_missing attacker=%u equippedSlot=%d serverTick=%u",
            batch->attackerId, attacker.equippedSlot, tick);
        return;
    }

    const uint8_t count = std::min<uint8_t>(batch->contactCount, SPYKNIFE_CONTACT_BATCH_MAX);
    const float serverContactRadius = std::max(0.5f,
        WeaponExecution::paramOr(*def, "serverContactRadius", 3.0f));
    Debug::warn(Debug::Category::Weapons,
        "[SPYKNIFE_AUTH] BATCH attacker=%u count=%u contactCountRaw=%u serverTick=%u attackerPos=(%.2f,%.2f,%.2f) contactRadius=%.2f hitboxHalf=(%.2f,%.2f,%.2f)",
        batch->attackerId, (unsigned)count, (unsigned)batch->contactCount, tick,
        attacker.pos.x, attacker.pos.y, attacker.pos.z, serverContactRadius,
        WeaponExecution::paramOr(*def, "hitboxHalfX", 0.5f),
        WeaponExecution::paramOr(*def, "hitboxHalfY", 0.5f),
        WeaponExecution::paramOr(*def, "hitboxHalfZ", 0.5f));
    for (uint8_t i = 0; i < count; ++i) {
        const SpyKnifeContact& pkt = batch->contacts[i];
        if (pkt.targetId == 0 || pkt.contactId == 0 || pkt.contactTick > tick ||
            tick - pkt.contactTick > 600 || !std::isfinite(pkt.hitX) ||
            !std::isfinite(pkt.hitY) || !std::isfinite(pkt.hitZ)) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] CONTACT_REJECT reason=invalid_contact attacker=%u index=%u target=%u contactId=%u contactTick=%u serverTick=%u",
                batch->attackerId, (unsigned)i, pkt.targetId, pkt.contactId,
                pkt.contactTick, tick);
            continue;
        }
        const uint32_t contactTick = std::min(pkt.contactTick, tick);
        const glm::vec3 boxCenter(pkt.boxCenterX, pkt.boxCenterY, pkt.boxCenterZ);
        const glm::vec3 boxHalf(pkt.boxHalfX, pkt.boxHalfY, pkt.boxHalfZ);
        const glm::vec3 boxAxes[3] = {
            glm::vec3(pkt.boxAxis0X, pkt.boxAxis0Y, pkt.boxAxis0Z),
            glm::vec3(pkt.boxAxis1X, pkt.boxAxis1Y, pkt.boxAxis1Z),
            glm::vec3(pkt.boxAxis2X, pkt.boxAxis2Y, pkt.boxAxis2Z)
        };
        const bool finiteBox = std::isfinite(boxCenter.x) && std::isfinite(boxCenter.y) && std::isfinite(boxCenter.z) &&
            std::isfinite(boxHalf.x) && std::isfinite(boxHalf.y) && std::isfinite(boxHalf.z) &&
            boxHalf.x > 0.0f && boxHalf.y > 0.0f && boxHalf.z > 0.0f;
        const bool validAxes = finiteBox &&
            std::abs(glm::length(boxAxes[0]) - 1.0f) < 0.15f &&
            std::abs(glm::length(boxAxes[1]) - 1.0f) < 0.15f &&
            std::abs(glm::length(boxAxes[2]) - 1.0f) < 0.15f &&
            std::abs(glm::dot(boxAxes[0], boxAxes[1])) < 0.2f &&
            std::abs(glm::dot(boxAxes[0], boxAxes[2])) < 0.2f &&
            std::abs(glm::dot(boxAxes[1], boxAxes[2])) < 0.2f;
        const float maxHalfX = WeaponExecution::paramOr(*def, "hitboxHalfX", 0.5f) * 1.25f;
        const float maxHalfY = WeaponExecution::paramOr(*def, "hitboxHalfY", 0.5f) * 1.25f;
        const float maxHalfZ = WeaponExecution::paramOr(*def, "hitboxHalfZ", 0.5f) * 1.25f;
        const float targetBodyRadius = std::max(0.25f,
            WeaponExecution::paramOr(*def, "serverTargetBodyRadius", 1.25f));
        if (!validAxes || boxHalf.x > maxHalfX || boxHalf.y > maxHalfY || boxHalf.z > maxHalfZ) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] CONTACT_REJECT reason=invalid_hitbox attacker=%u target=%u contactId=%u contactTick=%u serverTick=%u",
                batch->attackerId, pkt.targetId, pkt.contactId, pkt.contactTick, tick);
            continue;
        }
        const float maxImpactSpeed = std::max(0.0f,
            WeaponExecution::paramOr(*def, "maxImpactSpeed", 250.0f));
        const float maxImpactForce = std::max(0.0f,
            WeaponExecution::paramOr(*def, "maxImpactForce", 250.0f));
        if (!std::isfinite(pkt.impactSpeed) || !std::isfinite(pkt.impactForce) ||
            !std::isfinite(pkt.impactDirectness) || pkt.impactSpeed < 0.0f ||
            pkt.impactForce < 0.0f || pkt.impactDirectness < 0.0f ||
            pkt.impactDirectness > 1.0f || pkt.impactSpeed > maxImpactSpeed ||
            pkt.impactForce > maxImpactForce) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] CONTACT_REJECT reason=invalid_impact attacker=%u target=%u speed=%.2f force=%.2f directness=%.2f",
                batch->attackerId, pkt.targetId, pkt.impactSpeed,
                pkt.impactForce, pkt.impactDirectness);
            continue;
        }
        const float boxReach = glm::length(boxHalf) + serverContactRadius;
        if (glm::length(boxCenter - attacker.pos) > boxReach) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] CONTACT_REJECT reason=hitbox_origin attacker=%u target=%u centerDist=%.2f limit=%.2f contactId=%u",
                batch->attackerId, pkt.targetId, glm::length(boxCenter - attacker.pos), boxReach, pkt.contactId);
            continue;
        }
        const SpyKnifeDamage::Result damageResult = SpyKnifeDamage::evaluate(
            *def, {pkt.impactSpeed, pkt.impactForce, pkt.impactDirectness},
            pkt.isBackstab != 0);
        const int damage = std::max(1, (int)std::round(damageResult.damage));
        const float kbStrength = damageResult.knockback;
        glm::vec3 hitPos(pkt.hitX, pkt.hitY, pkt.hitZ);

        // NPC entity IDs are authoritative. Resolve NPCs before players.
        auto npcIt = npcs.find(pkt.targetId);
        if (npcIt != npcs.end()) {
        ServerNpc& npc = npcIt->second;
            if (serverFriendlyFireBlocks(
                    batch->attackerId, false, npc.entityId, true,
                    players, npcs, "spyknife-player-to-npc", tick))
            {
                Debug::log(Debug::Category::Weapons,
                    "[SPYKNIFE NPC DAMAGE BLOCKED] attacker=%u targetNpc=%u reason=friendly-fire\n",
                    batch->attackerId, npc.entityId);
                continue;
            }
            if (npc.health <= 0) {
                Debug::warn(Debug::Category::Weapons,
                    "[SPYKNIFE_AUTH] CONTACT_REJECT reason=npc_dead attacker=%u target=%u health=%d contactId=%u",
                    batch->attackerId, pkt.targetId, npc.health, pkt.contactId);
                continue;
            }

        glm::vec3 historicalNpcPos;
        if (!getNpcPositionAtTick(npc, contactTick, historicalNpcPos)) continue;
        float dist = glm::length(attacker.pos - historicalNpcPos);
        if (!spyKnifeObbSphereOverlap(boxCenter, boxHalf, boxAxes,
                                      historicalNpcPos, targetBodyRadius)) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] CONTACT_REJECT reason=obb_miss attacker=%u target=%u rootDist=%.2f bodyRadius=%.2f contactTick=%u serverTick=%u",
                batch->attackerId, pkt.targetId, dist, targetBodyRadius,
                pkt.contactTick, tick);
            continue;
        }

        const int intDamage = std::max(1, damage);
        glm::vec3 kbDir = glm::length(historicalNpcPos - attacker.pos) > 0.001f
            ? glm::normalize(historicalNpcPos - attacker.pos)
            : glm::vec3(0.0f, 0.0f, 1.0f);
            kbDir.z = std::max(kbDir.z, pkt.isBackstab ? 0.15f : 0.3f);
        kbDir = glm::normalize(kbDir);
        const glm::vec3 npcKnockback = kbDir * kbStrength;

        ServerContactRequest contact;
        contact.attacker = {batch->attackerId, ServerActorKind::Player, &attacker, nullptr};
        contact.victimId = npc.entityId;
        contact.victimKind = ServerActorKind::Npc;
        contact.victimGeneration = npc.transformEpoch;
        contact.kind = ServerContactKind::Melee;
        contact.origin = attacker.pos;
        contact.point = hitPos;
        contact.normal = kbDir;
        contact.damage = intDamage;
        contact.knockback = npcKnockback;
        contact.source = ServerDamageSource::PhysicalContact;
        contact.weaponId = def->id;
        contact.weaponDisplayName = def->displayName;
        contact.serverTick = tick;
        contact.contactTick = contactTick;
        contact.maxContactAgeTicks = 600;
        contact.eventId = pkt.contactId;
        contact.contactId = pkt.contactId;
        const ServerContactResult contactResult =
            resolveServerContact(players, npcs, contact);
        if (!contactResult.accepted) {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_AUTH] NPC_DAMAGE_REJECT attacker=%u target=%u reason=%s contactId=%u",
                batch->attackerId, npc.entityId,
                contactResult.rejectionReason.c_str(), pkt.contactId);
            continue;
        }
        const ServerDamageResult& result = contactResult.damage;
        const bool killed = result.killed;

        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] NPC_APPLIED attacker=%u target=%u damage=%d backstab=%d speed=%.2f force=%.2f directness=%.2f healthBefore=%d healthAfter=%d killed=%d dist=%.2f contactId=%u contactTick=%u serverTick=%u",
            batch->attackerId, pkt.targetId, intDamage, (int)pkt.isBackstab,
            pkt.impactSpeed, pkt.impactForce, pkt.impactDirectness,
            result.healthBefore, result.healthAfter, (int)killed, dist, pkt.contactId,
            pkt.contactTick, tick);

        const glm::vec3 origin = attacker.pos;
        const glm::vec3 dir = glm::length(glm::vec3(pkt.dirX, pkt.dirY, pkt.dirZ)) > 0.001f
            ? glm::normalize(glm::vec3(pkt.dirX, pkt.dirY, pkt.dirZ)) : kbDir;

        broadcastNpcDamageEvent(
            sock, players, tick, totalPacketsOut,
            batch->attackerId, npc, intDamage, killed,
            origin, hitPos, dir, kbDir, NETWORK_WEAPON_SPYKNIFE);

        if (killed) {
            const char* killWeaponId = networkWeaponTypeName(NETWORK_WEAPON_SPYKNIFE);
            std::string killWeaponDisplay = killWeaponId;
            if (const WeaponDefinition* wd = WeaponRegistry::instance().get(killWeaponId))
                if (!wd->displayName.empty()) killWeaponDisplay = wd->displayName;
            serverGamemodeRecordKill(sock, players, &npcs,
                batch->attackerId, ENTITY_PLAYER, npc.entityId, ENTITY_NPC,
                killWeaponId, killWeaponDisplay, pkt.contactId,
                attacker.pos, npc.pos, tick, totalPacketsOut);
        }
        continue;
    }

    // No NPC matched, try player target.
    auto targetIt = players.find(pkt.targetId);
    if (targetIt == players.end()) continue;
    ServerPlayer& target = targetIt->second;
    if (target.dead || target.spawnState != ServerPlayer::Active) continue;

    glm::vec3 historicalTargetPos;
    float historicalTargetYaw = 0.0f;
    if (!getPlayerPoseAtTick(target, contactTick, historicalTargetPos, historicalTargetYaw)) continue;
    float dist = glm::length(attacker.pos - historicalTargetPos);
    if (!spyKnifeObbSphereOverlap(boxCenter, boxHalf, boxAxes,
                                  historicalTargetPos, targetBodyRadius)) {
        Debug::warn(Debug::Category::Weapons,
            "[SPYKNIFE_AUTH] CONTACT_REJECT reason=obb_miss attacker=%u target=%u rootDist=%.2f bodyRadius=%.2f contactTick=%u serverTick=%u",
            batch->attackerId, pkt.targetId, dist, targetBodyRadius,
            pkt.contactTick, tick);
        continue;
    }

    glm::vec3 kbDir = glm::length(historicalTargetPos - attacker.pos) > 0.001f
        ? glm::normalize(historicalTargetPos - attacker.pos)
        : glm::vec3(0.0f, 0.0f, 1.0f);
    float vertFrac = pkt.isBackstab ? 0.15f
        : WeaponExecution::paramOr(*def, "frontstabVerticalKnockback", 0.3f);
    kbDir.z = std::max(kbDir.z, vertFrac);
    kbDir = glm::normalize(kbDir);
    glm::vec3 knockback = kbDir * kbStrength;

    ServerContactRequest contact;
    contact.attacker = {batch->attackerId, ServerActorKind::Player, &attacker, nullptr};
    contact.victimId = target.id;
    contact.victimKind = ServerActorKind::Player;
    contact.victimGeneration = target.spawnGeneration;
    contact.kind = ServerContactKind::Melee;
    contact.origin = attacker.pos;
    contact.point = hitPos;
    contact.normal = kbDir;
    contact.damage = damage;
    contact.knockback = knockback;
    contact.source = ServerDamageSource::PhysicalContact;
    contact.weaponId = def->id;
    contact.weaponDisplayName = def->displayName;
    contact.serverTick = tick;
    contact.contactTick = contactTick;
    contact.maxContactAgeTicks = 600;
    contact.eventId = pkt.contactId;
    contact.contactId = pkt.contactId;
    const ServerContactResult contactResult =
        resolveServerContact(players, npcs, contact);
    const ServerDamageResult result = contactResult.damage;

    if (result.applied) {
        queueServerDamageConfirmedEvent(
            sock, players, tick, totalPacketsOut,
            batch->attackerId, target, damage, result,
            hitPos, kbDir, knockback, ServerDamageSource::PhysicalContact,
            NETWORK_WEAPON_SPYKNIFE, pkt.contactId);
    }

    Debug::warn(Debug::Category::Weapons,
        "[SPYKNIFE_AUTH] PLAYER_APPLIED attacker=%u target=%u damage=%d backstab=%d speed=%.2f force=%.2f directness=%.2f dist=%.2f killed=%d contactId=%u contactTick=%u serverTick=%u",
        batch->attackerId, pkt.targetId, damage, (int)pkt.isBackstab,
        pkt.impactSpeed, pkt.impactForce, pkt.impactDirectness, dist,
        (int)result.killed, pkt.contactId, pkt.contactTick, tick);
    }
}

} // namespace MimitaNet
