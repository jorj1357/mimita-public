#include "combat/weapon-runtime-types.h"
#include "combat/player-weapon-runtime.h"
#include "combat/weapon-definition.h"
#include "physics/collision-primitives.h"
#include "physics/config.h"
#include "npc-combat.h"
#include "npc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <glm/gtc/constants.hpp>

#include "audio/audio.h"
#include "camera.h"
#include "combat/weapon-fire.h"
#include "combat/pellet-pattern.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-audio.h"
#include "combat/weapon-grenade-launcher.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "effects/effect-part.h"
#include "physics/movement/physics-collision.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "npc/npc-internal.h"
#include "npc/npc-difficulty-config.h"
#include "hot-reload/module-host.h"
#include "modules/api/npc-behavior-api.h"

namespace {

bool lineOfSight(glm::vec3 from, glm::vec3 to, const World& world)
{
    glm::vec3 dir = to - from;
    float maxDist = glm::length(dir);
    if (maxDist < 0.1f) return false;
    dir /= maxDist;

    AABB rayBounds;
    rayBounds.min = glm::min(from, to);
    rayBounds.max = glm::max(from, to);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, rayBounds, 0.1f, candidates, "npcLineOfSight");

    for (int ti : candidates)
    {
        if (ti < 0 || ti >= (int)world.collision().collisionMesh.triangles.size()) continue;
        const CollisionTriangle& tri = world.collision().collisionMesh.triangles[ti];
        glm::vec3 e1 = tri.b - tri.a;
        glm::vec3 e2 = tri.c - tri.a;
        glm::vec3 pVec = glm::cross(dir, e2);
        float det = glm::dot(e1, pVec);
        if (std::fabs(det) < 0.0001f) continue;

        float invDet = 1.0f / det;
        glm::vec3 tVec = from - tri.a;
        float u = glm::dot(tVec, pVec) * invDet;
        if (u < 0.0f || u > 1.0f) continue;

        glm::vec3 qVec = glm::cross(tVec, e1);
        float v = glm::dot(dir, qVec) * invDet;
        if (v < 0.0f || u + v > 1.0f) continue;

        float t = glm::dot(e2, qVec) * invDet;
        if (t > 0.1f && t < maxDist - 1.5f)
            return false;
    }
    return true;
}

float effectiveRange(const WeaponDefinition& def)
{
    auto it = def.customParams.find("effectiveRange");
    if (it != def.customParams.end()) return it->second;
    if (def.projectileSpeed > 0.0f)
        return def.projectileSpeed * std::max(def.projectileLifetime, 2.0f);
    return 150.0f;
}

// R-NPC-TELEMETRY-03: the payload fire gate is separate from the goal gate.
// The visible run proved an off-level NPC keeps its objective goal but still
// fires, so this gate rejects a shot unless the shooter and target are both on
// the cart level band, both inside the cart engage leash, and have LOS. The
// event is change-edge per actor so a sustained deny does not flood the journal.
static void emitPayloadFireGate(const Npc& npc, bool allow, const char* reason,
                                bool inVolume, float selfLevelDelta,
                                float targetLevelDelta, float leash,
                                float band, float targetCartDistance) {
    static std::unordered_map<uint32_t, std::string> sLast;
    auto it = sLast.find(npc.id);
    if (it != sLast.end() && it->second == reason)
        return;
    sLast[npc.id] = reason;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.fire-gate", std::to_string(npc.id), reason,
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"allow", allow},
            {"reason", reason},
            {"in_volume", inVolume},
            {"self_level_delta_m", selfLevelDelta},
            {"target_level_delta_m", targetLevelDelta},
            {"leash_m", leash},
            {"level_band_m", band},
            {"target_cart_distance_m", targetCartDistance},
            {"target_distance_m", npc.sensors.targetDistance},
            {"target_id", npc.serverTargetId},
            {"has_los", !npc.cachedLoSBlocked},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void emitFireBlocked(const Npc& npc, const char* reason)
{
    // Change-edge diagnostic: a sustained block does not flood the journal, but
    // the first failing reason is always visible. This is how a "target visible
    // but never shoots" report becomes traceable to the exact gate.
    static std::unordered_map<uint32_t, std::pair<std::string, float>> sLast;
    const auto it = sLast.find(npc.id);
    const float now = npc.sensors.time;
    if (it != sLast.end() && it->second.first == reason &&
        now - it->second.second < 1.0f)
        return;
    sLast[npc.id] = {reason, now};
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.fire-blocked", std::to_string(npc.id), reason,
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"skill_tier", npc.behavior.skillTier},
            {"state", npcStateName(npc.stateMachine.currentState)},
            {"reason", reason},
            {"attack_cooldown", npc.attackCooldown},
            {"reaction_timer", npc.reactionTimer},
            {"target_distance", npc.sensors.targetDistance},
            {"target_visible", npc.sensors.hasTarget},
            {"cached_los_blocked", npc.cachedLoSBlocked},
            {"equipped", npc.body.equippedWeaponId},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void logAimDebug(const Npc& npc, const WeaponDefinition& def,
                         const glm::vec3& idealDir,
                         const glm::vec3& finalDir,
                         float maxErrorDeg, float actualErrorDeg,
                         bool accepted, bool hitEntity, bool hitWorld,
                         float damage, int targetHpBefore, int targetHpAfter,
                         const glm::vec3& shotOrigin, const glm::vec3& shotEnd)
{
    if (!StructuredLogger::instance().shouldLog(
            StructuredCategory::NpcCombat, StructuredLevel::Important))
        return;

    float angleDiff = glm::degrees(std::acos(std::clamp(glm::dot(idealDir, finalDir), -1.0f, 1.0f)));
    // Gun-vs-bullet mismatch: degrees between the model's planar facing and the
    // shot's planar direction. Near 0 = the gun points where the bullet goes.
    glm::vec3 planarFacing = glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f));
    glm::vec3 planarShot = glm::normalize(glm::vec3(finalDir.x, finalDir.y, 0.0f));
    float facingAimDeg = 0.0f;
    if (glm::length(planarFacing) > 0.001f && glm::length(planarShot) > 0.001f)
        facingAimDeg = glm::degrees(std::acos(std::clamp(glm::dot(planarFacing, planarShot), -1.0f, 1.0f)));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.shot", std::to_string(npc.id),
        accepted ? "shot_accepted" : "shot_not_executed",
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"skill_tier", npc.behavior.skillTier},
            {"weapon", def.id},
            {"accepted", accepted},
            {"fired", accepted},
            {"hit_trace_available", def.behaviorType == WeaponBehaviorType::Hitscan ||
                                    def.behaviorType == WeaponBehaviorType::Melee},
            {"hit_entity", hitEntity},
            {"hit_world", hitWorld},
            {"damage_on_target_mirror", damage},
            {"target_health_before", targetHpBefore},
            {"target_health_after", targetHpAfter},
            {"shot_origin", {shotOrigin.x, shotOrigin.y, shotOrigin.z}},
            {"shot_end", {shotEnd.x, shotEnd.y, shotEnd.z}},
            {"target_id", npc.serverTargetId},
            {"target_distance", npc.sensors.targetDistance},
            {"max_error_deg", maxErrorDeg},
            {"actual_error_deg", actualErrorDeg},
            {"facing_aim_deg", facingAimDeg},
            {"angle_diff_deg", angleDiff},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

} // anonymous namespace

float NpcCombat::aimErrorDegrees(float difficulty)
{
    const auto& cfg = NpcDifficultyConfig::instance().settings();
    if (cfg.forceHit)
        return 0.0f;
    float d01 = difficulty01(difficulty);
    return cfg.maxAngularErrorDegrees * (1.0f - d01 * cfg.difficultyErrorScale);
}

float NpcCombat::effectiveAimErrorDegrees(const Npc& npc)
{
    // Role behavior profile wins when it sets an aim error.
    if (npc.behavior.active && npc.behavior.aimErrorDeg >= 0.0f)
        return npc.behavior.aimErrorDeg;
    return aimErrorDegrees(npc.difficulty);
}

float NpcCombat::maxAngularErrorForAccuracy(float acc)
{
    if (acc > 0.0f) {
        return 45.0f / (1.0f + acc * 4.0f);
    }
    if (acc == 0.0f) return 45.0f;
    float t = -acc;
    float clamped = std::min(t / 400.0f, 1.0f);
    return 45.0f + 315.0f * clamped * clamped;
}

bool NpcCombat::rayCapsule(const glm::vec3& origin, const glm::vec3& dir,
                           const glm::vec3& a, const glm::vec3& b, float radius,
                           float& outDist, glm::vec3& outNormal)
{
    const float MAX_RAY = 1000.0f;

    glm::vec3 ab = b - a;
    float abLen = glm::length(ab);
    if (abLen < 0.0001f) return false;
    glm::vec3 abDir = ab / abLen;

    glm::vec3 rayEnd = origin + dir * MAX_RAY;
    glm::vec3 raySeg = rayEnd - origin;
    float rayLen = glm::length(raySeg);
    if (rayLen < 0.0001f) return false;
    glm::vec3 rayDir = raySeg / rayLen;

    glm::vec3 r = origin - a;
    float a_dot_b = glm::dot(rayDir, abDir);
    float a_dot_r = glm::dot(rayDir, r);
    float b_dot_r = glm::dot(abDir, r);

    float denom = 1.0f - a_dot_b * a_dot_b;
    float t, s;

    if (std::fabs(denom) < 0.0001f) {
        t = 0.0f;
        s = b_dot_r;
    } else {
        t = (a_dot_r - a_dot_b * b_dot_r) / denom;
        s = (a_dot_b * a_dot_r - b_dot_r) / denom;
    }

    struct { float s, t, d; } best = {s, 0.0f, 1e30f};
    auto checkS = [&](float sVal) {
        float tVal = (sVal <= 0.0f) ? a_dot_r : a_dot_r + a_dot_b * sVal;
        tVal = std::clamp(tVal, 0.0f, MAX_RAY);
        float dVal = glm::length((origin + rayDir * tVal) - (a + abDir * sVal));
        if (dVal < best.d) { best = {sVal, tVal, dVal}; }
    };
    if (s >= 0.0f && s <= abLen) {
        checkS(s);
    } else {
        checkS(0.0f);
        checkS(abLen);
    }
    t = best.t; s = best.s;

    glm::vec3 closestRay = origin + rayDir * t;
    glm::vec3 closestSeg = a + abDir * s;
    glm::vec3 diff = closestRay - closestSeg;
    float dist = glm::length(diff);

    if (dist < radius) {
        outDist = t;
        outNormal = dist > 0.001f ? diff / dist : -rayDir;
        return true;
    }
    return false;
}

glm::vec3 NpcCombat::applyAimError(const Npc& npc, glm::vec3 aimDir,
                                   float errorDeg)
{
    float maxErrorRad = glm::radians(errorDeg);
    if (maxErrorRad > 0.0001f) {
        float theta = random01(const_cast<Npc&>(npc).rngState) * glm::two_pi<float>();
        float radius = random01(const_cast<Npc&>(npc).rngState);
        radius = std::sqrt(radius) * std::tan(maxErrorRad);
        glm::vec3 up = std::fabs(aimDir.z) < 0.99f
            ? glm::vec3(0.0f, 0.0f, 1.0f)
            : glm::vec3(1.0f, 0.0f, 0.0f);
        glm::vec3 right = glm::normalize(glm::cross(aimDir, up));
        glm::vec3 fwd = glm::normalize(glm::cross(right, aimDir));
        aimDir = glm::normalize(aimDir +
            (right * std::cos(theta) + fwd * std::sin(theta)) * radius);
    }
    return aimDir;
}

static float computeFireAggression(const Npc& npc)
{
    float base = (npc.behavior.active && npc.behavior.aggression >= 0.0f)
        ? npc.behavior.aggression : npc.tuning.aggression;
    float healthFrac = (float)npc.body.currentHp / (float)npc.body.maxHp;
    float lowHealth = (1.0f - healthFrac) * 0.3f;
    float closeTarget = npc.sensors.targetDistance < 5.0f ? 0.3f : 0.0f;
    float recentlyHit = npc.hitReactionTimer > 0.0f ? 0.4f : 0.0f;
    float visible = npc.cachedLoSBlocked ? 0.0f : 0.2f;
    return glm::clamp(base + lowHealth + closeTarget + recentlyHit + visible, 0.0f, 1.0f);
}

static const char* fireReasonName(std::uint32_t reason)
{
    using namespace mimita_npc_behavior;
    switch (reason) {
    case FIRE_REASON_TARGET_DEAD: return "target_dead";
    case FIRE_REASON_COOLDOWN: return "cooldown";
    case FIRE_REASON_NO_WEAPON: return "no_weapon";
    case FIRE_REASON_RANGE: return "range_cap";
    case FIRE_REASON_NO_AMMO: return "no_ammo";
    case FIRE_REASON_START_RELOAD: return "start_reload";
    case FIRE_REASON_RELOADING: return "reloading";
    case FIRE_REASON_MAGAZINE_EMPTY: return "magazine_empty";
    case FIRE_REASON_NO_LOS: return "no_line_of_sight";
    default: return "module_block";
    }
}

bool NpcCombat::tryFire(Npc& npc, const World& world, Player& player, float dt)
{
    // Never fire at a dead/unconscious target. Stops the post-death shot/sound
    // spam where NPCs kept shooting the corpse every frame.
    if (player.dead || player.currentHp <= 0) {
        emitFireBlocked(npc, "target_dead");
        return false;
    }

    // Payload combat is local to the cart (R-PAYLOAD-NPC-02). The goal gate in
    // the utility brain did not stop fire in the visible run, so the fire path
    // itself rejects a shot unless shooter and target are on the cart level band
    // and inside the cart engage leash in X/Y. This is the authoritative gate.
    if (npc.utilityContext.payloadObjective) {
        const auto& payloadCapsule = npc.body.getCapsule();
        const float payloadHeight =
            glm::length(payloadCapsule.b - payloadCapsule.a) +
            2.0f * payloadCapsule.r;
        const glm::vec3& cart = npc.utilityContext.payloadCartPos;
        const float band =
            npc.behavior.techniques.navigation.goalArrivalVerticalM;
        const float leash =
            npc.behavior.techniques.navigation.verticalStepSearchRadiusM;
        const float selfFeetZ = npc.body.pos.z - payloadHeight * 0.5f;
        const float targetFeetZ = npc.sensors.targetPos.z - payloadHeight * 0.5f;
        const float selfLevelDelta = selfFeetZ - cart.z;
        const float targetLevelDelta = targetFeetZ - cart.z;
        const float selfCartDistance = glm::length(glm::vec2(
            npc.body.pos.x - cart.x, npc.body.pos.y - cart.y));
        const float targetCartDistance = glm::length(glm::vec2(
            npc.sensors.targetPos.x - cart.x, npc.sensors.targetPos.y - cart.y));
        const bool los = npc.sensors.hasTarget && !npc.cachedLoSBlocked;
        const bool selfOnLevel = std::fabs(selfLevelDelta) <= band;
        const bool targetOnLevel = std::fabs(targetLevelDelta) <= band;
        const bool selfInLeash = selfCartDistance <= leash;
        const bool targetInLeash = targetCartDistance <= leash;
        const bool inVolume = selfOnLevel && targetOnLevel &&
            selfInLeash && targetInLeash;
        const char* reason = !los ? "no_los"
            : !selfOnLevel ? "self_off_level"
            : !targetOnLevel ? "target_off_level"
            : !selfInLeash ? "self_out_of_leash"
            : !targetInLeash ? "target_out_of_leash"
            : "allowed";
        const bool allowed = inVolume && los;
        emitPayloadFireGate(npc, allowed, reason, inVolume, selfLevelDelta,
                            targetLevelDelta, leash, band, targetCartDistance);
        if (!allowed) {
            emitFireBlocked(npc, reason);
            return false;
        }
    }

    const int hpBeforeShot = player.currentHp;

    float dist = npc.sensors.targetDistance;

    const auto& npcDiffSettings = NpcDifficultyConfig::instance().settings();
    const float dmgMul = npcDiffSettings.damageMultiplier;
    // NPC bullets are thin (npcHitRadius) so the aim error cone matters and
    // shots can genuinely miss; the player's own weapon keeps its fat beam.
    const float beamOverride = npcDiffSettings.npcHitRadius;

    const WeaponDefinition* def = WeaponRegistry::instance().get(npc.body.equippedWeaponId);
    if (!def)
    {
        emitFireBlocked(npc, "no_weapon");
        return false;
    }

    Debug::log(Debug::Category::NpcCombat,
        "[NPC FIRE] id=%u equippedWeaponId=%s defId=%s behaviorType=%d pellets=%d damage=%.0f\n",
        npc.id, npc.body.equippedWeaponId.c_str(), def->id.c_str(),
        (int)def->behaviorType, def->pelletCount, def->damage);

    auto& rt = npc.body.weaponRuntimeState().runtimes[def->id];

    mimita_npc_behavior::FireGateV1 gate{};
    gate.version = mimita_npc_behavior::ABI_VERSION;
    gate.structSize = sizeof(gate);
    gate.actorId = npc.id;
    gate.tick = 0;
    auto setFireFlag = [&](mimita_npc_behavior::FireFlag flag) {
        gate.flags |= static_cast<std::uint32_t>(flag);
    };
    setFireFlag(mimita_npc_behavior::FIRE_HAS_TARGET);
    if (player.currentHp > 0) setFireFlag(mimita_npc_behavior::FIRE_TARGET_ALIVE);
    if (!npc.cachedLoSBlocked) {
        setFireFlag(mimita_npc_behavior::FIRE_TARGET_VISIBLE);
        setFireFlag(mimita_npc_behavior::FIRE_LOS_CLEAR);
    }
    if (npc.attackCooldown <= 0.0f) setFireFlag(mimita_npc_behavior::FIRE_COOLDOWN_READY);
    setFireFlag(mimita_npc_behavior::FIRE_HAS_WEAPON);
    if (npcFiringRangeBlocked(dist)) setFireFlag(mimita_npc_behavior::FIRE_RANGE_BLOCKED);
    if (rt.currentAmmo > 0 || rt.reserveAmmo > 0)
        setFireFlag(mimita_npc_behavior::FIRE_HAS_AMMO_OR_RESERVE);
    if (rt.currentAmmo <= 0) setFireFlag(mimita_npc_behavior::FIRE_MAGAZINE_EMPTY);
    if (rt.isReloading) setFireFlag(mimita_npc_behavior::FIRE_RELOADING);
    gate.targetDistance = dist;
    gate.healthFraction = (float)npc.body.currentHp /
        (float)std::max(1, npc.body.maxHp);
    gate.attackCooldown = npc.attackCooldown;
    gate.reloadTime = def->reloadTime;
    gate.aggression = computeFireAggression(npc);
    gate.fireCadenceMultiplier = 1.0f;
    gate.currentAmmo = (std::uint32_t)std::max(0, rt.currentAmmo);
    gate.reserveAmmo = (std::uint32_t)std::max(0, rt.reserveAmmo);
    gate.magazineSize = (std::uint32_t)std::max(0, def->magazineSize);
    gate.behaviorType = (std::uint32_t)def->behaviorType;

    const bool moduleGate =
        ModuleHost::instance().npcFireGate(&gate) && gate.outUseModule != 0;
    if (moduleGate)
    {
        static std::unordered_map<std::uint32_t, std::uint32_t> sLoggedGate;
        auto logged = sLoggedGate.find(npc.id);
        if (logged == sLoggedGate.end() ||
            logged->second != gate.outGeneration) {
            sLoggedGate[npc.id] = gate.outGeneration;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcCombat, StructuredLevel::Important,
                "npc.fire-gate.module", std::to_string(npc.id),
                "module-owned fire gate evaluated", 0,
                nlohmann::json{
                    {"actor", npc.id},
                    {"allow", gate.outAllow},
                    {"reason", gate.outReason},
                    {"generation", gate.outGeneration},
                    {"current_ammo", gate.currentAmmo},
                    {"reserve_ammo", gate.reserveAmmo},
                    {"cooldown", gate.attackCooldown}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (!gate.outAllow)
        {
            if (gate.outStartReload)
            {
                rt.isReloading = true;
                rt.reloadTimer = def->reloadTime;
                Debug::log(Debug::Category::NpcCombat,
                    "[NPC RELOAD] npc=%u weapon=%s started reload=%.2fs ammo=%d reserve=%d",
                    npc.id, def->id.c_str(), def->reloadTime,
                    rt.currentAmmo, rt.reserveAmmo);
            }
            emitFireBlocked(npc, fireReasonName(gate.outReason));
            return false;
        }
    }
    else
    {
        if (npc.attackCooldown > 0.0f)
        {
            emitFireBlocked(npc, "cooldown");
            return false;
        }
        // Range gate is effectively unlimited so an NPC never idles purely
        // because a target is far away; the weapon still applies its own range.
        if (npcFiringRangeBlocked(dist))
        {
            emitFireBlocked(npc, "range_cap");
            return false;
        }
        if (rt.currentAmmo <= 0 && rt.reserveAmmo <= 0)
        {
            emitFireBlocked(npc, "no_ammo");
            return false;
        }
        if (rt.currentAmmo <= 0 && rt.reserveAmmo > 0 && !rt.isReloading)
        {
            rt.isReloading = true;
            rt.reloadTimer = def->reloadTime;
            Debug::log(Debug::Category::NpcCombat,
                "[NPC RELOAD] npc=%u weapon=%s started reload=%.2fs ammo=%d reserve=%d",
                npc.id, def->id.c_str(), def->reloadTime, rt.currentAmmo, rt.reserveAmmo);
            emitFireBlocked(npc, "start_reload");
            return false;
        }
        if (rt.isReloading)
        {
            emitFireBlocked(npc, "reloading");
            return false;
        }
        if (rt.currentAmmo <= 0)
        {
            emitFireBlocked(npc, "magazine_empty");
            return false;
        }
        // Use cached LOS from updateOneNpc (avoids redundant gather).
        if (npc.cachedLoSBlocked)
        {
            emitFireBlocked(npc, "no_line_of_sight");
            return false;
        }
    }

    glm::vec3 aimDir;
    // Gun-tip muzzle: project the shot origin forward along the model's facing
    // so tracers come from the revolver barrel, not the body center.
    glm::vec3 facingPlanar = glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f));
    if (glm::length(facingPlanar) < 0.001f)
        facingPlanar = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 npcPos = npc.body.pos + npcMuzzleOffset() + facingPlanar * 0.7f;

    // The bullet fires where the gun points (the model's smooth facing), tilted
    // up/down to the target's chest, plus a small arcade error cone. The NPC
    // must actually aim its gun at the target to hit; while the gun is still
    // turning, shots go where it points (wide). No snap: the model is not
    // teleported to the shot direction.
    const bool projectile = def->projectileSpeed > 0.0f &&
        (def->behaviorType == WeaponBehaviorType::Projectile ||
         def->behaviorType == WeaponBehaviorType::RocketLauncher ||
         def->behaviorType == WeaponBehaviorType::GrenadeLauncher ||
         def->behaviorType == WeaponBehaviorType::Godball);

    mimita_npc_behavior::AimPolicyV1 aimRequest{};
    aimRequest.version = mimita_npc_behavior::ABI_VERSION;
    aimRequest.structSize = sizeof(aimRequest);
    aimRequest.actorId = npc.id;
    aimRequest.tick = 0;
    aimRequest.flags = static_cast<std::uint32_t>(
        mimita_npc_behavior::AIM_HAS_TARGET);
    if (projectile) {
        aimRequest.flags |= static_cast<std::uint32_t>(
            mimita_npc_behavior::AIM_PROJECTILE);
    }
    if (npcDiffSettings.forceHit) {
        aimRequest.flags |= static_cast<std::uint32_t>(
            mimita_npc_behavior::AIM_FORCE_HIT);
    }
    aimRequest.selfPos[0] = npcPos.x;
    aimRequest.selfPos[1] = npcPos.y;
    aimRequest.selfPos[2] = npcPos.z;
    aimRequest.selfFacing[0] = facingPlanar.x;
    aimRequest.selfFacing[1] = facingPlanar.y;
    aimRequest.selfFacing[2] = facingPlanar.z;
    aimRequest.targetPos[0] = npc.sensors.targetPos.x;
    aimRequest.targetPos[1] = npc.sensors.targetPos.y;
    aimRequest.targetPos[2] = npc.sensors.targetPos.z;
    aimRequest.targetVel[0] = npc.sensors.targetVel.x;
    aimRequest.targetVel[1] = npc.sensors.targetVel.y;
    aimRequest.targetVel[2] = npc.sensors.targetVel.z;
    aimRequest.predictedTarget[0] = npc.sensors.predictedTarget.x;
    aimRequest.predictedTarget[1] = npc.sensors.predictedTarget.y;
    aimRequest.predictedTarget[2] = npc.sensors.predictedTarget.z;
    aimRequest.targetDistance = dist;
    aimRequest.projectileSpeed = def->projectileSpeed;
    aimRequest.aimLeadSeconds =
        npc.behavior.active && npc.behavior.aimLeadSeconds > 0.0f
            ? npc.behavior.aimLeadSeconds : 0.0f;
    aimRequest.difficulty01 = difficulty01(npc.difficulty);
    aimRequest.baseAimErrorDeg = npcDiffSettings.maxAngularErrorDegrees;
    aimRequest.profileAimErrorDeg =
        npc.behavior.active && npc.behavior.aimErrorDeg >= 0.0f
            ? npc.behavior.aimErrorDeg : -1.0f;
    aimRequest.difficultyErrorScale = npcDiffSettings.difficultyErrorScale;
    aimRequest.forceHit = npcDiffSettings.forceHit ? 1u : 0u;

    const bool moduleAim =
        ModuleHost::instance().npcAimPolicy(&aimRequest) &&
        aimRequest.outUseModule != 0;
    if (moduleAim) {
        static std::unordered_map<std::uint32_t, std::uint32_t> sLoggedAim;
        auto logged = sLoggedAim.find(npc.id);
        if (logged == sLoggedAim.end() ||
            logged->second != aimRequest.outGeneration) {
            sLoggedAim[npc.id] = aimRequest.outGeneration;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcCombat, StructuredLevel::Important,
                "npc.aim-policy.module", std::to_string(npc.id),
                "module-owned aim policy evaluated", 0,
                nlohmann::json{
                    {"actor", npc.id},
                    {"generation", aimRequest.outGeneration},
                    {"projectile", projectile},
                    {"error_deg", aimRequest.outErrorDeg},
                    {"target_distance", dist},
                    {"aim_lead_seconds", aimRequest.aimLeadSeconds}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    glm::vec3 aimPoint;
    float errorDeg;
    if (moduleAim) {
        aimPoint = glm::vec3(aimRequest.outAimPoint[0],
                             aimRequest.outAimPoint[1],
                             aimRequest.outAimPoint[2]);
        errorDeg = aimRequest.outErrorDeg;
    } else {
        // Fallback: hitscan uses the perception prediction; projectiles lead
        // by their real travel time plus the profile lead.
        aimPoint = npc.sensors.predictedTarget;
        if (projectile) {
            const float travel = dist / std::max(1.0f, def->projectileSpeed);
            const float extraLead =
                npc.behavior.active && npc.behavior.aimLeadSeconds > 0.0f
                    ? npc.behavior.aimLeadSeconds : 0.0f;
            aimPoint = npc.sensors.targetPos +
                npc.sensors.targetVel * (travel + extraLead);
        }
        errorDeg = NpcCombat::effectiveAimErrorDegrees(npc);
    }

    glm::vec3 toChest = (aimPoint + glm::vec3(0.0f, 0.0f, 0.8f)) - npcPos;
    float horizDist = glm::length(glm::vec2(toChest.x, toChest.y));
    float pitch = horizDist > 0.001f ? std::atan2(toChest.z, horizDist) : 0.0f;
    aimDir = glm::normalize(glm::vec3(
        facingPlanar.x * std::cos(pitch),
        facingPlanar.y * std::cos(pitch),
        std::sin(pitch)));
    aimDir = NpcCombat::applyAimError(npc, aimDir, errorDeg);

    glm::vec3 idealDir = glm::normalize(npc.sensors.targetPos + glm::vec3(0.0f, 0.0f, 0.8f) - npcPos);
    float angleDiff = glm::degrees(std::acos(std::clamp(glm::dot(idealDir, aimDir), -1.0f, 1.0f)));

    DBG(NpcCombat, "id=%u dist=%.1fm maxError=%.1fdeg "
        "ideal=(%.3f,%.3f,%.3f) final=(%.3f,%.3f,%.3f) diff=%.1fdeg "
        "weapon=%s ready=%s",
        npc.id, dist, errorDeg,
        idealDir.x, idealDir.y, idealDir.z,
        aimDir.x, aimDir.y, aimDir.z, angleDiff,
        def->id.c_str(), rt.currentAmmo > 0 ? "yes" : "empty");

    // Decrement ammo BEFORE firing
    if (def->magazineSize > 0)
        rt.currentAmmo = std::max(0, rt.currentAmmo - 1);

    bool fired = false;
    bool shotHitEntity = false;
    bool shotHitWorld = false;
    float shotDamage = 0.0f;
    // Actual endpoint (the damage trace). The server broadcast reads this so
    // the remote tracer goes exactly where the damage ray went (look == shoot == hit).
    glm::vec3 shotEnd = npcPos + aimDir * 100.0f;
    glm::vec3 shotNormal = glm::vec3(0.0f, 0.0f, 1.0f);
    switch (def->behaviorType) {
    case WeaponBehaviorType::None:
        // Empty-hand inventory item: it is equipable but never an NPC attack.
        break;
    case WeaponBehaviorType::Hitscan:
    {
        if (def->pelletCount > 1) {
            // Multi-pellet weapon (shotgun): fire all pellets in a spread pattern.
            // Play sound ONCE before the loop (not per-pellet).
            PelletPatternConfig ppc;
            ppc.pelletCount = def->pelletCount;
            ppc.spreadDegrees = def->spread;
            ppc.spreadSeed = const_cast<Npc&>(npc).rngState;
            glm::vec3 pelletDirs[MAX_PELLETS_PER_BLAST];
            int pelletCount = generatePelletDirections(aimDir, ppc, pelletDirs, MAX_PELLETS_PER_BLAST);

            WeaponAudio::playShootSound(*def, npcPos, 1.0f,
                                        0x80000000u | (npc.id & 0x7fffffffu));

            float totalDamage = 0.0f;
            bool anyHit = false;
            bool anyHitWorld = false;
            glm::vec3 lastEnd = npcPos + aimDir * 100.0f;
            npc.pelletResultCount = 0;
            npc.pelletSpreadSeed = ppc.spreadSeed;
            for (int p = 0; p < pelletCount && p < Npc::MAX_NPC_PELLETS; ++p) {
                RevolverShotResult shot = WeaponFire::tryFireHitscanDir(
                    *def, rt, npc.body, world, npcPos, pelletDirs[p], &player, dmgMul, beamOverride, false, true);
                totalDamage += shot.damage;
                npc.pelletResults[p].hitPos = shot.end;
                npc.pelletResults[p].hitNormal = shot.hitNormal;
                npc.pelletResults[p].hitEntity = shot.hitEntity;
                npc.pelletResults[p].hitWorld = shot.hitWorld;
                npc.pelletResultCount = p + 1;
                if (shot.hitEntity) {
                    anyHit = true;
                    lastEnd = shot.end;
                    shotNormal = shot.hitNormal;
                } else if (shot.hitWorld) {
                    anyHitWorld = true;
                    lastEnd = shot.end;
                    shotNormal = shot.hitNormal;
                }
            }
            fired = true;
            shotHitEntity = anyHit;
            shotDamage = totalDamage;
            shotEnd = lastEnd;
            shotHitWorld = anyHitWorld && !anyHit;
            Debug::log(Debug::Category::NpcCombat,
                "[NPC SHOT] id=%u weapon=%s pellets=%d totalDamage=%.0f hit=%d\n",
                npc.id, def->id.c_str(), pelletCount, totalDamage, (int)anyHit);
        } else {
            // Single-pellet weapon (revolver): tryFireHitscanDir applies
            // its own spread internally — do NOT pre-spread here.
            WeaponAudio::playShootSound(*def, npcPos, 1.0f,
                                        0x80000000u | (npc.id & 0x7fffffffu));
            RevolverShotResult shot = WeaponFire::tryFireHitscanDir(
                *def, rt, npc.body, world, npcPos, aimDir, &player, dmgMul,
                beamOverride, false);
            fired = shot.fired;
            if (fired) {
                shotEnd = shot.end;
                shotNormal = shot.hitNormal;
                shotHitEntity = shot.hitEntity;
                shotHitWorld = shot.hitWorld;
                shotDamage = shot.damage;
            }
            Debug::log(Debug::Category::NpcCombat, "[NPC SHOT] id=%u weapon=%s hitscan hit=%d damage=%.0f\n",
                       npc.id, def->id.c_str(), (int)shot.hitEntity, shot.damage);
        }
        break;
    }
    case WeaponBehaviorType::Projectile:
    case WeaponBehaviorType::RocketLauncher:
    {
        // NPC projectiles are authoritative server projectiles spawned by the
        // network owner. Do not run a separate local NPC rocket simulation.
        fired = true;
        {
            float range = effectiveRange(*def);
            shotEnd = npcPos + aimDir * (range > 0.0f ? range : 100.0f);
        }
        Debug::log(Debug::Category::NpcCombat, "[NPC SHOT] id=%u weapon=%s rocketLauncher dir=(%.2f %.2f %.2f)\n",
                   npc.id, def->id.c_str(), aimDir.x, aimDir.y, aimDir.z);
        break;
    }
    case WeaponBehaviorType::Swordsword:
        // Continuous blade contact and animation actions are server-owned;
        // firing a close-range ray here would apply a second, unrelated hit.
        break;
    case WeaponBehaviorType::Melee:
    {
        // Melee: use hitscan at close range for now (future: full melee AI)
        RevolverShotResult shot = WeaponFire::tryFireHitscanDir(*def, rt, npc.body, world, npcPos, aimDir, &player, dmgMul, beamOverride);
        fired = shot.fired;
        if (fired) {
            shotEnd = shot.end;
            shotNormal = shot.hitNormal;
            shotHitEntity = shot.hitEntity;
            shotHitWorld = shot.hitWorld;
            shotDamage = shot.damage;
        }
        Debug::log(Debug::Category::NpcCombat, "[NPC SHOT] id=%u weapon=%s melee(approx) hit=%d\n",
                   npc.id, def->id.c_str(), (int)shot.hitEntity);
        break;
    }
    case WeaponBehaviorType::Godball:
    case WeaponBehaviorType::GrenadeLauncher:
    {
        WeaponGrenadeLauncher::fire(*def, rt, npc.body, npcPos, aimDir);
        fired = true;
        {
            float range = effectiveRange(*def);
            shotEnd = npcPos + aimDir * (range > 0.0f ? range : 100.0f);
        }
        Debug::log(Debug::Category::NpcCombat, "[NPC SHOT] id=%u weapon=%s grenadeLauncher dir=(%.2f %.2f %.2f)\n",
                   npc.id, def->id.c_str(), aimDir.x, aimDir.y, aimDir.z);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
            "npc.grenade-thrown", std::to_string(npc.id), def->id,
            (uint32_t)(npc.sensors.time * 60.0f),
            nlohmann::json{{"actor", npc.id}, {"team", npc.body.matchTeam},
                           {"weapon", def->id},
                           {"position", {npcPos.x, npcPos.y, npcPos.z}},
                           {"direction", {aimDir.x, aimDir.y, aimDir.z}},
                           {"target_id", npc.serverTargetId}},
            __FILE__, __LINE__, __FUNCTION__);
        break;
    }
    }

    logAimDebug(npc, *def, idealDir, aimDir, errorDeg, angleDiff, fired,
                shotHitEntity, shotHitWorld, shotDamage, hpBeforeShot,
                player.currentHp, npcPos, shotEnd);

    if (player.currentHp < hpBeforeShot)
    {
        player.lastDamagedBy = npc.body.username.empty()
            ? "npc-" + std::to_string(npc.id) : npc.body.username;
        player.killedByWeapon = def->displayName.empty()
            ? def->id : def->displayName;
        Debug::log(Debug::Category::NpcCombat,
            "[NPC DAMAGE ATTRIBUTION] npc=%u name=%s weapon=%s victim=%s hpBefore=%d hpAfter=%d\n",
            npc.id, player.lastDamagedBy.c_str(), player.killedByWeapon.c_str(),
            player.username.c_str(), hpBeforeShot, player.currentHp);
    }

    // Remember the shot so the server broadcast sends the true tracer
    // (look == shoot == bullet endpoint). The model is NOT snapped to the shot
    // direction here — body.yaw follows currentFacing smoothly in buildInputState.
    if (fired)
    {
        npc.lastShotOrigin = npcPos;
        npc.lastShotEnd = shotEnd;
        npc.lastShotNormal = shotNormal;
        npc.hasLastShot = true;
        npc.lastShotHitWorld = shotHitWorld;
        // Only accepted attacks shorten an authored weapon visit. A rejected
        // shot or a blocked trigger does not skip to the next weapon.
        if (npc.behavior.active && !npc.behavior.weaponCycle.empty() &&
            npc.cycleWeapon == npc.body.equippedWeaponId &&
            npc.cycleVisitShotsRemaining > 0) {
            --npc.cycleVisitShotsRemaining;
            if (npc.cycleVisitShotsRemaining <= 0)
                npc.cycleVisitComplete = true;
        }
    }

    // Variable fire delay: blend between min and max based on aggression + rhythm.
    // The difficulty config overrides the weapon's own fire_delay for NPCs.
    const auto& npcCfg = NpcDifficultyConfig::instance().settings();
    float minDelay = std::max(npcCfg.fireDelayMin, def->fireDelay);
    float maxDelay = std::max(minDelay, npcCfg.fireDelayMax);
    // Role behavior cadence scales the fire delay (higher multiplier = faster).
    const float cadence = npc.behavior.active
        ? std::max(0.1f, npc.behavior.fireCadenceMultiplier) : 1.0f;
    minDelay = std::max(0.0f, minDelay / cadence);
    maxDelay = std::max(minDelay, maxDelay / cadence);
    float rawPos = random01(npc.rngState);
    float aggression = glm::clamp(computeFireAggression(npc) + npcCfg.aggressionBonus, 0.0f, 1.0f);
    npc.fireAggressionBias = aggression;
    float calm = 1.0f - aggression;
    float pos = rawPos - aggression * 0.35f + calm * 0.15f + npc.fireRhythmOffset * 0.2f;
    pos = glm::clamp(pos, 0.0f, 1.0f);
    npc.attackCooldown = minDelay + pos * (maxDelay - minDelay);
    // Hard profile floor: no weapon or cadence setting may fire faster than
    // this many fixed ticks between accepted NPC shots.
    if (npc.behavior.active && npc.behavior.fireIntervalTicks > 0) {
        const float profileFloor =
            static_cast<float>(npc.behavior.fireIntervalTicks) / 60.0f;
        npc.attackCooldown = std::max(npc.attackCooldown, profileFloor);
    }
    Debug::log(Debug::Category::NpcCombat,
        "[NPC FIRE DECISION] npc=%u weapon=%s min=%.3f max=%.1f "
        "aggression=%.2f rhythm=%+.2f pos=%.2f result=%.3f\n",
        npc.id, def->id.c_str(), minDelay, maxDelay,
        aggression, npc.fireRhythmOffset, pos, npc.attackCooldown);
    return fired;
}

bool NpcCombat::trySelfLaunch(Npc& npc, const World& world, float dt)
{
    (void)world;
    (void)dt;
    if (npc.body.dead || npc.body.currentHp <= 0) return false;
    const auto& tuning = npc.behavior.techniques.rocketJump;
    if (!tuning.enabled || npc.rocketJumpCooldown > 0.0f) return false;
    // Do not trade a traversal for a likely death. The explosion applies normal
    // self-damage, so keep a health margin instead of a zero-damage rocket.
    if (static_cast<float>(npc.body.currentHp) < tuning.minHealth) return false;
    const WeaponDefinition* def =
        WeaponRegistry::instance().get(npc.body.equippedWeaponId);
    if (!def) return false;
    if (def->behaviorType != WeaponBehaviorType::RocketLauncher &&
        def->behaviorType != WeaponBehaviorType::Projectile)
        return false;
    auto rtIt = npc.body.weaponRuntimeState().runtimes.find(def->id);
    if (rtIt == npc.body.weaponRuntimeState().runtimes.end()) return false;
    WeaponRuntime& rt = rtIt->second;
    if (rt.isReloading) return false;
    if (rt.currentAmmo <= 0 && rt.reserveAmmo <= 0) return false;

    glm::vec3 facingPlanar = glm::normalize(
        glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f));
    if (glm::length(facingPlanar) < 0.001f)
        facingPlanar = glm::vec3(1.0f, 0.0f, 0.0f);
    // Aim below and slightly behind the feet: the explosion pushes the actor
    // up and forward along the travel direction. The projectile, explosion,
    // self-damage, and knockback all remain the shared rocket owner.
    const glm::vec3 aimDir = glm::normalize(glm::vec3(
        -facingPlanar.x * 0.55f, -facingPlanar.y * 0.55f, -1.0f));
    const glm::vec3 origin = npc.body.pos + glm::vec3(0.0f, 0.0f, 0.15f);

    if (def->magazineSize > 0)
        rt.currentAmmo = std::max(0, rt.currentAmmo - 1);
    npc.attackCooldown = std::max(npc.attackCooldown, 0.35f);
    npc.rocketJumpCooldown = tuning.cooldownSeconds;
    npc.lastShotOrigin = origin;
    npc.lastShotEnd = origin + aimDir * 3.0f;
    npc.lastShotNormal = glm::vec3(0.0f, 0.0f, 1.0f);
    npc.hasLastShot = true;
    npc.lastShotHitWorld = true;
    npc.justFired = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.rocket-jump", std::to_string(npc.id), "self_launch",
        static_cast<uint32_t>(npc.sensors.time * 60.0f),
        nlohmann::json{{"actor", npc.id},
                       {"team", npc.body.matchTeam},
                       {"weapon", def->id},
                       {"aim", {aimDir.x, aimDir.y, aimDir.z}},
                       {"origin", {origin.x, origin.y, origin.z}},
                       {"hp", npc.body.currentHp},
                       {"ammo", rt.currentAmmo}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}
