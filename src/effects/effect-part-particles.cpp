// 08 17 2026, 14 20
/* purpose
* Updates pooled blood particles, surface decals, and queued blood spawns.
* Applies fade and optional color darkening without changing decal geometry.
* Does NOT own hit detection, config file parsing, or world rendering.
*/
#include "physics/config.h"
#include "effect-part.h"
#include "combat/actor-preset-weapons.h"
#include "entities/player.h"
#include "world/world.h"
#include "effects/hit-effects.h"
#include "config/impact-decals-config.h"
#include "debug/debug-log.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <glm/glm.hpp>

static float randomSignedRange(float amount)
{
    if (amount <= 0.0f) return 0.0f;
    const float t = (float)std::rand() / (float)RAND_MAX;
    return (t * 2.0f - 1.0f) * amount;
}

static float damageNumberScale(const DamageNumberConfig& cfg, int damage)
{
    if (!cfg.scaleByDamage)
        return 1.0f;
    const float value = (float)std::abs(damage);
    const float lowV = std::max(0.0f, cfg.damageScaleLowValue);
    const float midV = std::max(lowV + 0.001f, cfg.damageScaleMidValue);
    const float highV = std::max(midV + 0.001f, cfg.damageScaleHighValue);
    if (value <= lowV)
        return std::max(0.0f, cfg.damageScaleLow);
    if (value < midV)
    {
        const float t = (value - lowV) / (midV - lowV);
        return glm::mix(cfg.damageScaleLow, cfg.damageScaleMid, t);
    }
    if (value < highV)
    {
        const float t = (value - midV) / (highV - midV);
        return glm::mix(cfg.damageScaleMid, cfg.damageScaleHigh, t);
    }
    return std::max(0.0f, cfg.damageScaleHigh);
}

EffectPart* EffectPartSystem::spawnDamage(glm::vec3 position, const std::string& victim,
                                          int damage, bool percent) {
    if (!ActorPresetWeapons::damageNumbersEnabled()) return nullptr;
    const auto& cfg = HitEffects::config();
    const auto& dn = cfg.damageNumber;
    if (!cfg.core.damageNumbers || !dn.enabled) return nullptr;
    if (gHitFxTraceEnabled) {
        Debug::log(Debug::Category::NpcCombat, "[HITFX TRACE] Source=effect-part-particles.cpp Type=damage_number pos=(%.1f,%.1f,%.1f) damage=%d victim=%s\n",
                   position.x, position.y, position.z, damage, victim.c_str());
    }

    const float horizontalSpread = dn.randomHorizontalSpread + dn.spawnJitter;
    const float verticalSpread = dn.randomVerticalSpread + dn.spawnJitter;
    glm::vec3 jitter{
        randomSignedRange(horizontalSpread),
        randomSignedRange(horizontalSpread),
        randomSignedRange(verticalSpread)
    };

    EffectPart e;
    e.position = position + glm::vec3(dn.worldOffsetX, dn.worldOffsetY, dn.worldOffsetZ) + jitter;
    const bool criticalDamage = !percent && damage >= dn.criticalDamageThreshold;
    e.color = percent ? dn.textColor
                      : (damage < 0 ? dn.healingColor
                                    : (criticalDamage ? dn.criticalColor : dn.textColor));
    e.velocity = glm::vec3(dn.moveX, dn.moveY, dn.moveZ) * dn.moveSpeed;
    const float criticalLifetime = dn.criticalLifetimeTicks > 0
        ? static_cast<float>(dn.criticalLifetimeTicks) / 60.0f
        : dn.lifetime;
    e.maxLifetime = std::max(0.01f, criticalDamage ? criticalLifetime : dn.lifetime);
    e.lifetime = -std::max(0.0f, dn.spawnDelay);
    e.label = percent
        ? ("+" + std::to_string(std::max(0, damage)) + "%")
        : (damage < 0 ? ("+" + std::to_string(-damage)) : std::to_string(damage));
    e.replayType = "damage_number";
    e.billboardText = true;
    const float damageScale = percent ? 1.0f : damageNumberScale(dn, damage);
    e.scale = std::max(0.0f, dn.startScale) * damageScale;
    e.endScale = std::max(0.0f, dn.endScale) * damageScale;
    e.alpha = std::clamp(dn.startOpacity, 0.0f, 1.0f);
    return spawn(e);
}

void EffectPartSystem::updateBloodParticles(float dt) {
    constexpr float BLOOD_AIR_DRAG = 0.97f;
    const float drag = std::pow(BLOOD_AIR_DRAG, dt * 60.0f);
    for (BloodParticle& particle : mBloodParticles) {
        particle.position += particle.velocity * dt;
        particle.velocity.z -= std::max(0.0f, particle.gravity) * dt;
        particle.velocity *= drag;
        particle.age += dt;
        float fadeStart = particle.lifetime * 0.4f;
        if (particle.age > fadeStart) {
            particle.alpha = std::clamp(1.0f - (particle.age - fadeStart) / (particle.lifetime - fadeStart), 0.0f, 1.0f);
        }
    }
    mBloodParticles.erase(
        std::remove_if(
            mBloodParticles.begin(),
            mBloodParticles.end(),
            [](const BloodParticle& particle) { return particle.age >= particle.lifetime; }),
        mBloodParticles.end());
}

void EffectPartSystem::updateSurfaceDecals(float dt) {
    for (SurfaceDecal& decal : mSurfaceDecals) {
        decal.age += dt;
        const float holdTime = std::max(0.0f, decal.lifetime - decal.fadeTime);
        if (decal.age > holdTime && decal.fadeTime > 0.0f) {
            const float fadeT = std::clamp((decal.age - holdTime) / decal.fadeTime, 0.0f, 1.0f);
            decal.alpha = decal.baseAlpha * (1.0f - fadeT);
        }
        if (decal.darkenOverLifetime) {
            const float span = std::max(0.001f, decal.darkenEndSeconds - decal.darkenStartSeconds);
            const float darkenT = std::clamp((decal.age - decal.darkenStartSeconds) / span, 0.0f, 1.0f);
            decal.color = glm::mix(decal.colorStart, decal.colorEnd, darkenT);
        }
    }
    mSurfaceDecals.erase(
        std::remove_if(
            mSurfaceDecals.begin(),
            mSurfaceDecals.end(),
            [](const SurfaceDecal& decal) { return decal.age >= decal.lifetime; }),
        mSurfaceDecals.end());
}

void EffectPartSystem::updatePendingBloodDecals(float dt) {
    (void)dt;
    const auto& cfg = ImpactDecalsConfig::instance().data().blood.stagger;
    if (!cfg.enabled) { mBloodDecalRequests.clear(); return; }
    // Deferred ray-trace processing is handled in effect-part-blood.cpp
    // because traceBloodSegment and BloodWorldHit are defined there.
    // This function is kept for compatibility but the real work is in
    // processDeferredBloodDecals() called from the blood file.
}
