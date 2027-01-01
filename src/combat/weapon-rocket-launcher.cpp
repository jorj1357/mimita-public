// 07 20 2026, 19 45
/* purpose
 * Implements rocket launcher firing, local projectile update, and visual effects.
 * Owns local rocket gameplay behavior for single-player and client prediction.
 * TODO-DELETE (single-player): the sole-authority target is client-server; the
 * single-player rocket branch must be removed and all rockets routed through the
 * server projectile path. Keep client prediction, delete the offline path.
* Keeps heavy render, audio, replay, hit effect, and NPC interactions out of the header.
* Does NOT own server projectile authority or packet routing.
* Does NOT define generic weapon request validation.
* Does NOT implement movement, spawn, or respawn policy.
*/

#include "physics/collision-primitives.h"
#include "entities/player-geometry.h"
#include "combat/weapon-runtime-types.h"
#include "combat/weapon-definition.h"
#include "weapon-rocket-launcher.h"
#include "replay/replay-capture.h"

#include <cmath>
#include "weapon-fire.h"
#include "weapon-audio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "audio/audio.h"
#include "camera.h"
#include "combat/explosion-fx.h"
#include "combat/death-system.h"
#include "combat/projectile-render.h"
#include "config/size-scaling-config.h"
#include "entities/player.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "replay/replay.h"
#include "npc/npc.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "physics/movement/physics-collision.h"
#include "combat/projectile-render.h"

namespace WeaponRocketLauncher {

static constexpr float IGNORE_OWNER_DIST = 0.3f;
static bool gDebugRockets = false;

static float cp(const WeaponDefinition& def, const char* key, float fallback)
{
    return def.customParams.count(key) ? def.customParams.at(key) : fallback;
}

static float rocketImpactForceScale(const WeaponDefinition& def, const glm::vec3& velocity)
{
    const float nominalSpeed = std::max(0.1f, cp(def, "rocketSpeed", def.projectileSpeed));
    const float projectileMass = std::max(0.001f, def.projectileMass);
    constexpr float referenceMass = 5.0f;
    return std::clamp(projectileMass * glm::length(velocity) /
                      (referenceMass * nominalSpeed), 0.25f, 3.0f);
}

static glm::vec3 closestPointOnTriangle(const glm::vec3& p,
                                       const glm::vec3& a,
                                       const glm::vec3& b,
                                       const glm::vec3& c)
{
    const glm::vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;
    const glm::vec3 bp = p - b;
    const float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
        return a + ab * (d1 / (d1 - d3));
    const glm::vec3 cp = p - c;
    const float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
        return a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f)
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

static bool findNearestWorldSurface(const World& world, const glm::vec3& point,
                                    glm::vec3& outPosition, glm::vec3& outNormal,
                                    int& outTriangleIndex, float& outDistance)
{
    constexpr float maxDistance = 8.0f;
    const glm::vec3 extent(maxDistance);
    AABB bounds{point - extent, point + extent};
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, bounds, 0.01f, candidates, "rocketImpactMark");
    float nearestSq = maxDistance * maxDistance;
    outTriangleIndex = -1;
    for (const int index : candidates) {
        if (index < 0 || static_cast<size_t>(index) >= world.collision().collisionMesh.triangles.size())
            continue;
        const auto& triangle = world.collision().collisionMesh.triangles[static_cast<size_t>(index)];
        const glm::vec3 candidate = closestPointOnTriangle(
            point, triangle.a, triangle.b, triangle.c);
        const float distanceSq = glm::dot(candidate - point, candidate - point);
        if (distanceSq < nearestSq) {
            nearestSq = distanceSq;
            outPosition = candidate;
            outNormal = triangle.normal;
            outTriangleIndex = index;
        }
    }
    if (outTriangleIndex < 0) return false;
    outDistance = std::sqrt(nearestSq);
    outPosition += outNormal * 0.01f;
    return true;
}

void toggleDebug() { gDebugRockets = !gDebugRockets; }

static void doExplosion(
    RocketLauncherState& state,
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    Player& owner,
    NpcSystem& npcs,
    Camera& camera,
    const glm::vec3& position,
    uint32_t directHitEntityId,
    bool directHitIsNpc,
    Player* victimPlayer,
    bool presentationOnly,
    const glm::vec3& surfaceNormal = glm::vec3(0.0f, 0.0f, 1.0f),
    const World* world = nullptr,
    bool actorImpact = false,
    float forceScale = 1.0f,
    int worldImpactTriangleIndex = -1)
{
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(owner.sizeScale, 0.001f);
    const float splashRadius = cp(def, "splashRadius", 8.0f) * sc.scale(1.0f, sc.explosionRadiusExponent, ss);
    const float splashExponent = cp(def, "splashExponent", 2.0f);
    const float baseDamage = cp(def, "rocketDirectDamage", 150.0f) * sc.scale(1.0f, sc.projectileDamageExponent, ss);
    const float knockbackStrength = cp(def, "knockbackStrength", 40.0f) * sc.scale(1.0f, sc.knockbackExponent, ss);
    const float selfKnockbackMul = cp(def, "selfKnockbackMultiplier", 0.8f);
    const float selfDamageMul = std::max(0.0f, cp(def, "selfDamageMultiplier", 1.0f));
    const float knockbackHorizontalMul = cp(def, "knockbackHorizontalMultiplier", 1.0f);
    const float knockbackVerticalMul = cp(def, "knockbackVerticalMultiplier", 1.0f);

    glm::vec3 markPosition;
    glm::vec3 markNormal;
    int markTriangleIndex = -1;
    float markDistance = -1.0f;
    const bool foundActorMarkSurface = actorImpact && world &&
        findNearestWorldSurface(*world, position, markPosition, markNormal,
                                markTriangleIndex, markDistance);
    const bool markAnchorFound = foundActorMarkSurface || worldImpactTriangleIndex >= 0;
    const std::string impactSurface = actorImpact ? "actor"
        : (worldImpactTriangleIndex >= 0 ? "world_triangle" : "lifetime_expiry");
    const bool markApplied = spawnExplosionFx(position, "rocket_launcher", owner.username, owner.sizeScale,
        !presentationOnly, surfaceNormal, forceScale,
        foundActorMarkSurface ? &markPosition : nullptr,
        foundActorMarkSurface ? &markNormal : nullptr,
        markAnchorFound);
    const glm::vec3 resolvedMarkPosition = foundActorMarkSurface ? markPosition : position;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "rocket.impact-mark.resolved", owner.username,
        "classified impact geometry and recorded the actual decal spawn result",
        static_cast<uint32_t>(std::max(0.0f, state.gameTime * 60.0f)),
        nlohmann::json{{"impact_surface", impactSurface},
                       {"actor_geometry_ignored", actorImpact},
                       {"target_kind", actorImpact ? (directHitIsNpc ? "npc" : "player") : "none"},
                       {"target_entity_id", directHitEntityId},
                       {"target_username", actorImpact && !directHitIsNpc && victimPlayer
                            ? victimPlayer->username : ""},
                       {"weapon_mark_texture", def.explosionMarkTexture},
                       {"world_triangle_index", actorImpact ? markTriangleIndex : worldImpactTriangleIndex},
                       {"nearest_world_surface_distance_m", markDistance},
                       {"mark_surface", markAnchorFound ? "static_world_triangle" : "none_within_8m"},
                       {"mark_applied", markApplied},
                       {"impact_position", nlohmann::json::array({position.x, position.y, position.z})},
                       {"mark_position", markApplied
                            ? nlohmann::json::array({resolvedMarkPosition.x,
                                                     resolvedMarkPosition.y,
                                                     resolvedMarkPosition.z})
                            : nlohmann::json(nullptr)},
                       {"impact_force_scale", forceScale}});

    {
        float distToCam = glm::length(position - camera.pos);
        float shakeStrength = std::clamp(1.0f - distToCam / splashRadius, 0.0f, 1.0f);
        const auto& ssc = SizeScalingConfig::instance().data();
        float shakeMul = ssc.scale(1.0f, ssc.cameraShakeExponent, std::max(owner.sizeScale, 0.001f));
        camera.addPunch(shakeStrength * 4.0f * shakeMul, shakeStrength * 2.0f * shakeMul);
    }

    if (!presentationOnly) for (Npc& npc : npcs.all()) {
        if (npc.body.currentHp <= 0) continue;
        glm::vec3 toEntity = npc.body.pos - position;
        float dist = glm::length(toEntity);
        if (dist >= splashRadius) continue;
        glm::vec3 dir = dist > 0.001f ? toEntity / dist : glm::vec3(0.0f, 1.0f, 0.0f);

        float dmg;
        if (directHitIsNpc && dist < 1.5f)
            dmg = baseDamage;
        else
            dmg = baseDamage * std::exp(-std::pow(dist / splashRadius, 2.0f) * splashExponent);

        int finalDmg = std::max(1, (int)std::round(dmg));
        npc.body.currentHp -= finalDmg;
        if (npc.body.currentHp < 0) npc.body.currentHp = 0;

        float t = dist / splashRadius;
        float knockScale = 1.0f - t * t;
        knockScale = knockScale * 0.85f + 0.15f;
        if (!presentationOnly) {
            float kb = knockbackStrength * knockScale;
            glm::vec3 kbVec(dir.x * kb * knockbackHorizontalMul,
                            dir.y * kb * knockbackHorizontalMul,
                            dir.z * kb * knockbackVerticalMul);
            npc.body.externalImpulse += kbVec;
        }

        HitEvent ev;
        ev.position = npc.body.pos;
        ev.normal = -dir;
        ev.direction = dir;
        ev.hitEntity = true;
        ev.damage = finalDmg;
        ev.attacker = owner.username;
        ev.weaponSource = "rocket_launcher";
        HitEffects::onHit(ev);
    }

    if (!presentationOnly) {
        glm::vec3 toSelf = owner.pos - position;
        float dist = glm::length(toSelf);
        if (dist < splashRadius) {
            glm::vec3 dir = dist > 0.001f ? toSelf / dist : glm::vec3(0.0f, 1.0f, 0.0f);
            float dmg;
            if (!directHitIsNpc && dist < 1.5f && directHitEntityId > 0) {
                dmg = baseDamage;
            } else {
                dmg = baseDamage * std::exp(-std::pow(dist / splashRadius, 2.0f) * splashExponent);
            }
            int finalDmg = std::max(1, (int)std::round(dmg * selfDamageMul));
            Debug::log(Debug::Category::Weapons,
                "[SELF_DAMAGE] owner=%s isSelf=1 baseDmg=%.1f mul=%.2f finalDmg=%d dist=%.1f\n",
                owner.username.c_str(), dmg, selfDamageMul, finalDmg, dist);
            float t = dist / splashRadius;
            float knockScale = 1.0f - t * t;
            knockScale = knockScale * 0.85f + 0.15f;
            {
                float kb = knockbackStrength * selfKnockbackMul * knockScale;
                glm::vec3 kbDir(dir.x * knockbackHorizontalMul,
                                dir.y * knockbackHorizontalMul,
                                dir.z * knockbackVerticalMul);
                float kbLen = glm::length(kbDir);
                if (kbLen < 0.0001f) kbDir = glm::vec3(0.0f, 1.0f, 0.0f);
                else kbDir /= kbLen;
                owner.takeDamage(finalDmg, kbDir, kb, position);
                owner.lastDamagedBy = owner.username;
                owner.killedByWeapon = def.displayName.empty() ? def.id : def.displayName;
            }
        }
    }

    // Victim player splash damage (for NPC-fired rockets hitting the player)
    if (!presentationOnly && victimPlayer && victimPlayer->currentHp > 0 && !victimPlayer->dead) {
        glm::vec3 toVictim = victimPlayer->pos - position;
        float dist = glm::length(toVictim);
        if (dist < splashRadius) {
            glm::vec3 dir = dist > 0.001f ? toVictim / dist : glm::vec3(0.0f, 1.0f, 0.0f);
            float dmg;
            if (directHitIsNpc && dist < 1.5f && directHitEntityId == 0) {
                dmg = baseDamage;
            } else {
                dmg = baseDamage * std::exp(-std::pow(dist / splashRadius, 2.0f) * splashExponent);
            }
            int finalDmg = std::max(1, (int)std::round(dmg));
            float t = dist / splashRadius;
            float knockScale = 1.0f - t * t;
            knockScale = knockScale * 0.85f + 0.15f;
            float kb = knockbackStrength * knockScale;
            glm::vec3 kbDir(dir.x * knockbackHorizontalMul,
                            dir.y * knockbackHorizontalMul,
                            dir.z * knockbackVerticalMul);
            float kbLen = glm::length(kbDir);
            if (kbLen < 0.0001f) kbDir = glm::vec3(0.0f, 1.0f, 0.0f);
            else kbDir /= kbLen;
            victimPlayer->takeDamage(finalDmg, kbDir, kb, position);
            victimPlayer->lastDamagedBy = owner.username.empty()
                ? "NPC" : owner.username;
            victimPlayer->killedByWeapon = def.displayName.empty() ? def.id : def.displayName;
        }
    }
}

static void applyDeathballLocalDamage(
    const WeaponDefinition& def,
    Player& owner,
    Npc& npc,
    const glm::vec3& ballCenter,
    bool presentationOnly)
{
    if (presentationOnly || npc.body.currentHp <= 0)
        return;
    const float radius = std::max(0.01f, cp(def, "projectile_radius", 0.7f));
    const glm::vec3 targetOrigin = npc.body.pos;
    const float dist = glm::length(targetOrigin - ballCenter);
    const float t = std::clamp(dist / radius, 0.0f, 1.0f);
    const int damage = std::max(1, (int)std::lround(glm::mix(
        cp(def, "deathballDamageCenter", 10.0f),
        cp(def, "deathballDamageEdge", 1.0f), t)));
    glm::vec3 push = targetOrigin - ballCenter;
    if (glm::length(push) < 0.001f)
        push = glm::vec3(0.0f, 0.0f, 1.0f);
    push = glm::normalize(push);
    const float kb = damage * std::max(0.0f,
        cp(def, "deathballKnockbackPerDamage", 0.1f));
    npc.body.takeDamage(damage, push, kb);
    if (npc.body.currentHp <= 0) {
        DeathSystem::instance().kill(npc.body, "npc_" + std::to_string(npc.id),
            "npc", owner.username, push, kb);
    }
}

static void applyDeathballLocalDamage(
    const WeaponDefinition& def,
    Player& owner,
    Player& victim,
    const glm::vec3& ballCenter,
    bool presentationOnly)
{
    if (presentationOnly || victim.dead || victim.currentHp <= 0)
        return;
    const float radius = std::max(0.01f, cp(def, "projectile_radius", 0.7f));
    const glm::vec3 targetOrigin = victim.pos;
    const float dist = glm::length(targetOrigin - ballCenter);
    const float t = std::clamp(dist / radius, 0.0f, 1.0f);
    const int damage = std::max(1, (int)std::lround(glm::mix(
        cp(def, "deathballDamageCenter", 10.0f),
        cp(def, "deathballDamageEdge", 1.0f), t)));
    glm::vec3 push = targetOrigin - ballCenter;
    if (glm::length(push) < 0.001f)
        push = glm::vec3(0.0f, 0.0f, 1.0f);
    push = glm::normalize(push);
    const float kb = damage * std::max(0.0f,
        cp(def, "deathballKnockbackPerDamage", 0.1f));
    victim.takeDamage(damage, push, kb, ballCenter);
    victim.lastDamagedBy = owner.username;
    victim.killedByWeapon = def.displayName.empty() ? def.id : def.displayName;
}

void fire(
    RocketLauncherState& state,
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    Player& owner,
    const glm::vec3& muzzlePos,
    const glm::vec3& muzzleDir)
{
    const float rocketSpeed = def.projectileSpeed > 0.0f
        ? def.projectileSpeed : 50.0f;

    unsigned int rng = (unsigned int)(runtime.shootEffectTimer * 1000.0f) + 1;
    glm::vec3 dir = WeaponFire::computeSpreadDirection(muzzleDir, def.spread, rng);
    Debug::warn(Debug::Category::Weapons,
        "[AIM] Final Direction Used By Projectile: (%.4f, %.4f, %.4f)",
        dir.x, dir.y, dir.z);

    float spawnAhead = 1.2f;
    glm::vec3 spawnPos = muzzlePos + dir * spawnAhead;
    // A pose that puts the muzzle behind/below the body must not spawn the
    // rocket on the owner. Keep the first origin clear of the actor and start
    // the sweep at the spawn point, not at the muzzle.
    const float ownerDistance = glm::length(spawnPos - owner.pos);
    if (ownerDistance < 1.5f) {
        const glm::vec3 fallback = glm::length(dir) > 1e-4f
            ? glm::normalize(dir) : glm::vec3(0.0f, 0.0f, 1.0f);
        spawnPos = owner.pos + fallback * 1.6f + glm::vec3(0.0f, 0.0f, 0.4f);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "rocket.fire.origin", owner.username,
        "rocket spawn cleared from the owner", 0,
        {{"owner", owner.username}, {"weapon", def.id},
         {"muzzle", {muzzlePos.x, muzzlePos.y, muzzlePos.z}},
         {"spawn", {spawnPos.x, spawnPos.y, spawnPos.z}},
         {"owner_distance_m", glm::length(spawnPos - owner.pos)},
         {"repositioned", ownerDistance < 1.5f}});
    Debug::warn(Debug::Category::Weapons,
        "[AIM] Projectile Origin: (%.2f, %.2f, %.2f) spawn=(%.2f, %.2f, %.2f)\n",
        muzzlePos.x, muzzlePos.y, muzzlePos.z,
        spawnPos.x, spawnPos.y, spawnPos.z);

    RocketLauncherState::Rocket rocket;
    rocket.position = spawnPos;
    rocket.prevPosition = spawnPos;
    rocket.velocity = dir * rocketSpeed;
    rocket.orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    rocket.lifetime = def.projectileLifetime > 0.0f ? def.projectileLifetime : 5.0f;
    rocket.maxLifetime = rocket.lifetime;
    rocket.distanceTraveled = 0.0f;
    rocket.exploded = false;
    rocket.ownerId = (uint32_t)(uintptr_t)(&owner);
    rocket.spawnTime = state.gameTime;
    rocket.smokeAccumulator = 0.0f;
    rocket.fireSerial = 0;
    rocket.authoritativeProjectileId = 0;

    state.activeRockets.push_back(rocket);

    {
        ReplayEffectEvent projEvent;
        projEvent.type = "projectile_spawn";
        projEvent.position = spawnPos;
        projEvent.velocity = dir * rocketSpeed;
        projEvent.lifetime = rocket.lifetime;
        projEvent.assetId = def.id;
        projEvent.sourceActorId = std::to_string(rocket.ownerId);
        captureReplayEffect(projEvent);
    }
    {
        ReplayEffectEvent gunshotEvent;
        gunshotEvent.type = "gunshot";
        gunshotEvent.from = muzzlePos;
        gunshotEvent.to = muzzlePos + dir * 2.0f;
        gunshotEvent.assetId = def.id;
        gunshotEvent.sourceActorId = std::to_string(rocket.ownerId);
        captureReplayEffect(gunshotEvent);
    }

    runtime.currentAmmo--;
    runtime.fireCooldown = def.fireDelay;

    EffectPartSystem::instance().spawnMuzzleFlash(muzzlePos, owner.username, owner.sizeScale, def.id);

    if (!def.soundShoot.empty())
        WeaponAudio::playShootSound(def, owner.pos);
}

void update(
    RocketLauncherState& state,
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    Player& owner,
    NpcSystem& npcs,
    const World& world,
    Camera& camera,
    float dt,
    Player* victimPlayer,
    bool presentationOnly)
{
    if (dt <= 0.0f) return;
    state.gameTime += dt;

    if (def.id == "deathball" && !presentationOnly) {
        static bool loggedLocalScale = false;
        if (!loggedLocalScale) {
            loggedLocalScale = true;
            const ProjectileVisualConfig visual = projectileVisualConfigForWeapon(def.id);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "deathball.local_scale", def.id, "first_local_update", 0,
                {{"collision_radius_m", def.projectileRadius},
                 {"visual_radius_m", visual.radius},
                 {"visual_diameter_m", visual.radius * 2.0f},
                 {"local_hit_radius_m", std::max(0.01f, def.projectileRadius)},
                 {"player_capsule_height_m", 3.6f}});
            if (std::abs(visual.radius - def.projectileRadius) > 0.001f) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Errors,
                    "deathball.scale.first-divergence", def.id,
                    "visual_vs_collision", 0,
                    {{"expected_collision_radius_m", def.projectileRadius},
                     {"actual_visual_radius_m", visual.radius}});
            }
        }
    }

    // Read config values for smoke (hot-reloadable). Projectile visuals are
    // read in WeaponSystem::render during the render pass.
    bool smokeEnabled = cp(def, "smokeEnabled", 1.0f) > 0.0f;
    float smokeEmissionRate = cp(def, "smokeEmissionRate", 50.0f);
    int smokeParticlesPerEm = (int)cp(def, "smokeParticlesPerEmission", 2.0f);
    glm::vec3 smokeSpawnOffset(
        cp(def, "smokeSpawnOffsetX", 0.0f),
        cp(def, "smokeSpawnOffsetY", 0.0f),
        cp(def, "smokeSpawnOffsetZ", -0.5f));
    float smokeSpawnRadius = cp(def, "smokeSpawnRadius", 0.08f);
    float smokeInheritVel = cp(def, "smokeInheritVelocity", -0.1f);
    float smokeSpeed = cp(def, "smokeSpeed", 1.0f);
    float smokeSpeedRand = cp(def, "smokeSpeedRandom", 0.5f);
    float smokeSpreadDeg = cp(def, "smokeSpreadDegrees", 25.0f);
    float smokeLifetime = cp(def, "smokeLifetime", 1.2f);
    float smokeLifetimeRand = cp(def, "smokeLifetimeRandom", 0.25f);
    float smokeSize = cp(def, "smokeSize", 0.25f);
    float smokeEndSize = cp(def, "smokeEndSize", 0.8f);
    float smokeSizeRand = cp(def, "smokeSizeRandom", 0.1f);
    float smokeGravity = cp(def, "smokeGravity", 0.0f);
    float smokeDrag = cp(def, "smokeDrag", 1.5f);
    glm::vec3 smokeColor(
        cp(def, "smokeColorR", 0.7f),
        cp(def, "smokeColorG", 0.7f),
        cp(def, "smokeColorB", 0.7f));
    float smokeAlpha = cp(def, "smokeColorA", 0.8f);
    glm::vec3 smokeEndColor(
        cp(def, "smokeEndColorR", 0.2f),
        cp(def, "smokeEndColorG", 0.2f),
        cp(def, "smokeEndColorB", 0.2f));
    float smokeEndAlpha = cp(def, "smokeEndColorA", 0.0f);

    for (auto it = state.activeRockets.begin(); it != state.activeRockets.end(); )
    {
        RocketLauncherState::Rocket& rocket = *it;

        if (rocket.exploded) {
            it = state.activeRockets.erase(it);
            continue;
        }

        {
            ReplayCapture::EntityState e;
            if (rocket.fireSerial != 0)
                e.entityId = "projectile:rocket:" + std::to_string(rocket.fireSerial);
            else if (rocket.authoritativeProjectileId != 0)
                e.entityId = "projectile:rocket:" + std::to_string(rocket.authoritativeProjectileId);
            else
                e.entityId = "projectile:rocket_local:" + std::to_string(rocket.ownerId) + ":" +
                    std::to_string((long long)std::llround(rocket.spawnTime * 1000.0f));
            e.kind = "projectile";
            e.label = def.id;
            e.assetId = def.id;
            e.ownerId = std::to_string(rocket.ownerId);
            e.position = rocket.position;
            e.rotation = rocket.orientation;
            e.velocity = rocket.velocity;
            e.radius = std::max(0.01f, def.projectileRadius);
            e.lifetime = rocket.maxLifetime;
            e.age = std::max(0.0f, rocket.maxLifetime - rocket.lifetime);
            e.state = {
                {"fire_serial", rocket.fireSerial},
                {"authoritative_projectile_id", rocket.authoritativeProjectileId},
                {"distance_traveled", rocket.distanceTraveled},
                {"player_owned", true},
            };
            ReplayCapture::recordEntity(e);
        }

        rocket.lifetime -= dt;
        if (rocket.lifetime <= 0.0f) {
            doExplosion(state, def, runtime, owner, npcs, camera, rocket.position,
                0, false, victimPlayer, presentationOnly, glm::vec3(0.0f, 0.0f, 1.0f),
                &world, false, rocketImpactForceScale(def, rocket.velocity));
            rocket.exploded = true;
            it = state.activeRockets.erase(it);
            continue;
        }

        rocket.prevPosition = rocket.position;
        float stepDist = glm::length(rocket.velocity * dt);
        glm::vec3 newPos = rocket.position + rocket.velocity * dt;
        rocket.distanceTraveled += stepDist;

        // ── World collision ──
        {
            bool hitWorld = false;
            int worldHitTriangleIndex = -1;
            glm::vec3 worldHitPos = newPos;
            glm::vec3 worldNormal{0.0f, 0.0f, 1.0f};
            glm::vec3 rayDir = glm::normalize(rocket.velocity);
            float maxDist = stepDist;

            if (maxDist > 0.001f) {
                float nearest = maxDist;
                for (size_t triangleIndex = 0;
                     triangleIndex < world.collision().collisionMesh.triangles.size(); ++triangleIndex) {
                    const CollisionTriangle& tri = world.collision().collisionMesh.triangles[triangleIndex];
                    float t;
                    if (WeaponFire::rayTriangle(rocket.position, rayDir, tri, t) && t < nearest) {
                        nearest = t;
                        hitWorld = true;
                        worldHitPos = rocket.position + rayDir * t;
                        worldNormal = tri.normal;
                        worldHitTriangleIndex = static_cast<int>(triangleIndex);
                    }
                }
                if (hitWorld) {
                    const bool passThrough = cp(def, "passThroughWorld", 0.0f) > 0.0f;
                    if (passThrough) {
                        const float wallDecay = std::max(1.0f,
                            cp(def, "wallDecayMultiplier", 3.0f));
                        rocket.lifetime -= dt * (wallDecay - 1.0f);
                    } else {
                        doExplosion(state, def, runtime, owner, npcs, camera,
                            worldHitPos, 0, false, victimPlayer, presentationOnly,
                            worldNormal, &world, false,
                            rocketImpactForceScale(def, rocket.velocity),
                            worldHitTriangleIndex);
                        rocket.exploded = true;
                        it = state.activeRockets.erase(it);
                        continue;
                    }
                }
            }
        }

        // ── Player collision ──
        {
            const float ballRadius = std::max(0.01f,
                def.projectileRadius > 0.0f ? def.projectileRadius
                                           : cp(def, "projectile_radius", 0.7f));
            bool hitOwner = false;
            glm::vec3 checkPos = newPos;
            Capsule ownerCapsule = owner.getCapsule();
            glm::vec3 mn(owner.pos.x - ownerCapsule.r,
                         owner.pos.y - ownerCapsule.r,
                         ownerCapsule.a.z - ownerCapsule.r);
            glm::vec3 mx(owner.pos.x + ownerCapsule.r,
                         owner.pos.y + ownerCapsule.r,
                         ownerCapsule.b.z + ownerCapsule.r);
            glm::vec3 closest = glm::clamp(checkPos, mn, mx);
            float dist = glm::length(checkPos - closest);
            if (!presentationOnly && dist < ballRadius && rocket.distanceTraveled >= IGNORE_OWNER_DIST) {
                hitOwner = true;
            }
            if (!hitOwner) {
                // ── NPC collision ──
                bool hitNpc = false;
                uint32_t hitNpcId = 0;
                for (Npc& npc : npcs.all()) {
                    if (npc.body.currentHp <= 0) continue;
                    npc.body.updateModelWorldTransforms();
                    for (const PhysicalBodyPart& part : npc.body.geometry().physicalBody.parts) {
                        if (part.collider.triangles.empty()) continue;
                        glm::vec3 localCenter = (part.collider.localMin + part.collider.localMax) * 0.5f;
                        glm::vec3 center = glm::vec3(part.worldTransform * glm::vec4(localCenter, 1.0f));
                        glm::vec3 half = (part.collider.localMax - part.collider.localMin) * 0.5f;
                        half = glm::max(half, glm::vec3(0.2f));
                        glm::vec3 closest2 = glm::clamp(checkPos, center - half, center + half);
                        float dist2 = glm::length(checkPos - closest2);
                        if (dist2 < ballRadius) {
                            hitNpc = true;
                            hitNpcId = npc.id;
                            break;
                        }
                    }
                    if (hitNpc) break;
                }
                if (hitNpc) {
                    const bool passThrough = cp(def, "passThroughActors", 0.0f) > 0.0f;
                    if (passThrough) {
                        for (Npc& npc : npcs.all()) {
                            if (npc.id != hitNpcId) continue;
                            applyDeathballLocalDamage(def, owner, npc, checkPos, presentationOnly);
                            break;
                        }
                    } else {
                        doExplosion(state, def, runtime, owner, npcs, camera, checkPos,
                            hitNpcId, true, victimPlayer, presentationOnly,
                            glm::vec3(0.0f, 0.0f, 1.0f), &world, true,
                            rocketImpactForceScale(def, rocket.velocity));
                        rocket.exploded = true;
                        it = state.activeRockets.erase(it);
                        continue;
                    }
                }
                // ── Victim player collision (NPC-fired rockets) ──
                if (victimPlayer && victimPlayer->currentHp > 0 && !victimPlayer->dead) {
                    Capsule victimCapsule = victimPlayer->getCapsule();
                    glm::vec3 vmn(victimPlayer->pos.x - victimCapsule.r,
                                  victimPlayer->pos.y - victimCapsule.r,
                                  victimCapsule.a.z - victimCapsule.r);
                    glm::vec3 vmx(victimPlayer->pos.x + victimCapsule.r,
                                  victimPlayer->pos.y + victimCapsule.r,
                                  victimCapsule.b.z + victimCapsule.r);
                    glm::vec3 vclosest = glm::clamp(checkPos, vmn, vmx);
                    float vdist = glm::length(checkPos - vclosest);
                    if (vdist < ballRadius && rocket.distanceTraveled >= IGNORE_OWNER_DIST) {
                        const bool passThrough = cp(def, "passThroughActors", 0.0f) > 0.0f;
                        if (passThrough) {
                            applyDeathballLocalDamage(def, owner, *victimPlayer,
                                checkPos, presentationOnly);
                        } else {
                            doExplosion(state, def, runtime, owner, npcs, camera, checkPos,
                                0, false, victimPlayer, presentationOnly,
                                glm::vec3(0.0f, 0.0f, 1.0f), &world, true,
                                rocketImpactForceScale(def, rocket.velocity));
                            rocket.exploded = true;
                            it = state.activeRockets.erase(it);
                            continue;
                        }
                    }
                }
            }
        }

        rocket.position = newPos;

        // Update orientation from velocity direction
        float velLen = glm::length(rocket.velocity);
        if (velLen > 0.001f) {
            glm::vec3 velDir = rocket.velocity / velLen;
            glm::quat targetOrient = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
            // Align local +Z to velocity direction
            if (std::fabs(velDir.z) < 0.9999f) {
                glm::vec3 up(0.0f, 0.0f, 1.0f);
                glm::vec3 axis = glm::cross(up, velDir);
                float angle = std::acos(glm::clamp(glm::dot(up, velDir), -1.0f, 1.0f));
                if (glm::length(axis) > 0.0001f)
                    targetOrient = glm::angleAxis(angle, glm::normalize(axis));
                else if (velDir.z < 0.0f)
                    targetOrient = glm::angleAxis(3.14159265f, glm::vec3(1.0f, 0.0f, 0.0f));
            }
            rocket.orientation = glm::mix(rocket.orientation, targetOrient, std::min(1.0f, dt * 10.0f));
        }

        // ── In-air looping sound ──
        if (!presentationOnly) {
            float inAirInterval = 0.15f;
            if (state.gameTime - rocket.lastInAirSoundTime >= inAirInterval) {
                float volDb = cp(def, "flightSoundVolumeDb", 15.0f);
                float volMul = powf(10.0f, volDb / 20.0f);
                playWorldSound("rocketlauncher/rocketlauncherinair", rocket.position,
                    0.5f * volMul, 1.0f, 40.0f);
                rocket.lastInAirSoundTime = state.gameTime;
            }
        }

        // ── Textured rendering (handled in WeaponSystem::render during render pass) ──

        // ── Config-controlled smoke trail ──
        if (smokeEnabled) {
            rocket.smokeAccumulator += smokeEmissionRate * dt;
            while (rocket.smokeAccumulator >= 1.0f) {
                rocket.smokeAccumulator -= 1.0f;
                for (int pi = 0; pi < smokeParticlesPerEm; ++pi) {
                    EffectPart p;
                    // Spawn behind the rocket based on direction
                    glm::vec3 velDir = glm::length(rocket.velocity) > 0.001f
                        ? glm::normalize(rocket.velocity) : glm::vec3(0.0f, 0.0f, 1.0f);
                    glm::vec3 trailPos = rocket.position +
                        velDir * smokeSpawnOffset.z +
                        glm::vec3(
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpawnRadius * 2.0f,
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpawnRadius * 2.0f,
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpawnRadius * 2.0f);

                    p.position = trailPos;
                    float a = (float)rand() / RAND_MAX;
                    float spreadRad = smokeSpreadDeg * 3.14159265f / 180.0f;
                    glm::vec3 spread(
                        (a - 0.5f) * spreadRad,
                        (a - 0.5f) * spreadRad,
                        (a - 0.5f) * spreadRad);
                    p.velocity = rocket.velocity * smokeInheritVel + spread * smokeSpeed +
                        glm::vec3(
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpeedRand * 2.0f,
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpeedRand * 2.0f,
                            ((float)rand() / RAND_MAX - 0.5f) * smokeSpeedRand * 2.0f);
                    float lf = smokeLifetime + ((float)rand() / RAND_MAX - 0.5f) * smokeLifetimeRand * 2.0f;
                    p.lifetime = 0.0f;
                    p.maxLifetime = std::max(0.5f, lf);
                    float sz = smokeSize + ((float)rand() / RAND_MAX - 0.5f) * smokeSizeRand * 2.0f;
                    p.scale = std::max(0.01f, sz);
                    p.endScale = std::max(0.01f, smokeEndSize);
                    p.color = smokeColor;
                    p.alpha = smokeAlpha;
                    p.gravity = smokeGravity;
                    p.affectedByGravity = std::fabs(smokeGravity) > 0.001f;
                    p.billboardText = false;
                    p.replayType = "rocket_trail";
                    if (!def.projectileSmokeTexture.empty()) {
                        p.texturePath = def.projectileSmokeTexture;
                        p.replayType = "hitfx_particle";
                    }
                    EffectPartSystem::instance().spawn(p);
                }
            }
        }

        // ── Debug ──
        if (gDebugRockets) {
            DebugVis::drawFilledSphere(camera, rocket.position, 0.15f,
                {0.0f, 1.0f, 1.0f, 1.0f});
            DebugVis::drawLine(camera, rocket.prevPosition, rocket.position,
                {1.0f, 1.0f, 0.0f, 1.0f});
            glm::vec3 velEnd = rocket.position + glm::normalize(rocket.velocity) * 2.0f;
            DebugVis::drawLine(camera, rocket.position, velEnd,
                {0.0f, 1.0f, 0.0f, 1.0f});
            float splashR = cp(def, "splashRadius", 8.0f);
            DebugVis::drawWireSphere(camera, rocket.position, splashR,
                {1.0f, 0.0f, 0.0f, 0.3f});
            printf("[ROCKET DEBUG] distTraveled=%.2f/%.1f pos=(%.1f,%.1f,%.1f)\n",
                   rocket.distanceTraveled, IGNORE_OWNER_DIST,
                   rocket.position.x, rocket.position.y, rocket.position.z);
        }

        ++it;
    }
}

void clear(RocketLauncherState& state) {
    state.activeRockets.clear();
}

void render(const RocketLauncherState& state, const Camera& camera, const WeaponDefinition& def)
{
    const ProjectileVisualConfig baseCfg = projectileVisualConfigForWeapon(def.id);
    for (const RocketLauncherState::Rocket& rocket : state.activeRockets) {
        if (rocket.exploded)
            continue;
        ProjectileVisualConfig cfg = baseCfg;
        if (cp(def, "projectileFadeEnabled", 0.0f) > 0.0f &&
            rocket.maxLifetime > 0.001f) {
            const float t = glm::clamp(1.0f - rocket.lifetime / rocket.maxLifetime,
                                       0.0f, 1.0f);
            const glm::vec3 start(
                cp(def, "projectileFadeStartR", 0.0f),
                cp(def, "projectileFadeStartG", 1.0f),
                cp(def, "projectileFadeStartB", 1.0f));
            const glm::vec3 end(
                cp(def, "projectileFadeEndR", 0.039f),
                cp(def, "projectileFadeEndG", 0.039f),
                cp(def, "projectileFadeEndB", 0.0f));
            cfg.fillColor = glm::mix(start, end, t);
            cfg.fillAlpha = glm::mix(
                cp(def, "projectileFadeStartA", 1.0f),
                cp(def, "projectileFadeEndA", 0.0f), t);
            cfg.glowColor = cfg.fillColor;
            cfg.glowAlpha = cfg.fillAlpha * 0.35f;
            cfg.outlineColor = cfg.fillColor;
        }
        renderProjectile(camera, rocket.position, rocket.orientation, cfg);
    }
}

} // namespace WeaponRocketLauncher
