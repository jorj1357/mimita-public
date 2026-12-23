// 07 31 2026, 14 50
// Owner spec: docs/specs/effects/effects.md#R-HITFX-IMPACT-TICK-01
/* purpose
* Implements the EffectPartSystem spawn helpers and the hot-reload game DLL effect updater.
* Provides pool-backed effect creation for tracers, muzzle flashes, impacts, and tick spheres.
* Does NOT own server weapon authority, packet send/receive, or damage validation.
* Does NOT render effects; rendering lives in effect-part-render.cpp.
*/
#if defined(MIMITA_GAME_DLL)

#include "hot-reload/game-api.h"

#include <algorithm>
#include <cmath>

namespace {

bool MIMITA_GAME_CALL gameOnReload(GameMemory* memory)
{
    return memory && memory->apiVersion == MIMITA_GAME_API_VERSION;
}

void MIMITA_GAME_CALL gameBeforeUnload(GameMemory*)
{
}

void MIMITA_GAME_CALL gameUpdateEffects(
    GameMemory*,
    GameEffectPartState* effects,
    std::uint32_t effectCount,
    float dt)
{
    if (!effects || dt <= 0.0f)
        return;

    dt = (std::min)(dt, 0.1f);
    for (std::uint32_t i = 0; i < effectCount; ++i) {
        GameEffectPartState& effect = effects[i];
        if (!effect.alive)
            continue;

        effect.lifetime += dt;
        if (effect.lifetime < 0.0f)
            continue;

        if (!effect.sticky) {
            effect.position[0] += effect.velocity[0] * dt;
            effect.position[1] += effect.velocity[1] * dt;
            effect.position[2] += effect.velocity[2] * dt;
        }
        if (effect.affectedByGravity)
            effect.velocity[2] -= (effect.gravity > 0.0f ? effect.gravity : 9.81f) * dt;
        if (effect.drag > 0.0f) {
            const float dragFactor = std::pow(std::max(0.0f, 1.0f - effect.drag), dt * 60.0f);
            effect.velocity[0] *= dragFactor;
            effect.velocity[1] *= dragFactor;
            effect.velocity[2] *= dragFactor;
        }
        if (effect.lifetime >= effect.maxLifetime)
            effect.alive = 0;
    }
}

}

MIMITA_GAME_EXPORT bool MIMITA_GAME_CALL GetGameAPI(
    std::uint32_t requestedVersion,
    GameAPI* outAPI)
{
    if (!outAPI || requestedVersion != MIMITA_GAME_API_VERSION)
        return false;

    *outAPI = {};
    outAPI->version = MIMITA_GAME_API_VERSION;
    outAPI->structSize = sizeof(GameAPI);
    outAPI->onReload = gameOnReload;
    outAPI->beforeUnload = gameBeforeUnload;
    outAPI->updateEffects = gameUpdateEffects;
    return true;
}

#endif

// The real EffectPartSystem implementation is compiled into the resident EXE
// and the whole-game DLL. The game DLL owns the effect pool; it no longer
// forwards spawns through the host capability.

#include "effect-part.h"
#include "combat/actor-preset-weapons.h"
#include "combat/shot-profiler.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-types.h"
#include "config/size-scaling-config.h"
#include "config/weapon-tracers-config.h"
#include "config/impact-decals-config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "effects/hit-effects.h"
#include "effects/cosmetic-effect-presets.h"
#include "effects/muzzle-flash-config.h"
#include "render/dynamic-light.h"
#include "render/dynamic-light-config.h"
#include "config.h"
#include "replay/replay.h"
#include "hot-reload/hot-reload-system.h"
#include "perf/perf-spike.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>

extern int gGlobalTick;

EffectPart* EffectPartSystem::spawnEntityImpact(
    glm::vec3 position,
    glm::vec3 normal,
    const std::string& sourceActorId,
    const std::string& targetActorId,
    float sizeScale)
{
    if (!ActorPresetWeapons::hitEffectsEnabled()) return nullptr;
    const auto& ecfg = HitEffects::config().entityImpact;
    if (!ecfg.enabled || !HitEffects::config().core.entityImpact) return nullptr;
    if (gHitFxTraceEnabled) {
        Debug::log(Debug::Category::NpcCombat, "[HITFX TRACE] Source=effect-part.cpp Type=impact_entity pos=(%.1f,%.1f,%.1f)\n",
                   position.x, position.y, position.z);
    }
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart effect;
    effect.position = position;
    effect.normal = normal;
    effect.replayType = "impact_entity";
    effect.color = ecfg.color;
    effect.maxLifetime = ecfg.lifetime;
    effect.scale = ecfg.startRadius * sfx;
    effect.endScale = ecfg.endRadius * sfx;
    effect.billboardText = false;
    effect.sticky = true;
    effect.sourceActorId = sourceActorId;
    effect.targetActorId = targetActorId;
    return spawn(effect);
}

EffectPart* EffectPartSystem::spawnWorldImpact(glm::vec3 position, glm::vec3 normal, float sizeScale, glm::vec3 direction, float lifetimeScale) {
    if (!ActorPresetWeapons::worldImpactEffectsEnabled()) return nullptr;
    const auto& wcfg = HitEffects::config().worldImpact;
    if (!wcfg.enabled || !HitEffects::config().core.worldImpact) return nullptr;
    if (gHitFxTraceEnabled) {
        Debug::log(Debug::Category::NpcCombat, "[HITFX TRACE] Source=effect-part.cpp Type=impact_world pos=(%.1f,%.1f,%.1f)\n",
                   position.x, position.y, position.z);
    }
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    e.position = position;
    e.normal = normal;
    e.endPosition = position + direction;
    e.replayType = "impact_world";
    e.color = wcfg.color;
    e.maxLifetime = wcfg.lifetime * std::clamp(lifetimeScale, 0.0f, 4.0f);
    e.scale = wcfg.startRadius * sfx;
    e.endScale = wcfg.endRadius * sfx;
    e.alpha = wcfg.alpha;
    e.billboardText = false;
    e.sticky = true;
    EffectPart* spawned = spawn(e);
    return spawned;
}

EffectPart* EffectPartSystem::spawnMuzzleFlash(glm::vec3 position, const std::string& sourceActorId, float sizeScale, const std::string& weaponId, bool spawnVisual, bool spawnLighting) {
    if (!ActorPresetWeapons::muzzleFlashEnabled())
        return nullptr;
    const MuzzleFlashSettings& cfg = MuzzleFlashConfig::instance().data();
    const WeaponDefinition* weapon = weaponId.empty()
        ? nullptr : WeaponRegistry::instance().get(weaponId);
    if (weapon && !weapon->muzzleFlashEnabled)
        return nullptr;
    if (!spawnVisual && !spawnLighting) return nullptr;
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    if (spawnVisual && cfg.enabled) {
        e.position = position;
        e.replayType = "muzzle_flash";
        e.color = cfg.color;
        e.maxLifetime = std::max(0.001f, cfg.lifetime);
        e.scale = cfg.scale * sfx;
        e.endScale = cfg.endScale * sfx;
        e.alpha = cfg.alpha;
        e.billboardText = false;
        e.sticky = true;
        e.sourceActorId = sourceActorId;
        e.assetId = weaponId;
    }

    // Spawn dynamic point light from weapon config
    if (spawnLighting && !weaponId.empty()) {
        const auto& dlcfg = DynamicLightConfig::instance();
        const WeaponLightSettings& wcfg = dlcfg.weaponLight(weaponId, "muzzleFlash");
        Debug::log(Debug::Category::Render,
            "[DYNAMIC LIGHT] spawnMuzzleFlash weaponId='%s' configEnabled=%d "
            "pos=(%.2f,%.2f,%.2f) color=(%.2f,%.2f,%.2f) intensity=%.2f radius=%.2f lifetime=%.3f\n",
            weaponId.c_str(), (int)wcfg.enabled,
            position.x, position.y, position.z,
            wcfg.color.r, wcfg.color.g, wcfg.color.b,
            wcfg.intensity, wcfg.radius, wcfg.lifetime);
        if (wcfg.enabled) {
            float randIntensity = wcfg.randomIntensityMin +
                (wcfg.randomIntensityMax - wcfg.randomIntensityMin) * ((float)rand() / (float)RAND_MAX);
            float randRadius = wcfg.randomRadiusMin +
                (wcfg.randomRadiusMax - wcfg.randomRadiusMin) * ((float)rand() / (float)RAND_MAX);
            DynamicLight* light = DynamicLightManager::instance().spawn(
                position + wcfg.positionOffset,
                wcfg.color,
                wcfg.intensity * randIntensity,
                wcfg.radius * randRadius,
                wcfg.lifetime,
                wcfg.fadeIn,
                wcfg.fadeOut);
            if (light) {
                Debug::log(Debug::Category::Render,
                    "[DYNAMIC LIGHT] SPAWNED id=%u pos=(%.2f,%.2f,%.2f) "
                    "color=(%.2f,%.2f,%.2f) intensity=%.2f radius=%.2f lifetime=%.3f\n",
                    light->id, light->position.x, light->position.y, light->position.z,
                    light->color.r, light->color.g, light->color.b,
                    light->intensity, light->radius, light->lifetime);
            }
        }
    }

    return (spawnVisual && cfg.enabled) ? spawn(e) : nullptr;
}

EffectPart* EffectPartSystem::spawnImpactSphereTick(glm::vec3 position, glm::vec3 color,
                                                    float radius, bool configDriven) {
    const auto& tcfg = HitEffects::config().impactTick;
    EffectPart e;
    e.position = position;
    e.replayType = "impact_tick";
    e.color = color;
    e.maxLifetime = tcfg.lifetime > 0.0f ? tcfg.lifetime : 1.0f / 60.0f;
    e.lifetime = 0.0f;
    e.scale = radius;
    e.endScale = radius;
    e.alpha = 1.0f;
    e.billboardText = false;
    e.sticky = true;
    if (configDriven)
        e.label = "hitfx.impactTick";
    EffectPart* spawned = spawn(e);
    if (configDriven && isHitFxTraceEnabled()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "hitfx.impact_tick.decision", "hitfx-impact-tick", "spawned", (uint32_t)gGlobalTick,
            nlohmann::json{{"decision", spawned ? "spawned" : "rejected"},
                           {"source", "live"}, {"config_enabled", tcfg.enabled},
                           {"effect_created", spawned != nullptr},
                           {"position", {position.x, position.y, position.z}},
                           {"radius", radius}, {"lifetime_seconds", e.maxLifetime}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return spawned;
}

EffectPart* EffectPartSystem::spawnImpactSphereTickCfg(glm::vec3 position) {
    const auto& tcfg = HitEffects::config().impactTick;
    if (!tcfg.enabled) {
        if (isHitFxTraceEnabled()) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "hitfx.impact_tick.decision", "hitfx-impact-tick", "suppressed", (uint32_t)gGlobalTick,
                nlohmann::json{{"decision", "suppressed"}, {"source", "live"},
                               {"config_enabled", false}, {"effect_created", false},
                               {"position", {position.x, position.y, position.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return nullptr;
    }
    return spawnImpactSphereTick(position, tcfg.color, tcfg.radius, true);
}

EffectPart* EffectPartSystem::spawnTracer(glm::vec3 start, glm::vec3 end, const std::string& sourceActorId, float sizeScale, const std::string& weaponId) {
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    const WeaponTracerConfig& tc = WeaponTracersConfig::instance().forWeapon(weaponId);
    // Default the visible beam thickness to the weapon's beam_thickness
    // (weapons.json) so the visual matches the hitbox; the tracer JSON can
    // override it explicitly per weapon.
    float beamThickness = tc.thickness;
    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    if (def && !def->tracerEnabled)
        return nullptr;
    if (!tc.thicknessSet)
    {
        if (def && def->tracerThickness >= 0.0f)
            beamThickness = def->tracerThickness;
        else if (def && def->beamThickness > 0.0f)
            beamThickness = def->beamThickness;
    }
    EffectPart e;
    e.position = start;
    e.replayType = "tracer";
    e.endPosition = end;
    e.color = tc.color;
    e.maxLifetime = std::max(0.01f, tc.lifetime);
    e.scale = beamThickness * sfx;
    e.endScale = tc.endScale * sfx;
    e.thickness = beamThickness * sfx;
    e.endThickness = tc.endThickness * sfx;
    e.alpha = tc.startAlpha;
    e.billboardText = false;
    e.sticky = true;
    e.beam = true;
    e.sourceActorId = sourceActorId;
    e.assetId = weaponId;
    if (!tc.enabled)
        return nullptr;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnDeathEllipsoid(glm::vec3 position, glm::vec3 direction,
                                                   float length, float radius, float lifetime, float sizeScale)
{
    const auto& deCfg = HitEffects::config().deathEllipsoid;
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    e.position = position;
    // Store direction indicator in endPosition so the renderer can compute elongation
    glm::vec3 dir = glm::length(direction) > 0.001f ? glm::normalize(direction) : glm::vec3(1.0f, 0.0f, 0.0f);
    e.endPosition = position + dir * length * sfx;
    e.replayType = "death_ellipsoid";
    e.color = glm::vec3(deCfg.color);
    e.alpha = deCfg.baseAlpha;
    e.maxLifetime = lifetime;
    e.scale = radius * sfx;
    e.endScale = radius * sfx;
    e.sticky = true;
    e.billboardText = false;
    e.affectedByGravity = false;
    Debug::log(Debug::Category::NpcCombat, "[DEATH ELLIPSOID] victim=%s pos=(%.2f,%.2f,%.2f) dir=(%.2f,%.2f,%.2f) lifetime=%.1f length=%.1f radius=%.1f",
               "", position.x, position.y, position.z, dir.x, dir.y, dir.z, lifetime, length, radius);
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnBulletImpact(glm::vec3 position, glm::vec3 normal, float sizeScale, float lifetimeScale, float alphaScale) {
    const auto& cfg = ImpactDecalsConfig::instance().data();
    if (!HitEffects::config().core.bulletImpact) return nullptr;
    if (!cfg.enabled || !cfg.bulletHoles.enabled) return nullptr;
    const auto& b = cfg.bulletHoles;
    glm::vec3 n = glm::length(normal) > 0.001f ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
    SurfaceDecal decal;
    decal.position = position + n * 0.01f;
    decal.normal = n;
    {
        const float ra = (float)(rand() % 6284) / 1000.0f;
        decal.axis = glm::vec3(std::cos(ra), std::sin(ra), 0.1234f);
        decal.rotationRadians = ra;
    }
    decal.color = b.color;
    decal.kind = SurfaceDecalKind::BulletHole;
    decal.radius = b.radius * std::clamp(sizeScale, 0.0f, 4.0f);
    decal.height = b.height;
    decal.lifetime = b.lifetime * std::clamp(lifetimeScale, 0.0f, 4.0f);
    decal.fadeTime = b.fadeTime * std::clamp(lifetimeScale, 0.0f, 4.0f);
    decal.alpha = b.alpha * std::clamp(alphaScale, 0.0f, 1.0f);
    decal.baseAlpha = decal.alpha;
    pushSurfaceDecal(decal, b.maxCount, "world_hit_bullet_hole");
    return nullptr;
}

void EffectPartSystem::spawnWorldCracks(glm::vec3 position, glm::vec3 normal,
                                        const glm::vec3& direction, float sizeScale,
                                        float lifetimeScale, float alphaScale) {
    const auto& cfg = ImpactDecalsConfig::instance().data();
    if (!cfg.enabled || !cfg.worldCracks.enabled) return;
    const auto& c = cfg.worldCracks;
    glm::vec3 n = glm::length(normal) > 0.001f ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
    glm::vec3 tangent = glm::normalize(
        std::fabs(n.z) < 0.9f
            ? glm::cross(n, glm::vec3(0.0f, 0.0f, 1.0f))
            : glm::cross(n, glm::vec3(0.0f, 1.0f, 0.0f)));
    // Use the complete square crack PNG as one stamp. Its authored alpha mask
    // already contains the branching crack shape; splitting it into thin quads
    // stretches the full image onto each segment and creates bars/shards.
    glm::vec3 axis = tangent;
    if (glm::length(direction) > 0.001f) {
        const glm::vec3 d = glm::normalize(direction);
        const glm::vec3 preferred = d - n * glm::dot(d, n);
        if (glm::length(preferred) >= 0.1f)
            axis = glm::normalize(preferred);
    }
    const float rotationRange = glm::radians(std::clamp(c.randomRotationDegrees, 0.0f, 360.0f));
    const float rotation = rotationRange * ((float)(rand() % 1001) / 1000.0f - 0.5f);
    const glm::vec3 perpendicular = glm::normalize(glm::cross(n, axis));
    axis = glm::normalize(axis * std::cos(rotation) +
                          perpendicular * std::sin(rotation));

    SurfaceDecal decal;
    decal.position = position + n * 0.005f;
    decal.normal = n;
    decal.axis = axis;
    decal.rotationRadians = rotation;
    decal.color = c.color;
    decal.kind = SurfaceDecalKind::Crack;
    decal.radius = std::max(0.01f, c.length * 0.5f) * std::clamp(sizeScale, 0.0f, 4.0f);
    decal.height = decal.radius * 2.0f;
    decal.lifetime = c.lifetime * std::clamp(lifetimeScale, 0.0f, 4.0f);
    decal.fadeTime = c.fadeTime * std::clamp(lifetimeScale, 0.0f, 4.0f);
    decal.alpha = c.alpha * std::clamp(alphaScale, 0.0f, 1.0f);
    decal.baseAlpha = decal.alpha;
    pushSurfaceDecal(decal, c.maxCount, "world_hit_crack");
}

bool EffectPartSystem::spawnExplosionMark(glm::vec3 position, glm::vec3 normal, float sizeScale) {
    const auto& cfg = ImpactDecalsConfig::instance().data();
    if (!cfg.enabled || !cfg.explosionMarks.enabled || !mDecalsEnabled) return false;
    const auto& c = cfg.explosionMarks;
    const glm::vec3 n = glm::length(normal) > 0.001f
        ? glm::normalize(normal) : glm::vec3(0.0f, 0.0f, 1.0f);
    glm::vec3 tangent = glm::normalize(
        std::fabs(n.z) < 0.9f
            ? glm::cross(n, glm::vec3(0.0f, 0.0f, 1.0f))
            : glm::cross(n, glm::vec3(0.0f, 1.0f, 0.0f)));
    const float rotationRange = glm::radians(std::clamp(c.randomRotationDegrees, 0.0f, 360.0f));
    const float rotation = rotationRange * ((float)(rand() % 1001) / 1000.0f - 0.5f);
    const glm::vec3 perpendicular = glm::normalize(glm::cross(n, tangent));
    tangent = glm::normalize(tangent * std::cos(rotation) + perpendicular * std::sin(rotation));

    SurfaceDecal decal;
    decal.position = position + n * 0.006f;
    decal.normal = n;
    decal.axis = tangent;
    decal.rotationRadians = rotation;
    decal.color = glm::vec3(1.0f);
    decal.kind = SurfaceDecalKind::ExplosionMark;
    decal.radius = std::max(0.01f, c.radius * std::clamp(sizeScale, 0.25f, 3.0f));
    decal.height = decal.radius * 2.0f;
    decal.lifetime = c.lifetime;
    decal.fadeTime = c.fadeTime;
    decal.alpha = c.alpha;
    decal.baseAlpha = decal.alpha;
    pushSurfaceDecal(decal, c.maxCount, "explosion_mark");
    return true;
}

void EffectPartSystem::pushSurfaceDecal(const SurfaceDecal& decal, int maxCount,
                                        const char* reason,
                                        const std::string& sourceActorId,
                                        const std::string& targetActorId) {
    if (!mDecalsEnabled) return;
    if (maxCount <= 0)
        maxCount = mDecalCap;
    SurfaceDecal stored = decal;
    stored.traceId = static_cast<uint64_t>(mDecalWriteIdx) + 1;
    stored.firstDrawTraced = false;
    if ((int)mSurfaceDecals.size() < maxCount) {
        mSurfaceDecals.push_back(stored);
    } else {
        mSurfaceDecals[mDecalWriteIdx % maxCount] = stored;
    }
    mDecalWriteIdx++;
    if (gHitFxTraceEnabled) {
        const auto& cfg = ImpactDecalsConfig::instance().data();
        const auto& group = stored.kind == SurfaceDecalKind::Blood ? cfg.blood
            : (stored.kind == SurfaceDecalKind::BulletHole ? cfg.bulletHoles
            : (stored.kind == SurfaceDecalKind::ExplosionMark ? cfg.explosionMarks : cfg.worldCracks));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "impact_decal.spawn", "decal-" + std::to_string(stored.traceId), reason, 0,
            nlohmann::json{{"decal_id", stored.traceId},
                           {"kind", stored.kind == SurfaceDecalKind::Blood ? "blood" :
                               (stored.kind == SurfaceDecalKind::BulletHole ? "bullet_hole" :
                               (stored.kind == SurfaceDecalKind::ExplosionMark ? "explosion_mark" : "world_crack"))},
                           {"source_actor", sourceActorId}, {"target_actor", targetActorId},
                           {"position", {stored.position.x, stored.position.y, stored.position.z}},
                           {"normal", {stored.normal.x, stored.normal.y, stored.normal.z}},
                           {"axis", {stored.axis.x, stored.axis.y, stored.axis.z}},
                           {"rotation_radians", stored.rotationRadians},
                           {"radius_world", stored.radius}, {"texture", group.texture},
                           {"texture_scale", group.textureScale},
                           {"quad_width_world", 2.0f * stored.radius * group.textureScale},
                           {"quad_height_world", 2.0f * stored.radius * group.textureScale},
                           {"stretch_mode", "uniform_surface_quad"},
                           {"base_alpha", stored.baseAlpha},
                           {"lifetime_seconds", stored.lifetime},
                           {"active_decals", mSurfaceDecals.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

EffectPart* EffectPartSystem::spawnDamageImpactSphere(glm::vec3 position, glm::vec3 direction, const std::string& victim)
{
    if (!ActorPresetWeapons::hitEffectsEnabled()) return nullptr;
    const auto& cfg = HitEffects::config().damageImpactSphere;
    if (!cfg.enabled) return nullptr;
    glm::vec3 dir = glm::length(direction) > 0.001f ? glm::normalize(direction) : glm::vec3(0.0f, 0.0f, 1.0f);
    float length = cfg.length;
    float radius = cfg.radius;
    EffectPart e;
    const float halfLength = std::max(0.001f, length * 0.5f);
    e.position = position - dir * halfLength;
    e.endPosition = position + dir * halfLength;
    e.replayType = "damage_impact_sphere";
    e.color = cfg.color;
    e.alpha = cfg.alpha;
    e.maxLifetime = cfg.lifetime;
    e.scale = radius;
    e.endScale = radius;
    e.sticky = true;
    e.billboardText = false;
    e.targetActorId = victim;
    Debug::log(Debug::Category::NpcCombat, "[DAMAGE IMPACT] victim=%s pos=(%.2f,%.2f,%.2f) dir=(%.2f,%.2f,%.2f) length=%.2f radius=%.2f lifetime=%.2f alpha=%.2f",
               victim.c_str(), position.x, position.y, position.z, dir.x, dir.y, dir.z, length, radius, e.maxLifetime, e.alpha);
    return spawn(e);
}

void EffectPartSystem::destroyOwner(unsigned int ownerId) {
    for (unsigned int i = 0; i < POOL_SIZE; ++i) {
        EffectPart& fx = mPool[i];
        if (!fx.alive) continue;
        if (fx.ownerId == ownerId) {
            fx.alive = false;
            fx.resetStrings();
            --mActiveCount;
            mFreeSlots.push_back(i);
            removeActiveSlot(i);
        }
    }
}

EffectPart* EffectPartSystem::spawn(const EffectPart& effect) {
    MIMITA_PERF_SCOPE("EffectPart::Spawn");
    if (mSpawnFrameCount >= mSpawnCap) {
        Debug::logThrottled(Debug::Category::Replay, "effect-spawn-cap", 1.0f,
            "[EFFECT POOL] spawn rejected: per-frame cap reached (%d/%d) type=%s\n",
            mSpawnFrameCount, mSpawnCap, effect.replayType.c_str());
        return nullptr;
    }
    mSpawnFrameCount++;
    if (gShotProfiler) {
        gShotProfiler->effectsSpawned++;
        gShotProfiler->poolLinearScans++;
    }

    ReplayEffectEvent event;
    event.type = effect.replayType;
    event.label = effect.label;
    event.position = effect.position;
    event.from = effect.position;
    event.to = effect.endPosition;
    event.rotation = effect.rotation;
    event.scale = effect.box ? effect.halfSize * 2.0f : glm::vec3(effect.scale);
    event.endScale = glm::vec3(effect.endScale);
    event.color = glm::vec4(effect.color, effect.alpha);
    event.velocity = effect.velocity;
    event.normal = effect.normal;
    event.direction = glm::length(effect.endPosition - effect.position) > 0.001f
        ? glm::normalize(effect.endPosition - effect.position)
        : glm::vec3(0.0f);
    event.lifetime = effect.maxLifetime;
    event.startDelay = std::max(0.0f, -effect.lifetime);
    event.alpha = effect.alpha;
    event.thickness = effect.thickness;
    event.endThickness = effect.endThickness;
    event.gravity = effect.gravity;
    event.sourceActorId = effect.sourceActorId;
    event.targetActorId = effect.targetActorId;
    event.texturePath = effect.texturePath;
    event.materialName = effect.materialName;
    event.assetId = effect.assetId;
    event.billboardText = effect.billboardText;
    event.beam = effect.beam;
    {
        auto ts = ShotProfiler::Scope(gShotProfiler ? &gShotProfiler->replayRecordMs : nullptr);
        if (effect.replayType != "debris" && effect.replayType != "debris_block" && effect.replayType != "debris_batch")
            captureReplayEffect(event);
        if (gShotProfiler) gShotProfiler->replayEventsCreated++;
    }

    if (!mFreeSlots.empty()) {
        unsigned int idx = mFreeSlots.back();
        mFreeSlots.pop_back();
        mPool[idx] = effect;
        mPool[idx].alive = true;
        ++mActiveCount;
        addActiveSlot(idx);
        mSpawnCursor = (idx + 1) % POOL_SIZE;
        if (gShotProfiler) {
            gShotProfiler->poolHits++;
            gShotProfiler->poolLinearScans++;
        }
        return &mPool[idx];
    }

    for (unsigned int i = 0; i < POOL_SIZE; ++i) {
        unsigned int idx = (mSpawnCursor + i) % POOL_SIZE;
        if (!mPool[idx].alive) {
            mPool[idx] = effect;
            mPool[idx].alive = true;
            ++mActiveCount;
            addActiveSlot(idx);
            mSpawnCursor = (idx + 1) % POOL_SIZE;
            if (gShotProfiler) {
                gShotProfiler->poolHits++;
                gShotProfiler->poolLinearScans += (i + 1);
            }
            return &mPool[idx];
        }
    }
    if (gShotProfiler) gShotProfiler->poolLinearScans += POOL_SIZE;
    Debug::logThrottled(Debug::Category::Replay, "effect-pool-full", 1.0f,
        "[EFFECT POOL] pool full: active=%u/%u type=%s\n",
        mActiveCount, POOL_SIZE, effect.replayType.c_str());
    return nullptr;
}

EffectPart* EffectPartSystem::spawnFootstep(glm::vec3 position, float sizeScale) {
    const auto& cfg = HitEffects::config().footstep;
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    e.position = position;
    e.replayType = "footstep";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    e.scale = cfg.startRadius * sfx;
    e.endScale = cfg.endRadius * sfx;
    e.billboardText = false;
    e.flatDecal = false;
    e.sticky = true;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnDash(glm::vec3 position, float sizeScale) {
    const auto& cfg = HitEffects::config().dash;
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    e.position = position;
    e.replayType = "dash";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    e.scale = cfg.startRadius * sfx;
    e.endScale = cfg.endRadius * sfx;
    e.billboardText = false;
    e.flatDecal = false;
    e.sticky = true;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnPerfectDash(glm::vec3 position, float sizeScale) {
    const auto& cfg = HitEffects::config().perfectDash;
    const auto& sc = SizeScalingConfig::instance().data();
    float ss = std::max(sizeScale, 0.001f);
    float sfx = sc.scale(1.0f, sc.hitfxRadiusExponent, ss);
    EffectPart e;
    e.position = position;
    e.replayType = "dash";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    e.scale = cfg.startRadius * sfx;
    e.endScale = cfg.endRadius * sfx;
    e.billboardText = false;
    e.flatDecal = false;
    e.sticky = true;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnFreeze(glm::vec3 position, float freezeDuration) {
    const auto& cfg = HitEffects::config().freeze;
    EffectPart e;
    e.position = position;
    e.replayType = "freeze";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    char buf[64];
    snprintf(buf, sizeof(buf), "freeze(%.2f)", freezeDuration);
    e.label = buf;
    e.scale = cfg.scale;
    e.billboardText = true;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnFreezeTrail(glm::vec3 position) {
    const auto& cfg = HitEffects::config().freezeTrail;
    EffectPart e;
    e.position = position;
    e.endPosition = position + glm::vec3(0.0f, 0.0f, cfg.length);
    e.replayType = "freeze_trail";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    e.lifetime = 0.0f;
    e.scale = cfg.radius;
    e.endScale = cfg.radius;
    e.alpha = cfg.alpha;
    e.sticky = true;
    e.billboardText = false;
    e.flatDecal = false;
    Debug::log(Debug::Category::Physics, "[VFX] freeze trail spawned pos=(%.2f %.2f %.2f) alpha=%.2f lifetime=%.2f\n",
               position.x, position.y, position.z, e.alpha, e.maxLifetime);
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnDownDash(glm::vec3 position) {
    const auto& cfg = HitEffects::config().downDash;
    EffectPart e;
    e.position = position;
    e.endPosition = position + glm::vec3(0.0f, 0.0f, cfg.length);
    e.replayType = "down_dash";
    e.color = cfg.color;
    e.maxLifetime = cfg.lifetime;
    e.lifetime = 0.0f;
    e.scale = cfg.radius;
    e.endScale = cfg.radius;
    e.alpha = cfg.alpha;
    e.sticky = true;
    e.billboardText = false;
    e.flatDecal = false;
    Debug::log(Debug::Category::Physics, "[VFX] down dash spawned pos=(%.2f %.2f %.2f) alpha=%.2f lifetime=%.2f\n",
               position.x, position.y, position.z, e.alpha, e.maxLifetime);
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnBodyContactSpark(glm::vec3 playerPos, glm::vec3 contactPoint, glm::vec3 velocity, float partRadius) {
    const auto& cfg = HitEffects::config().bodyContactSpark;
    if (!cfg.enabled) return nullptr;

    glm::vec3 toContact = contactPoint - playerPos;
    float dist = glm::length(toContact);
    if (dist < 0.001f) return nullptr;

    float speed = glm::length(velocity);
    float len = dist + speed * cfg.speedScale;
    float rad = cfg.baseRadius;
    float lifetimeSec = cfg.lifetimeTicks * (1.0f / 60.0f);

    EffectPart e;
    e.position = playerPos;
    e.endPosition = contactPoint;
    e.replayType = "body_spark";
    e.color = cfg.color;
    e.alpha = cfg.alpha;
    e.maxLifetime = lifetimeSec;
    e.scale = rad;
    e.endScale = rad;
    e.sticky = true;
    e.billboardText = false;
    e.flatDecal = false;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnImpact(glm::vec3 position, glm::vec3 color, const char* label) {
    EffectPart e;
    e.position = position;
    e.replayType = label ? label : "impact";
    e.color = color;
    e.maxLifetime = 1.0f;
    e.label = label;
    e.scale = 0.2f;
    e.billboardText = true;
    return spawn(e);
}

EffectPart* EffectPartSystem::spawnCustom(glm::vec3 position, glm::vec3 color, float lifetime, const char* label) {
    EffectPart e;
    e.position = position;
    e.replayType = label ? label : "custom";
    e.color = color;
    e.maxLifetime = lifetime;
    e.label = label;
    e.scale = 0.2f;
    e.billboardText = true;
    return spawn(e);
}

void EffectPartSystem::queueWorldHit(glm::vec3 position, glm::vec3 normal, glm::vec3 direction,
                                      float debrisForce, const std::string& attacker,
                                      const std::string& weaponSource)
{
    int count = mPendingTail - mPendingHead;
    if (count >= MAX_PENDING_HITS)
        return;
    int idx = mPendingTail % MAX_PENDING_HITS;
    mPendingHits[idx].position = position;
    mPendingHits[idx].normal = normal;
    mPendingHits[idx].direction = direction;
    mPendingHits[idx].debrisForce = debrisForce;
    mPendingHits[idx].attacker = attacker;
    mPendingHits[idx].weaponSource = weaponSource;
    ++mPendingTail;
}

void EffectPartSystem::drainPendingWorldHits(int maxCount)
{
    int count = mPendingTail - mPendingHead;
    int toDrain = std::min(count, maxCount);
    for (int i = 0; i < toDrain; ++i) {
        int idx = mPendingHead % MAX_PENDING_HITS;
        const auto& h = mPendingHits[idx];
        if (mEffectsEnabled) {
            HitEvent ev;
            ev.position = h.position;
            ev.normal = h.normal;
            ev.direction = h.direction;
            ev.hitWorld = true;
            ev.damage = 0;
            ev.attacker = h.attacker;
            ev.weaponSource = h.weaponSource;
            HitEffects::onHit(ev);
            spawnWorldDebris(h.position, h.normal, h.debrisForce);
        }
        ++mPendingHead;
    }
}

void EffectPartSystem::clear() {
    for (unsigned int i = 0; i < POOL_SIZE; ++i) {
        EffectPart& slot = mPool[i];
        if (slot.alive) {
            slot.alive = false;
            slot.resetStrings();
        }
    }
    mActiveCount = 0;
    mFreeSlots.clear();
    mFreeSlots.reserve(POOL_SIZE);
    mActiveSlots.clear();
    mActiveSlots.reserve(POOL_SIZE);
    mActiveSlotPositions.fill(-1);
    for (unsigned int i = 0; i < POOL_SIZE; ++i)
        mFreeSlots.push_back(i);
    mBloodParticles.clear();
    mSurfaceDecals.clear();
    mBloodDebugSegmentCount = 0;
    mPendingHead = 0;
    mPendingTail = 0;
}

namespace MimitaEffects {

bool isCosmeticEffectPreset(const std::string& name)
{
    return name == "spark_burst" || name == "heal_glow" ||
           name == "ring_pulse" || name == "confetti_pop";
}

void applyCosmeticReplayStyle(const std::string& replayType, EffectPart& part)
{
    part.affectedByGravity = part.gravity > 0.0f;
    if (replayType == "cosmetic_spark_burst") {
        part.box = true;
        part.useEndColor = true;
        part.endColor = glm::vec3(1.0f, 0.22f, 0.08f);
        part.useEndAlpha = true;
        part.endAlpha = 0.05f;
        part.drag = 1.2f;
    } else if (replayType == "cosmetic_heal_glow") {
        part.box = false;
        part.useEndColor = true;
        part.endColor = glm::vec3(0.82f, 1.0f, 0.88f);
        part.useEndAlpha = true;
        part.endAlpha = 0.0f;
        part.drag = 0.4f;
    } else if (replayType == "cosmetic_ring_pulse") {
        part.box = true;
        part.useEndColor = true;
        part.endColor = glm::vec3(0.95f, 0.98f, 1.0f);
        part.useEndAlpha = true;
        part.endAlpha = 0.0f;
        part.drag = 2.4f;
    } else if (replayType == "cosmetic_confetti_pop") {
        part.box = true;
        part.useEndColor = true;
        part.endColor = part.color * 0.65f;
        part.useEndAlpha = true;
        part.endAlpha = 0.0f;
        part.drag = 0.8f;
    }
}

int spawnCosmeticEffectPreset(EffectPartSystem& system, const std::string& name,
                              const EffectPart& base)
{
    if (!isCosmeticEffectPreset(name)) return 0;
    const float callerLifetime = base.maxLifetime > 0.0f ? base.maxLifetime : 0.0f;
    const float callerScale = std::isfinite(base.scale) && base.scale > 0.0f
        ? base.scale : 1.0f;
    auto emit = [&](EffectPart part) {
        if (!(part.maxLifetime > 0.0f)) return 0;
        part.lifetime = 0.0f;
        part.position += base.position;
        part.label = base.label.empty() ? name : base.label;
        part.sourceActorId = base.sourceActorId;
        part.targetActorId = base.targetActorId;
        part.billboardText = false;
        part.useEndColor = true;
        part.useEndAlpha = true;
        part.alive = false;
        return system.spawn(part) ? 1 : 0;
    };
    int spawned = 0;
    if (name == "spark_burst") {
        const float life = callerLifetime > 0.0f ? callerLifetime : 0.9f;
        for (int i = 0; i < 10; ++i) {
            const float a = (float)i * 6.2831853f / 10.0f;
            EffectPart p;
            p.replayType = "cosmetic_spark_burst";
            p.box = true;
            p.halfSize = glm::vec3(0.07f * callerScale);
            p.position = glm::vec3(std::cos(a), std::sin(a), 0.12f) * (0.16f * callerScale);
            p.velocity = glm::vec3(std::cos(a), std::sin(a), 0.8f) * (3.2f * callerScale);
            p.gravity = 7.5f;
            p.affectedByGravity = true;
            p.drag = 1.2f;
            p.color = glm::vec3(1.0f, 0.78f, 0.22f);
            p.endColor = glm::vec3(1.0f, 0.22f, 0.08f);
            p.scale = 1.0f;
            p.endScale = 0.2f;
            p.alpha = 1.0f;
            p.endAlpha = 0.05f;
            p.maxLifetime = life;
            spawned += emit(std::move(p));
        }
    } else if (name == "heal_glow") {
        const float life = callerLifetime > 0.0f ? callerLifetime : 1.2f;
        for (int i = 0; i < 8; ++i) {
            const float a = (float)i * 6.2831853f / 8.0f;
            EffectPart p;
            p.replayType = "cosmetic_heal_glow";
            p.position = glm::vec3(std::cos(a) * 0.35f, std::sin(a) * 0.35f,
                                   0.18f * (float)(i % 4)) * callerScale;
            p.velocity = glm::vec3(std::cos(a) * 0.25f, std::sin(a) * 0.25f,
                                   1.15f) * callerScale;
            p.gravity = 0.15f;
            p.affectedByGravity = true;
            p.drag = 0.4f;
            p.color = glm::vec3(0.35f, 1.0f, 0.55f);
            p.endColor = glm::vec3(0.82f, 1.0f, 0.88f);
            p.scale = 0.10f * callerScale;
            p.endScale = 0.03f * callerScale;
            p.alpha = 0.95f;
            p.endAlpha = 0.0f;
            p.maxLifetime = life;
            spawned += emit(std::move(p));
        }
    } else if (name == "ring_pulse") {
        const float life = callerLifetime > 0.0f ? callerLifetime : 0.8f;
        for (int i = 0; i < 14; ++i) {
            const float a = (float)i * 6.2831853f / 14.0f;
            EffectPart p;
            p.replayType = "cosmetic_ring_pulse";
            p.box = true;
            p.halfSize = glm::vec3(0.06f, 0.18f, 0.06f) * callerScale;
            p.rotation = glm::vec3(0.0f, 0.0f, glm::degrees(a));
            p.position = glm::vec3(std::cos(a), std::sin(a), 0.05f) *
                         (1.1f * callerScale);
            p.velocity = glm::vec3(std::cos(a), std::sin(a), 0.0f) *
                         (3.4f * callerScale);
            p.gravity = 0.0f;
            p.drag = 2.4f;
            p.color = glm::vec3(0.25f, 0.9f, 1.0f);
            p.endColor = glm::vec3(0.95f, 0.98f, 1.0f);
            p.scale = 1.0f;
            p.endScale = 0.4f;
            p.alpha = 1.0f;
            p.endAlpha = 0.0f;
            p.maxLifetime = life;
            spawned += emit(std::move(p));
        }
    } else if (name == "confetti_pop") {
        const float life = callerLifetime > 0.0f ? callerLifetime : 1.4f;
        for (int i = 0; i < 12; ++i) {
            const float a = (float)i * 2.399963f;
            const float up = 2.4f + 0.22f * (float)(i % 5);
            EffectPart p;
            p.replayType = "cosmetic_confetti_pop";
            p.box = true;
            p.halfSize = glm::vec3(0.055f) * callerScale;
            p.position = glm::vec3(std::cos(a) * 0.18f, std::sin(a) * 0.18f,
                                   0.12f) * callerScale;
            p.velocity = glm::vec3(std::cos(a) * 2.1f, std::sin(a) * 2.1f,
                                   up) * callerScale;
            p.gravity = 5.5f;
            p.affectedByGravity = true;
            p.drag = 0.8f;
            p.color = (i % 3 == 0) ? glm::vec3(1.0f, 0.35f, 0.35f)
                     : (i % 3 == 1) ? glm::vec3(0.35f, 0.85f, 1.0f)
                                    : glm::vec3(1.0f, 0.88f, 0.25f);
            p.endColor = p.color * 0.65f;
            p.rotation = glm::vec3((float)(i * 37 % 180), (float)(i * 53 % 180),
                                   (float)(i * 71 % 360));
            p.angularVelocity = glm::vec3(90.0f, 70.0f, 120.0f);
            p.scale = 1.0f;
            p.endScale = 0.7f;
            p.alpha = 1.0f;
            p.endAlpha = 0.0f;
            p.maxLifetime = life;
            spawned += emit(std::move(p));
        }
    }
    return spawned;
}

}  // namespace MimitaEffects

int EffectPartSystem::collectAlive(PartSnapshot* out, int maxCount, float minAlpha) const
{
    int count = 0;
    for (unsigned int slotIndex : mActiveSlots) {
        const EffectPart& e = mPool[slotIndex];
        if (!e.alive || e.lifetime < 0.0f) continue;
        float t = std::clamp(e.lifetime / e.maxLifetime, 0.0f, 1.0f);
        float alpha = e.alpha;
        if (e.replayType != "death_ellipsoid" || HitEffects::config().deathEllipsoid.fade)
            alpha *= (1.0f - t);
        if (alpha < minAlpha) continue;
        if (count >= maxCount) break;
        out[count].position = e.position;
        out[count].scale = e.scale + (e.endScale - e.scale) * t;
        out[count].alpha = alpha;
        count++;
    }
    return count;
}
