// 08 09 2026, 14 30
/* purpose
* Main NPC system: update loop, sensing, and input-state building.
* Builds the two facing modes (aim-at-target vs face-movement) with config-driven
* turn speed, and drives NPC physics through the shared player movement code.
* Does NOT own NPC state selection, per-state movement, combat/firing, or config parsing.
* Does NOT render NPCs or manage NPC spawning.
*/

#include "physics/collision-primitives.h"
#include <nlohmann/json.hpp>
#include "physics/movement/player-movement-state.h"
#include "combat/player-weapon-runtime.h"
#include "camera.h"
#include "config.h"
#include "npc.h"
#include "entities/luau-animation-authoring.h"
#include "npc/npc-internal.h"
#include "npc/npc-difficulty-config.h"
#include "gamemode/match-roles.h"
#include "debug/debug-visuals.h"
#include "input/input-frame.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <unordered_map>

#include <glm/gtc/constants.hpp>

#include "combat/weapon-hit.h"
#include "debug/debug-log.h"
#include "debug/config-npc.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "perf/perf.h"
#include "perf/npc-cpu-probe.h"
#include "physics/physics-mini.h"
#include "physics/movement/actor-final-pose.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/physics-collision-subgrid.h"
#include "ragdoll/ragdoll-mode.h"
#include "render/render-player.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "audio/audio.h"
#include "effects/effect-part.h"
#include "devtools/dev-npc-selection.h"
#include "npc/npc-navigation.h"
#include "npc/npc-navigation-settings.h"
#include "npc/npc-combat.h"
#include "npc/npc-world-query.h"
#include "combat/weapon-registry.h"
#include "npc/npc-utility.h"
#include "perf/perf.h"
#include "npc/npc-state-machine.h"
#include "npc/npc-movement-context.h"
#include "actor/actor-intent.h"

static thread_local std::uint32_t gNpcAnimationBudgetTick =
    std::numeric_limits<std::uint32_t>::max();
static thread_local std::uint32_t gNpcCurrentSimTick = 0;
static thread_local std::uint32_t gNpcAnimationStridePhase = 0;
static thread_local double gNpcAnimationBudgetUsedMs = 0.0;
static thread_local bool gNpcPresentationBudgetEnabled = false;

// Server per-actor phase window. updateOneNpc already measures these costs for
// npc.slow-update; accumulate them instead of a second partial window so the
// server NPC tick owner can reconcile actor, server-phase, and canonical tick
// timing. Disabled until npcBeginSimulationTick enables it on the sim thread.
static thread_local bool gNpcActorPhaseWindowEnabled = false;
static thread_local NpcActorPhaseWindow gNpcActorPhaseWindow;

void npcActorPhaseWindowReset()
{
    gNpcActorPhaseWindow = NpcActorPhaseWindow{};
}

void npcActorPhaseWindowAccumulate(std::uint32_t actor,
                                   const NpcActorPhaseWindow& sample)
{
    if (!gNpcActorPhaseWindowEnabled)
        return;
    NpcActorPhaseWindow& w = gNpcActorPhaseWindow;
    w.updates += 1;
    w.senseRuns += sample.senseRuns;
    w.senseSkipped += sample.senseSkipped;
    w.navigationRuns += sample.navigationRuns;
    w.navigationSkipped += sample.navigationSkipped;
    w.navCandidateGathers += sample.navCandidateGathers;
    w.navCandidates += sample.navCandidates;
    w.animationSkipped += sample.animationSkipped;
    w.aimSkipped += sample.aimSkipped;
    w.senseMs += sample.senseMs;
    w.decisionMs += sample.decisionMs;
    w.decisionNavMs += sample.decisionNavMs;
    w.navigatorMs += sample.navigatorMs;
    w.pathMs += sample.pathMs;
    w.physicsMs += sample.physicsMs;
    w.physicsConfigMs += sample.physicsConfigMs;
    w.movePreMs += sample.movePreMs;
    w.collisionMs += sample.collisionMs;
    w.movePostMs += sample.movePostMs;
    w.facingMs += sample.facingMs;
    w.animationMs += sample.animationMs;
    w.aimMs += sample.aimMs;
    w.poseMs += sample.poseMs;
    w.combatMs += sample.combatMs;
    w.tailMs += sample.tailMs;
    w.totalMs += sample.totalMs;
    if (sample.totalMs > w.worstMs) {
        w.worstMs = sample.totalMs;
        w.worstActor = actor;
    }
}

NpcActorPhaseWindow npcActorPhaseWindowTake()
{
    NpcActorPhaseWindow out = gNpcActorPhaseWindow;
    gNpcActorPhaseWindow = NpcActorPhaseWindow{};
    return out;
}

// Provisional movement-metric calibration. MiMITA's default capsule is 3.6
// world units tall for a 1.8 m human, and the user-observed 10x10 authored
// block crosses in one second at the configured 20 unit/s ground speed. Both
// imply two world units per metre. Raw world-unit values stay in the emitted
// record so the scale can be corrected without losing the underlying data.
constexpr float kNpcMetersPerWorldUnit = 0.5f;
constexpr float kNpcLocalDwellRadiusMeters = 10.0f;

void npcBeginSimulationTick(std::uint32_t tick)
{
    gNpcCurrentSimTick = tick;
    gNpcPresentationBudgetEnabled = true;
    gNpcActorPhaseWindowEnabled = true;
    if (tick == gNpcAnimationBudgetTick)
        return;
    gNpcAnimationBudgetTick = tick;
    ++gNpcAnimationStridePhase;
    gNpcAnimationBudgetUsedMs = 0.0;
}

void npcExhaustPresentationBudget()
{
    if (gNpcPresentationBudgetEnabled)
        gNpcAnimationBudgetUsedMs = 1.0e9;
}

static void logModuleWeaponChoice(
    const Npc& npc, const mimita_npc_behavior::WeaponChoiceV1& choice,
    const std::string& selected)
{
    static std::unordered_map<std::uint64_t, std::uint32_t> sLogged;
    const std::uint64_t key =
        (static_cast<std::uint64_t>(choice.mode) << 32) | npc.id;
    auto it = sLogged.find(key);
    if (it != sLogged.end() && it->second == choice.outGeneration)
        return;
    sLogged[key] = choice.outGeneration;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.weapon-choice.module", std::to_string(npc.id),
        "module-owned weapon choice evaluated", 0,
        nlohmann::json{
            {"actor", npc.id},
            {"mode", choice.mode},
            {"keep", choice.outKeepCurrent},
            {"reason", choice.outReason},
            {"current", npc.body.equippedWeaponId},
            {"selected", selected},
            {"generation", choice.outGeneration}},
        __FILE__, __LINE__, __FUNCTION__);
}

float targetCanSeeNpc(const Npc& npc, const World& world)
{
    glm::vec3 fromTarget = npc.sensors.targetPos;
    fromTarget.z += 0.8f;
    glm::vec3 toNpc = npc.body.pos - fromTarget;
    float dist = glm::length(toNpc);
    if (dist < 0.5f) return 0.0f;
    toNpc /= dist;

    AABB rayBounds;
    rayBounds.min = glm::min(fromTarget, npc.body.pos);
    rayBounds.max = glm::max(fromTarget, npc.body.pos);
    static thread_local std::vector<int> candidates;
    candidates.clear();
        appendChunkTrianglesForAABB(world, rayBounds, 0.1f, candidates, "targetCanSeeNpc");

    for (int ti : candidates)
    {
        if (ti < 0 || ti >= (int)world.collision().collisionMesh.triangles.size()) continue;
        const CollisionTriangle& tri = world.collision().collisionMesh.triangles[ti];
        glm::vec3 e1 = tri.b - tri.a;
        glm::vec3 e2 = tri.c - tri.a;
        glm::vec3 pVec = glm::cross(toNpc, e2);
        float det = glm::dot(e1, pVec);
        if (std::fabs(det) < 0.0001f) continue;
        float invDet = 1.0f / det;
        glm::vec3 tVec = fromTarget - tri.a;
        float u = glm::dot(tVec, pVec) * invDet;
        if (u < 0.0f || u > 1.0f) continue;
        glm::vec3 qVec = glm::cross(tVec, e1);
        float v = glm::dot(toNpc, qVec) * invDet;
        if (v < 0.0f || u + v > 1.0f) continue;
        float t = glm::dot(e2, qVec) * invDet;
        if (t > 0.1f && t < dist - 0.5f)
            return 0.0f;
    }
    return 1.0f;
}

const NpcMovementPolicy* activeMovementPolicy(const Npc& npc)
{
    if (npc.actorPresetId.empty())
        return nullptr;
    const MatchRoleDefinition* preset =
        MatchRoleRegistry::instance().getActorPreset(npc.actorPresetId);
    if (!preset || !preset->movementPolicy.configured)
        return nullptr;
    return &preset->movementPolicy;
}

const NpcNavigationSettings* activeNavigationSettings(const Npc& npc)
{
    if (npc.actorPresetId.empty())
        return nullptr;
    const MatchRoleDefinition* preset =
        MatchRoleRegistry::instance().getActorPreset(npc.actorPresetId);
    if (!preset || !preset->navigationSettings.configured)
        return nullptr;
    return &preset->navigationSettings;
}

// The generic movement executor this actor's preset selected. Independent of
// whether the npc_behavior policy is configured, so a preset can pick an
// executor without opting into the full movement policy. Default: the shared
// Sandbox executor (also used by every actor with no preset).
NpcMovementExecutor activeMovementExecutor(const Npc& npc)
{
    if (npc.actorPresetId.empty())
        return NpcMovementExecutor::SandboxShared;
    const MatchRoleDefinition* preset =
        MatchRoleRegistry::instance().getActorPreset(npc.actorPresetId);
    if (!preset)
        return NpcMovementExecutor::SandboxShared;
    NpcMovementExecutor executor = NpcMovementExecutor::SandboxShared;
    npcMovementExecutorFromString(preset->movementPolicy.movementExecutor, executor);
    return executor;
}

bool shouldDash(Npc& npc, float d01, float distance, const WeaponDefinition* def, bool targetCanSeeMe)
{
    const auto& cfg = NpcDifficultyConfig::instance().settings();
    const auto& dash = npc.behavior.techniques.dash;
    if (!dash.enabled || npc.dashCooldown > 0.0f ||
        npc.optionalDashCooldown > 0.0f)
        return false;

    float healthFraction = npc.body.maxHp > 0
        ? (float)npc.body.currentHp / (float)npc.body.maxHp : 1.0f;
    float chanceScale = (npc.behavior.active && npc.behavior.dashChance >= 0.0f)
        ? npc.behavior.dashChance : dash.optionalChance;
    const float roll = random01(npc.rngState);

    mimita_npc_behavior::DashDecisionV1 request{};
    request.version = mimita_npc_behavior::ABI_VERSION;
    request.structSize = sizeof(request);
    request.actorId = npc.id;
    request.tick = static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
    request.difficulty01 = d01;
    request.distance = distance;
    request.healthFraction = healthFraction;
    request.chanceScale = chanceScale;
    request.roll = roll;
    if (npc.sensors.hasTarget)
        request.flags |= mimita_npc_behavior::DASH_HAS_TARGET;
    if (targetCanSeeMe)
        request.flags |= mimita_npc_behavior::DASH_TARGET_SEES_ME;
    if (npc.behavior.active && npc.behavior.objectiveRush)
        request.flags |= mimita_npc_behavior::DASH_OBJECTIVE_RUSH;
    if (npc.utilityContext.objectiveKnown)
        request.flags |= mimita_npc_behavior::DASH_OBJECTIVE_KNOWN;
    auto choose = [&](bool value) {
        if (value)
            npc.optionalDashCooldown = dash.optionalCooldownSeconds;
        return value;
    };
    if (ModuleHost::instance().npcDashDecision(&request))
        return choose(request.outDash != 0);

    // Module unavailable: retain the same single deterministic roll so the
    // ability is never blocked by reload. The thresholds are profile data.
    if (npc.behavior.active && npc.behavior.objectiveRush &&
        npc.utilityContext.objectiveKnown && !npc.sensors.hasTarget)
        return choose(roll < std::clamp(chanceScale, 0.0f, 1.0f));
    if (distance > dash.minDistanceM && d01 > 0.3f)
        return choose(roll < (dash.closeRangeChance * chanceScale));
    if (healthFraction < dash.lowHealthFraction && distance < dash.closeRangeM)
        return choose(roll < (dash.lowHealthChance * chanceScale));
    if (targetCanSeeMe && d01 > 0.2f)
        return choose(roll < ((dash.targetVisibleBase +
                               d01 * dash.targetVisibleScale) * chanceScale));
    return choose(roll < ((dash.defaultBase + d01 * dash.defaultScale) *
                          chanceScale));
}

namespace {

glm::vec3 rotatePlanar(glm::vec3 v, float radians)
{
    float c = std::cos(radians);
    float s = std::sin(radians);
    return {
        v.x * c - v.y * s,
        v.x * s + v.y * c,
        0.0f
    };
}

static float reactionDelayForDifficulty(float difficulty) {
    float d01 = std::clamp(difficulty / 10.0f, 0.0f, 1.0f);
    float baseMs = 1500.0f - d01 * 1500.0f;
    float jitterMs = 200.0f + (1.0f - d01) * 300.0f;
    float totalMs = baseMs + (float)(rand() % (int)(jitterMs + 1.0f));
    return totalMs / 1000.0f;
}

static glm::vec3 delayedTarget(const Npc& npc, const glm::vec3& currentPos,
                                const glm::vec3& currentVel, float delaySeconds,
                                int rememberedPathPoints,
                                glm::vec3* outVelocity = nullptr) {
    if (delaySeconds <= 0.001f || npc.posRingCount == 0) {
        if (outVelocity) *outVelocity = currentVel;
        return currentPos;
    }

    int tail = (npc.posRingHead - 1 + Npc::MAX_HISTORY_SAMPLES) % Npc::MAX_HISTORY_SAMPLES;
    float targetTime = npc.posRing[tail].time - delaySeconds;
    glm::vec3 bestPos = currentPos;
    glm::vec3 bestVel = currentVel;

    int count = std::clamp(rememberedPathPoints, 1, Npc::MAX_HISTORY_SAMPLES);
    count = std::min(npc.posRingCount, count);
    for (int j = 0; j < count; ++j) {
        int i = (tail - j + Npc::MAX_HISTORY_SAMPLES) % Npc::MAX_HISTORY_SAMPLES;
        const auto& s = npc.posRing[i];
        if (s.time >= targetTime) {
            bestPos = s.pos;
            bestVel = s.vel;
        } else {
            int nextIdx = (i + 1) % Npc::MAX_HISTORY_SAMPLES;
            if (j > 0 && nextIdx < Npc::MAX_HISTORY_SAMPLES) {
                float t = (targetTime - s.time) / (npc.posRing[nextIdx].time - s.time);
                t = std::clamp(t, 0.0f, 1.0f);
                bestPos = glm::mix(s.pos, npc.posRing[nextIdx].pos, t);
                bestVel = glm::mix(s.vel, npc.posRing[nextIdx].vel, t);
            }
            break;
        }
    }

    float predictTime = delaySeconds * (1.0f - std::clamp((npc.difficulty / 10.0f), 0.0f, 1.0f));
    if (outVelocity) *outVelocity = bestVel;
    return bestPos + bestVel * predictTime;
}

void senseWorld(Npc& npc, const World& world, const Player& player, float dt,
                const std::vector<AreaEffect>* hazards,
                const std::vector<AreaEffect>* projectileHazards)
{
    NpcSensorContext sensors;
    // The sensor clock is the fixed-tick time source for throttled diagnostics
    // and radar delay. It must advance every simulated tick.
    sensors.time = npc.sensors.time + dt;
    sensors.selfVel = npc.body.vel + npc.body.externalImpulse;
    sensors.touchFloor = npc.body.ground.hasWorldContact;

    // The authoritative server mirrors either a human player or an NPC into
    // `player`, so this one perception path supports both NPC-vs-player and
    // NPC-vs-NPC radar. A target switch must never inherit the old target's
    // trail or last-known position.
    if (npc.perceptionTargetId != npc.serverTargetId) {
        npc.perceptionTargetId = npc.serverTargetId;
        npc.posRingHead = 0;
        npc.posRingCount = 0;
        npc.targetMemory = MemoryRecord{};
        npc.belief = BeliefState{};
        npc.stateMachine.lastKnownTarget = npc.body.pos;
        npc.stateMachine.lastKnownAge = 0.0f;
        npc.cachedLoSBlocked = false;
        npc.losTickCounter = 0;
    }

    {
        int i = npc.posRingHead;
        npc.posRing[i] = {player.pos, player.vel, npc.sensors.time + dt};
        npc.posRingHead = (i + 1) % Npc::MAX_HISTORY_SAMPLES;
        if (npc.posRingCount < Npc::MAX_HISTORY_SAMPLES)
            npc.posRingCount++;
    }

    const auto& cfg = NpcDifficultyConfig::instance().settings();
    PerceptionTuning tuning;
    tuning.horizontalFovDegrees = cfg.perceptionFovDegrees;
    tuning.sightRangeMeters = cfg.perceptionSightRange;
    tuning.hearingRangeMeters = cfg.perceptionHearingRange;
    tuning.reactionDelayTicks = cfg.perceptionReactionTicks;
    tuning.memoryTicks = cfg.perceptionMemoryTicks;
    tuning.predictionSeconds = cfg.perceptionPredictionSeconds;
    if (npc.behavior.active && npc.behavior.predictionSeconds >= 0.0f)
        tuning.predictionSeconds = npc.behavior.predictionSeconds;
    tuning.predictionErrorMeters = cfg.perceptionPredictionErrorMeters;
    if (npc.behavior.active && npc.behavior.predictionErrorMeters >= 0.0f)
        tuning.predictionErrorMeters = npc.behavior.predictionErrorMeters;

    // Candidate is a live hostile actor. FOV/range/LOS are applied by the
    // perception module so acquisition can never skip those gates.
    const bool candidateValid = !player.dead && player.currentHp > 0;

    // The world-query mechanism stays in the host. The hot perception module
    // decides when to ask for the shared line-of-sight ray and how to gate the
    // result. The 5-tick cache cadence remains a host scheduling concern.
    setNpcWorldQueryWorld(&world);
    bool losBlocked = npc.cachedLoSBlocked;
    bool queryLineOfSight = false;
    glm::vec3 losFrom(0.0f);
    glm::vec3 losTo(0.0f);
    if (candidateValid) {
        static const int LOS_INTERVAL = 5;
        if (++npc.losTickCounter >= LOS_INTERVAL)
            npc.losTickCounter = 0;
        if (npc.losTickCounter == 0) {
            losFrom = npc.body.pos + NpcCombat::npcMuzzleOffset();
            losTo = player.pos + NpcCombat::npcMuzzleOffset();
            glm::vec3 losDir = losTo - losFrom;
            const float losDist = glm::length(losDir);
            losBlocked = false;
            queryLineOfSight = ModuleHost::instance().npcPerceptionLoaded();
            if (!queryLineOfSight && losDist > 0.5f) {
                losDir /= losDist;
                float hitDist = losDist;
                if (rayTraverseGridCells(world, losFrom, losDir, losDist,
                                         hitDist, nullptr))
                    losBlocked = hitDist > 0.1f && hitDist < losDist - 0.5f;
            }
            if (!losBlocked && hazards &&
                areaEffectSegmentBlocked(*hazards, AreaEffectKind::Smoke,
                                         losFrom, losTo)) {
                losBlocked = true;
                queryLineOfSight = false;
                if (((uint32_t)(npc.sensors.time * 60.0f) % 120u) == 0u) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "grenade.smoke.block", std::to_string(npc.id), "smoke_los",
                        (uint32_t)(npc.sensors.time * 60.0f),
                        nlohmann::json{{"actor", npc.id},
                                       {"target", npc.perceptionTargetId},
                                       {"smoke_volumes", hazards->size()}});
                }
            }
            if (!queryLineOfSight)
                npc.cachedLoSBlocked = losBlocked;
        }
    }

    const glm::vec3 facing = glm::length(npc.currentFacing) > 0.0001f
        ? npc.currentFacing : glm::vec3(1.0f, 0.0f, 0.0f);
    const NpcBehaviorTuning& behavior = npc.behavior;
    const bool radarMode = behavior.active &&
        (behavior.informationMode == "radar" ||
         behavior.informationMode == "perfect_radar");
    const bool perfectRadar = behavior.informationMode == "perfect_radar";
    const bool informationNone =
        behavior.active && behavior.informationMode == "none";

    PerceptionSnapshot snap;
    bool moduleOwnsMemory = false;
    bool modulePerceived = false;
    if (ModuleHost::instance().npcPerceptionLoaded()) {
        if (radarMode || informationNone) {
            modulePerceived = npcPerceptionPerceive(
                npc, player, facing, candidateValid, losBlocked,
                queryLineOfSight, losFrom, losTo, tuning, snap);
        } else {
            moduleOwnsMemory = npcPerceptionStep(
                npc, player, facing, candidateValid, losBlocked,
                queryLineOfSight, losFrom, losTo, dt, tuning,
                npc.targetMemory, snap, npc.belief);
            modulePerceived = moduleOwnsMemory;
        }
    }
    if (!modulePerceived) {
        if (queryLineOfSight) {
            glm::vec3 losDir = losTo - losFrom;
            const float losDist = glm::length(losDir);
            losBlocked = false;
            if (losDist > 0.5f) {
                losDir /= losDist;
                float hitDist = losDist;
                if (rayTraverseGridCells(world, losFrom, losDir, losDist,
                                         hitDist, nullptr))
                    losBlocked = hitDist > 0.1f && hitDist < losDist - 0.5f;
            }
            npc.cachedLoSBlocked = losBlocked;
        }
        snap = perceive(npc, candidateValid, player.pos, player.vel,
                        facing, losBlocked, tuning);
    } else if (queryLineOfSight && candidateValid) {
        npc.cachedLoSBlocked = !snap.hasLineOfSight;
    }
    // Ultra-elite reciprocal awareness: inside the awareness radius, if the ray
    // is clear, the NPC sees the player even if its facing cone would normally
    // say otherwise. LOS is still required; this never grants wall vision or
    // wall fire.
    if (behavior.active && behavior.symmetricAwareness &&
        behavior.awarenessRadiusMeters > 0.0f && candidateValid &&
        snap.hasLineOfSight) {
        const glm::vec2 delta(player.pos.x - npc.body.pos.x,
                              player.pos.y - npc.body.pos.y);
        const float radius = behavior.awarenessRadiusMeters;
        if (glm::dot(delta, delta) <= radius * radius) {
            snap.withinFov = true;
            snap.withinRange = true;
            snap.visible = true;
        }
    }
    npc.perception = snap;

    glm::vec3 knownPos = player.pos;
    glm::vec3 knownVel = player.vel;
    if (radarMode && candidateValid) {
        const float delaySeconds = perfectRadar
            ? 0.0f
            : (float)behavior.radarDelayTicks / 60.0f;
        knownPos = delayedTarget(npc, player.pos, player.vel, delaySeconds,
                                 behavior.rememberedPathPoints, &knownVel);
        if (behavior.radarErrorMeters > 0.0f)
            knownPos = predictTargetPosition(knownPos, glm::vec3(0.0f), 0.0f,
                                             behavior.radarErrorMeters, npc.id);
        snap.radarKnown = !snap.visible;
    }

    // Radar is knowledge, not vision. It can update pursuit memory, but
    // snap.visible remains false behind a wall so combat cannot shoot through
    // cover. `never` is cleared when the authoritative target becomes invalid.
    if (!moduleOwnsMemory) {
        if (snap.visible) {
            updateMemory(npc.targetMemory, snap, player.pos, player.vel, dt, tuning);
        } else if (radarMode && candidateValid) {
            PerceptionSnapshot radarSnapshot = snap;
            radarSnapshot.radarKnown = true;
            const int radarMemoryTicks = behavior.radarMemoryMode == "long"
                ? behavior.radarMemoryTicks : tuning.memoryTicks;
            PerceptionTuning radarTuning = tuning;
            radarTuning.memoryTicks = radarMemoryTicks;
            updateMemory(npc.targetMemory, radarSnapshot, knownPos, knownVel, dt, radarTuning);
        } else if (radarMode && behavior.radarMemoryMode == "never") {
            npc.targetMemory = MemoryRecord{};
        } else if (behavior.active && behavior.informationMode == "none") {
            npc.targetMemory = MemoryRecord{};
        } else {
            updateMemory(npc.targetMemory, snap, player.pos, player.vel, dt, tuning);
        }

        // Aim error grows with uncertainty: a remembered, unseen target is aimed
        // at less precisely than a currently visible one.
        const float errorMeters = tuning.predictionErrorMeters;
        npc.belief = buildBelief(snap, npc.targetMemory, /*targetActorId=*/0,
                                 errorMeters, tuning);
    }
    setNpcWorldQueryWorld(nullptr);

    npc.previousPosition = npc.body.pos;

    // Target acquisition now requires visibility (FOV + range + LOS + alive).
    sensors.hasTarget = npc.belief.hasVisibleTarget;
    if (sensors.hasTarget) {
        sensors.targetPos = player.pos;
        sensors.targetVel = player.vel;
        sensors.predictedTarget = npc.belief.aimPosition;
    } else if (npc.belief.hasTarget) {
        // Search phase: aim at the uncertain last-known position.
        sensors.targetPos = npc.belief.lastKnownPosition;
        sensors.targetVel = glm::vec3(0.0f);
        sensors.predictedTarget = npc.belief.aimPosition;
    } else {
        sensors.targetPos = player.pos;
        sensors.targetVel = player.vel;
        sensors.predictedTarget = player.pos;
    }
    sensors.toTarget = sensors.targetPos - npc.body.pos;
    sensors.targetDistance = glm::length(sensors.toTarget);

    // Keep the legacy lastKnown fields for the search state machine.
    if (snap.visible || (radarMode && candidateValid)) {
        npc.stateMachine.lastKnownTarget = player.pos;
        npc.stateMachine.lastKnownAge = 0.0f;
        npc.stateMachine.pursuitSearchActive = false;
        npc.stateMachine.pursuitSearchTimer = 0.0f;
    } else if (npc.belief.hasTarget) {
        npc.stateMachine.lastKnownAge = npc.targetMemory.ageSeconds;
    } else {
        npc.stateMachine.lastKnownAge += dt;
        npc.stateMachine.pursuitSearchActive = false;
        npc.stateMachine.pursuitSearchTimer = 0.0f;
    }

    npc.sensors = sensors;

    // Bounded sense evidence (once per second per actor) so target/LOS failures
    // can be distinguished from weapon or cooldown failures.
    {
        const uint32_t senseTick = (uint32_t)(npc.sensors.time * 60.0f);
        if (((senseTick + npc.id) % 60u) == 0u) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.target-sense", std::to_string(npc.id),
                npc.sensors.hasTarget ? "visible" : "no_visible_target",
                senseTick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"server_target_id", npc.serverTargetId},
                    {"candidate_valid", !player.dead && player.currentHp > 0},
                    {"target_visible", npc.sensors.hasTarget},
                    {"has_line_of_sight", !npc.cachedLoSBlocked},
                    {"cached_los_blocked", npc.cachedLoSBlocked},
                    {"target_distance", npc.sensors.targetDistance},
                    {"belief_has_target", npc.belief.hasTarget},
                    {"equipped", npc.body.equippedWeaponId},
                    {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // ── Utility context + goal selection ───────────────────────────
    // Objective fields are filled by objective-aware callers (TeamBrain in a
    // later checkpoint); until then they stay false and only the combat/
    // survival goals are competitive.
    UtilityContext uctx = npc.utilityContext;
    uctx.hasVisibleTarget = npc.belief.hasVisibleTarget;
    uctx.hasKnownTarget = npc.belief.hasTarget;
    const auto& downTuning = npc.behavior.techniques.downDash;
    const float targetHeight = npc.body.pos.z - npc.sensors.targetPos.z;
    uctx.downDashOpportunity = downTuning.enabled && npc.sensors.hasTarget &&
        !npc.sensors.touchFloor && npc.downDashCooldown <= 0.0f &&
        targetHeight > downTuning.minTargetHeightM;
    uctx.downDashChance = downTuning.chance;
    uctx.targetDistance = sensors.targetDistance;
    if (uctx.payloadObjective)
        uctx.targetCartDistance = glm::length(glm::vec2(
            npc.sensors.targetPos.x - uctx.payloadCartPos.x,
            npc.sensors.targetPos.y - uctx.payloadCartPos.y));
    // Payload combat is local to the cart: same floor, inside the cart leash,
    // and a legal line of sight. Visible, remembered, and focus targets all use
    // this gate. The numbers reuse the resolved navigation tuning so the first
    // slice adds no hidden literal and no second tuning surface.
    const auto& payloadCapsule = npc.body.getCapsule();
    const float payloadHeight =
        glm::length(payloadCapsule.b - payloadCapsule.a) +
        2.0f * payloadCapsule.r;
    const float payloadFeetZ = npc.body.pos.z - payloadHeight * 0.5f;
    const float payloadCartZ = uctx.payloadCartPos.z;
    const float payloadBand =
        npc.behavior.techniques.navigation.goalArrivalVerticalM;
    const bool payloadSelfOnLevel =
        std::fabs(payloadFeetZ - payloadCartZ) <= payloadBand;
    const float payloadTargetFeetZ =
        npc.sensors.targetPos.z - payloadHeight * 0.5f;
    const bool payloadTargetOnLevel =
        std::fabs(payloadTargetFeetZ - payloadCartZ) <= payloadBand;
    const float payloadLeash =
        npc.behavior.techniques.navigation.verticalStepSearchRadiusM;
    const bool payloadTargetInLeash = uctx.targetCartDistance <= payloadLeash;
    const bool payloadHasLos = npc.sensors.hasTarget && !npc.cachedLoSBlocked;
    const bool payloadEngageAllowed = uctx.payloadObjective && payloadHasLos &&
        payloadSelfOnLevel && payloadTargetOnLevel && payloadTargetInLeash;
    const bool payloadReturning = uctx.payloadObjective && !payloadSelfOnLevel;
    uctx.targetConfidence = npc.belief.confidence;
    uctx.loSBlocked = !npc.perception.hasLineOfSight && npc.perception.candidateValid;
    uctx.healthFraction = npc.body.maxHp > 0
        ? (float)npc.body.currentHp / (float)npc.body.maxHp : 1.0f;
    {
        const auto& rt = npc.body.weaponRuntimeState().runtimes.find(npc.body.equippedWeaponId);
        uctx.weaponReady = rt == npc.body.weaponRuntimeState().runtimes.end()
            || (!rt->second.isReloading && rt->second.currentAmmo > 0);
    }
    // Grenade hazard context (fire/frag/darkbang). Smoke is handled by the LOS
    // blocker above. The snapshot is server-owned and shared by all NPCs.
    uctx.hazardActive = false;
    uctx.lookAwayKnown = false;
    auto considerHazard = [&](const AreaEffect& effect) {
        if (effect.kind != AreaEffectKind::Fire &&
            effect.kind != AreaEffectKind::DarkBang &&
            effect.kind != AreaEffectKind::Danger)
            return;
        const float dist = glm::length(npc.body.pos - effect.position);
        const float reactRadius = effect.radius + 1.5f;
        if (effect.kind == AreaEffectKind::DarkBang &&
            dist <= effect.radius + 8.0f) {
            uctx.lookAwayKnown = true;
            uctx.lookAwayFrom = effect.position;
        }
        if (dist <= reactRadius) {
            uctx.hazardActive = true;
            uctx.hazardPos = effect.position;
            uctx.hazardRadius = effect.radius;
            uctx.hazardKind = (int)effect.kind;
        }
    };
    if (hazards) for (const AreaEffect& e : *hazards) considerHazard(e);
    if (projectileHazards)
        for (const AreaEffect& e : *projectileHazards) considerHazard(e);
    if (uctx.hazardActive &&
        ((uint32_t)(npc.sensors.time * 60.0f) % 120u) == 0u) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.hazard-avoid", std::to_string(npc.id), "grenade_hazard",
            (uint32_t)(npc.sensors.time * 60.0f),
            nlohmann::json{{"actor", npc.id},
                           {"hazard_kind", uctx.hazardKind},
                           {"distance_m", glm::length(npc.body.pos - uctx.hazardPos)},
                           {"radius_m", uctx.hazardRadius},
                           {"action", "flee"}});
    }
    npc.utilityContext = uctx;
    selectUtilityGoal(npc.utilityContext, npc.utility, dt, 0.6f, 0.08f,
                      npc.id, static_cast<std::uint32_t>(npc.sensors.time * 60.0f));
    // Payload combat cannot pull the body off the cart. If the actor is off the
    // cart level or the target is not local/reachable, keep the objective goal
    // and let the navigator/route spine move the body. Hazard/survival goals
    // still win above this rule.
    if (uctx.payloadObjective && (payloadReturning || !payloadEngageAllowed)) {
        const UtilityGoalKind holdGoal =
            uctx.onDefense ? UtilityGoalKind::DefendSite
                           : UtilityGoalKind::MoveToObjective;
        if (npc.utility.currentGoal == UtilityGoalKind::KillTarget ||
            npc.utility.currentGoal == UtilityGoalKind::FocusTarget ||
            npc.utility.currentGoal == UtilityGoalKind::HuntArea) {
            npc.utility.currentGoal = holdGoal;
            npc.utility.currentScore =
                scoreUtilityGoal(holdGoal, npc.utilityContext);
            npc.utility.currentAction =
                actionForGoal(holdGoal, npc.utilityContext);
            npc.utility.goalTimer = 0.0f;
        }
    }
    // FCS Terrorists keep their round's site as the movement goal until they
    // arrive. A visible enemy may still be fought by the combat path, but its
    // utility score must not redirect travel away from the plant. Preserve the
    // designated bomb recoverer, hazard avoidance, and planting interaction.
    const glm::vec2 toObjective(
        npc.utilityContext.objectivePos.x - npc.body.pos.x,
        npc.utilityContext.objectivePos.y - npc.body.pos.y);
    // Payload attackers are the offense team (team 0 in config/gamemodes/
    // payload.json), while FCS terrorists are team 1. Without this the payload
    // attackers had no hard travel lock to the cart and could be pulled away by
    // combat utility scores, so they did not arrive or clear the box as a unit.
    const bool payloadAttacker = npc.utilityContext.payloadObjective &&
        npc.body.matchTeam == 0;
    // In payload, team 1 is the defender, not an FCS terrorist. The hard
    // MoveToObjective lock must not override the payload DefendSite goal.
    const bool objectiveRushTeam = npc.utilityContext.payloadObjective
        ? payloadAttacker
        : (npc.body.matchTeam == 1);
    const bool terroristObjectiveRush = npc.behavior.active &&
        npc.behavior.objectiveRush && objectiveRushTeam &&
        npc.utilityContext.objectiveKnown && !npc.utilityContext.planted &&
        !npc.utilityContext.isRecoverer && !npc.utilityContext.canPlant &&
        !npc.utilityContext.hazardActive && glm::length(toObjective) > 4.0f;
    if (terroristObjectiveRush &&
        npc.utility.currentGoal != UtilityGoalKind::MoveToObjective) {
        npc.utility.currentGoal = UtilityGoalKind::MoveToObjective;
        npc.utility.currentScore = scoreUtilityGoal(
            UtilityGoalKind::MoveToObjective, npc.utilityContext);
        npc.utility.currentAction = actionForGoal(
            UtilityGoalKind::MoveToObjective, npc.utilityContext);
        npc.utility.goalTimer = 0.0f;
    }
    // Payload defenders hold their derived guard anchor (or cart contest ring).
    // Without this the MoveToObjective tie wins and they walk past their guard
    // position. A real combat target still releases the hold.
    const bool payloadDefenderGuard =
        npc.utilityContext.payloadObjective &&
        npc.utilityContext.onDefense &&
        npc.utilityContext.travelSlotKnown &&
        !npc.sensors.hasTarget;
    if (payloadDefenderGuard &&
        npc.utility.currentGoal != UtilityGoalKind::DefendSite) {
        npc.utility.currentGoal = UtilityGoalKind::DefendSite;
        npc.utility.currentScore = scoreUtilityGoal(
            UtilityGoalKind::DefendSite, npc.utilityContext);
        npc.utility.currentAction = actionForGoal(
            UtilityGoalKind::DefendSite, npc.utilityContext);
        npc.utility.goalTimer = 0.0f;
    }
    // Objective interaction lock. A carrier already inside a site and the
    // designated CT defuser must not let a visible enemy or another utility
    // score divert them before the interaction completes. Hazard avoidance
    // still wins. This is plant/defuse priority, not a new combat path.
    UtilityGoalKind lockedObjectiveGoal = UtilityGoalKind::None;
    if (!npc.utilityContext.hazardActive) {
        if (npc.body.matchTeam == 1 && npc.utilityContext.canPlant)
            lockedObjectiveGoal = UtilityGoalKind::PlantObjective;
        else if (npc.body.matchTeam == 0 && npc.utilityContext.planted &&
                 npc.utilityContext.isDefuserId)
            lockedObjectiveGoal = UtilityGoalKind::DefuseObjective;
    }
    if (lockedObjectiveGoal != UtilityGoalKind::None &&
        npc.utility.currentGoal != lockedObjectiveGoal) {
        npc.utility.currentGoal = lockedObjectiveGoal;
        npc.utility.currentScore = scoreUtilityGoal(
            lockedObjectiveGoal, npc.utilityContext);
        npc.utility.currentAction = actionForGoal(
            lockedObjectiveGoal, npc.utilityContext);
        npc.utility.goalTimer = 0.0f;
    }
    const UtilityActionKind utilityAction = actionForGoal(
        npc.utility.currentGoal, npc.utilityContext);
    const int utilityGoal = static_cast<int>(npc.utility.currentGoal);
    const int utilityActionValue = static_cast<int>(utilityAction);
    if (!npc.hasLoggedUtilityDecision ||
        npc.lastLoggedUtilityGoal != utilityGoal ||
        npc.lastLoggedUtilityAction != utilityActionValue) {
        npc.hasLoggedUtilityDecision = true;
        npc.lastLoggedUtilityGoal = utilityGoal;
        npc.lastLoggedUtilityAction = utilityActionValue;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.utility-decision", std::to_string(npc.id), "decision_changed",
            (uint32_t)(npc.sensors.time * 60.0f),
            nlohmann::json{
                {"actor", npc.id}, {"team", npc.body.matchTeam},
                {"goal", utilityGoalName(npc.utility.currentGoal)},
                {"action", utilityActionName(utilityAction)},
                {"profile", npc.behaviorProfileId},
                {"skill_tier", npc.behavior.skillTier},
                {"target_id", npc.serverTargetId},
                {"target_visible", npc.belief.hasVisibleTarget},
                {"target_remembered", npc.belief.hasTarget && !npc.belief.hasVisibleTarget},
                {"objective_known", npc.utilityContext.objectiveKnown},
                {"at_objective", npc.utilityContext.atObjective},
                {"payload_engage_allowed", payloadEngageAllowed},
                {"payload_returning", payloadReturning},
                {"payload_level_delta_m", payloadFeetZ - payloadCartZ},
                {"can_plant", npc.utilityContext.canPlant},
                {"can_defuse", npc.utilityContext.canDefuse},
                {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (uctx.payloadObjective && npc.sensors.hasTarget && !payloadEngageAllowed) {
        static std::unordered_map<uint32_t, uint32_t> lastDeniedTick;
        if (lastDeniedTick.size() > 256)
            lastDeniedTick.clear();
        const uint32_t deniedTick =
            static_cast<uint32_t>(npc.sensors.time * 60.0f);
        uint32_t& lastDenied = lastDeniedTick[npc.id];
        if (lastDenied == 0 || deniedTick >= lastDenied + 60u) {
            lastDenied = deniedTick;
            const char* reason =
                (!payloadSelfOnLevel || !payloadTargetOnLevel) ? "off_level"
                : !payloadTargetInLeash ? "out_of_leash"
                                        : "no_los";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "payload.npc-engage-denied", std::to_string(npc.id), reason,
                deniedTick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"target_id", npc.serverTargetId},
                    {"reason", reason},
                    {"self_level_delta_m", payloadFeetZ - payloadCartZ},
                    {"target_level_delta_m", payloadTargetFeetZ - payloadCartZ},
                    {"target_cart_distance_m", uctx.targetCartDistance},
                    {"engage_leash_m", payloadLeash},
                    {"level_band_m", payloadBand},
                    {"has_los", payloadHasLos},
                    {"position", {npc.body.pos.x, npc.body.pos.y,
                                  npc.body.pos.z}}});
        }
    }

    const bool pursuitRemembered = npc.belief.hasTarget && !npc.belief.hasVisibleTarget;
    if (!npc.hasLoggedPursuitState ||
        npc.lastLoggedPursuitTarget != npc.serverTargetId ||
        npc.lastLoggedPursuitVisible != npc.belief.hasVisibleTarget ||
        npc.lastLoggedPursuitRemembered != pursuitRemembered) {
        npc.hasLoggedPursuitState = true;
        npc.lastLoggedPursuitTarget = npc.serverTargetId;
        npc.lastLoggedPursuitVisible = npc.belief.hasVisibleTarget;
        npc.lastLoggedPursuitRemembered = pursuitRemembered;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.pursuit-state", std::to_string(npc.id), "belief_changed",
            (uint32_t)(npc.sensors.time * 60.0f),
            nlohmann::json{
                {"actor", npc.id}, {"team", npc.body.matchTeam},
                {"target_id", npc.serverTargetId},
                {"visible", npc.belief.hasVisibleTarget},
                {"remembered", pursuitRemembered},
                {"has_target", npc.belief.hasTarget},
                {"confidence", npc.belief.confidence},
                {"memory_age_seconds", npc.targetMemory.ageSeconds},
                {"last_known_position", {npc.belief.lastKnownPosition.x,
                                           npc.belief.lastKnownPosition.y,
                                           npc.belief.lastKnownPosition.z}},
                {"state", npcStateName(npc.stateMachine.currentState)}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (sensors.hasTarget && npc.lastTargetLogDistance < 0.0f)
    {
        Debug::log(Debug::Category::General,
                   "[NPC] id=%u target acquired difficulty=%.1f distance=%.2f\n",
                   npc.id, npc.difficulty, sensors.targetDistance);
    }
    if (!sensors.hasTarget && npc.lastTargetLogDistance >= 0.0f)
    {
        Debug::log(Debug::Category::General,
                   "[NPC] id=%u target lost difficulty=%.1f\n",
                   npc.id);
    }
    npc.lastTargetLogDistance = sensors.hasTarget ? sensors.targetDistance : -1.0f;
}

void logStateChange(const Npc& npc, NpcState oldState, NpcState newState)
{
    if (oldState == newState)
        return;
    Debug::log(
        Debug::Category::General,
        "[NPC] id=%u difficulty=%.1f %s -> %s target=%d dist=%.2f\n",
        npc.id,
        npc.difficulty,
        npcStateName(oldState).c_str(),
        npcStateName(newState).c_str(),
        (int)npc.sensors.hasTarget,
        npc.sensors.targetDistance
    );
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.state-changed", std::to_string(npc.id), "state_changed",
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"preset", npc.actorPresetId},
            {"state", npcStateName(newState)},
            {"previous_state", npcStateName(oldState)},
            {"target_id", npc.serverTargetId},
            {"target_visible", npc.sensors.hasTarget},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Translate the current brain state into an abstract navigation goal.
// Combat decisions stay here; navigation only sees positions and distances.
// The utility goal (when it covers the situation) takes precedence; otherwise
// the legacy state mapping is used so the state machine remains the executor.
NpcGoal makeNavGoal(const Npc& npc)
{
    NpcGoal goal;
    // Payload home target: the cart's current position (or the route-spine
    // waypoint supplied by the objective owner while off-level). Combat goals
    // keep the same movement target; aim/fire is a separate decision. Hazard
    // and survival goals still use their own movement.
    if (npc.utilityContext.payloadObjective &&
        npc.utilityContext.objectiveKnown &&
        npc.utility.currentGoal != UtilityGoalKind::Survive &&
        npc.utility.currentGoal != UtilityGoalKind::TakeCover) {
        goal.kind = NpcGoalKind::ReachPosition;
        goal.targetPos = npc.utilityContext.travelSlotKnown
            ? npc.utilityContext.travelSlot
            : npc.utilityContext.payloadCartPos;
        goal.tolerance = std::numeric_limits<float>::epsilon();
        return goal;
    }
    switch (npc.utility.currentGoal) {
        case UtilityGoalKind::KillTarget:
            if (npc.sensors.hasTarget) {
                const glm::vec3& approach = npc.utilityContext.squadApproachDir;
                if (npc.utilityContext.squadApproachKnown &&
                    glm::length(approach) > 0.001f) {
                    float hold =
                        (npc.behavior.active && npc.behavior.preferredRange > 0.0f)
                            ? npc.behavior.preferredRange
                            : std::clamp(weaponEffectiveRange(npc) * 0.6f, 5.0f, 25.0f);
                    if (npc.behavior.active &&
                        npc.behavior.approachDistanceMeters > 0.0f)
                        hold = npc.behavior.approachDistanceMeters;
                    hold = std::max(hold, 3.0f);
                    goal.kind = NpcGoalKind::ReachPosition;
                    goal.targetPos = npc.sensors.targetPos + approach * hold;
                    goal.tolerance = 2.0f;
                    return goal;
                }
                goal.kind = NpcGoalKind::FollowActor;
                return goal;
            }
            break;
        case UtilityGoalKind::Survive:
        case UtilityGoalKind::TakeCover:
            if (npc.utilityContext.hazardActive) {
                glm::vec3 away = npc.body.pos - npc.utilityContext.hazardPos;
                away.z = 0.0f;
                if (glm::length(away) < 0.01f)
                    away = glm::vec3(1.0f, 0.0f, 0.0f);
                away = glm::normalize(away);
                goal.kind = NpcGoalKind::ReachPosition;
                goal.targetPos = npc.utilityContext.hazardPos +
                    away * (npc.utilityContext.hazardRadius + 3.0f);
                goal.tolerance = 1.5f;
                return goal;
            }
            if (npc.sensors.hasTarget) {
                goal.kind = NpcGoalKind::FleeActor;
                goal.desiredDistance = 8.0f;
                return goal;
            }
            break;
        case UtilityGoalKind::MoveToObjective:
        case UtilityGoalKind::RetakeSite:
        case UtilityGoalKind::RotateToSite:
        case UtilityGoalKind::DefendSite:
            // DefendSite previously had no mapping and fell through to the
            // state machine (Patrol), so defenders ignored their objective.
            if (glm::length(npc.utilityContext.objectivePos) > 0.001f) {
                // A designated bomb recoverer must enter the pickup radius, not
                // stop at the generic 4 m objective hold distance.
                if (npc.utilityContext.isRecoverer) {
                    goal.kind = NpcGoalKind::ReachPosition;
                    goal.targetPos = npc.utilityContext.objectivePos;
                    goal.tolerance = 0.5f;
                    return goal;
                }
                const glm::vec3 travelTarget = npc.utilityContext.travelSlotKnown
                    ? npc.utilityContext.travelSlot
                    : npc.utilityContext.objectivePos;
                // Payload arrival is 3D: an actor directly below the cart is not
                // at its travel slot and must keep climbing.
                const float distToObjective = npc.utilityContext.payloadObjective
                    ? glm::length(travelTarget - npc.body.pos)
                    : glm::length(glm::vec2(
                          travelTarget.x - npc.body.pos.x,
                          travelTarget.y - npc.body.pos.y));
                // Hold at the objective instead of running through it: return a
                // zero-length goal so the actor stops within its tolerance.
                const float stopDistance = npc.utilityContext.payloadObjective
                    ? 0.75f : 4.0f;
                if (distToObjective <= stopDistance) {
                    goal.kind = NpcGoalKind::ReachPosition;
                    goal.targetPos = npc.body.pos;
                    goal.tolerance = 1.5f;
                    return goal;
                }
                goal.kind = NpcGoalKind::ReachPosition;
                goal.targetPos = travelTarget;
                goal.tolerance = npc.utilityContext.payloadObjective ? 0.5f :
                    (npc.utility.currentGoal == UtilityGoalKind::DefendSite)
                    ? 2.5f : 1.2f;
                return goal;
            }
            break;
        case UtilityGoalKind::PlantObjective:
        case UtilityGoalKind::DefuseObjective:
            if (glm::length(npc.utilityContext.objectivePos) > 0.001f) {
                goal.kind = NpcGoalKind::ReachPosition;
                goal.targetPos = npc.utilityContext.objectivePos;
                goal.tolerance = 1.0f;
                return goal;
            }
            break;
        case UtilityGoalKind::HuntArea:
            if (npc.utilityContext.enemyAreaKnown &&
                glm::length(npc.utilityContext.enemyAreaPos) > 0.001f) {
                goal.kind = NpcGoalKind::ReachPosition;
                goal.targetPos = npc.utilityContext.enemyAreaPos;
                goal.tolerance = 4.0f;   // area, not an exact spot
                return goal;
            }
            break;
        case UtilityGoalKind::FocusTarget: {
            // Group focus: move to this actor's distributed slot around the
            // shared focus so the squad swarms instead of stacking. The slot is
            // a travel target, never an aim permission (combat still needs LOS).
            const glm::vec3 sliceTarget =
                (npc.utilityContext.squadSlotKnown &&
                 glm::length(npc.utilityContext.squadSlot) > 0.001f)
                    ? npc.utilityContext.squadSlot
                    : npc.utilityContext.focusPos;
            if (glm::length(sliceTarget) > 0.001f) {
                const float dx = sliceTarget.x - npc.body.pos.x;
                const float dy = sliceTarget.y - npc.body.pos.y;
                if (std::sqrt(dx * dx + dy * dy) <= 2.0f) {
                    goal.kind = NpcGoalKind::ReachPosition;
                    goal.targetPos = npc.body.pos;
                    goal.tolerance = 1.5f;
                    return goal;
                }
                goal.kind = NpcGoalKind::ReachPosition;
                goal.targetPos = sliceTarget;
                goal.tolerance = 2.0f;
                return goal;
            }
            break;
        }
        default:
            break;
    }

    if (!npc.sensors.hasTarget) {
        if (npc.stateMachine.currentState == NpcState::Chase) {
            goal.kind = NpcGoalKind::ReachPosition;
            // Perception memory is the canonical visual last-known position.
            // Do not let a later hearing report redirect a continuing pursuit.
            goal.targetPos = npc.targetMemory.hasMemory
                ? npc.targetMemory.lastKnownPosition
                : npc.stateMachine.lastKnownTarget;
        } else if (npc.stateMachine.currentState == NpcState::Patrol) {
            // Persist a far travel target along the committed forward direction.
            // The navigator resolves and holds the actual point; here we only
            // supply a heading hint (1 m ahead), so the goal no longer moves with
            // the body every tick and the route stays valid.
            const glm::vec3 dir = npc.navigator.commitmentActive &&
                    glm::length(glm::vec3(npc.navigator.committedDirection.x,
                                          npc.navigator.committedDirection.y, 0.0f)) > 0.001f
                ? glm::normalize(glm::vec3(npc.navigator.committedDirection.x,
                                           npc.navigator.committedDirection.y, 0.0f))
                : (glm::length(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f)) > 0.001f
                    ? glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f))
                    : glm::vec3(1.0f, 0.0f, 0.0f));
            goal.kind = NpcGoalKind::Explore;
            goal.targetPos = npc.body.pos + dir * 1.0f;
            goal.tolerance = 1.5f;
        } else if (npc.stateMachine.currentState == NpcState::RandomWalk) {
            goal.kind = NpcGoalKind::ReachPosition;
            goal.targetPos = npc.stateMachine.wanderTarget;
        }
        return goal;
    }

    switch (npc.stateMachine.currentState) {
        case NpcState::Chase:
        case NpcState::Advance:
            goal.kind = NpcGoalKind::FollowActor;
            break;
        case NpcState::Circle:
        case NpcState::Strafe:
        case NpcState::HoldPosition:
        case NpcState::Peek:
        case NpcState::Aim:
            goal.kind = NpcGoalKind::MaintainDistance;
            goal.desiredDistance =
                (npc.behavior.active && npc.behavior.preferredRange > 0.0f)
                    ? npc.behavior.preferredRange
                    : std::clamp(weaponEffectiveRange(npc) * 0.6f, 5.0f, 25.0f);
            break;
        case NpcState::Retreat:
        case NpcState::Recover:
            goal.kind = NpcGoalKind::FleeActor;
            goal.desiredDistance = 8.0f;
            break;
        default:
            goal.kind = NpcGoalKind::FollowActor;
            break;
    }
    return goal;
}

// Build the read-only actor boundary for the shared brain. These copies are
// the only place the NPC execution body enters the decision boundary.
ActorView npcActorView(const Npc& npc)
{
    ActorView view;
    view.id = npc.id;
    view.team = npc.body.matchTeam;
    view.pos = npc.body.pos;
    view.vel = npc.body.vel;
    view.facing = npc.currentFacing;
    view.hp = npc.body.currentHp;
    view.maxHp = npc.body.maxHp;
    view.dead = npc.body.dead;
    view.grounded = npc.sensors.touchFloor;
    view.weaponId = npc.body.equippedWeaponId;
    return view;
}

Perception npcPerception(const Npc& npc)
{
    Perception perception;
    perception.hasTarget = npc.sensors.hasTarget;
    perception.hasVisibleTarget =
        npc.sensors.hasTarget && !npc.cachedLoSBlocked;
    perception.hasRememberedTarget =
        npc.targetMemory.hasMemory && !perception.hasVisibleTarget;
    perception.targetActorId = npc.perceptionTargetId != 0
        ? npc.perceptionTargetId : npc.serverTargetId;
    perception.targetPos = npc.sensors.targetPos;
    perception.targetVel = npc.sensors.targetVel;
    perception.targetDistance = npc.sensors.targetDistance;
    perception.losBlocked = npc.cachedLoSBlocked;
    perception.time = npc.sensors.time;
    return perception;
}

Objective npcObjective(const Npc& npc)
{
    Objective objective;
    const UtilityContext& u = npc.utilityContext;
    objective.valid = u.objectiveKnown;
    objective.kind = static_cast<std::uint32_t>(npc.utility.currentGoal);
    objective.position = u.objectivePos;
    objective.atObjective = u.atObjective;
    objective.canPlant = u.canPlant;
    objective.canDefuse = u.canDefuse;
    objective.onDefense = u.onDefense;
    objective.timeRemaining = u.timeRemaining;
    objective.enemyCount = u.enemyCount;
    objective.teamAlive = u.teamAlive;
    return objective;
}

// World queries are not consumed by the intent slice yet; the tactical slice
// will bind navmesh/LoS here. Keeping the bridge explicit avoids faking a
// second world owner in the brain.
struct NpcWorldQueryBridge final : WorldQuery {};

InputState buildInputState(Npc& npc, glm::vec3 moveDir, bool jump, bool dash,
                           bool attack, bool downDash, float dt)
{
    // The tactical pipeline publishes its wish; the brain owns the intent and
    // facing boundary. Execution still goes through the shared adapter.
    npc.wishMoveDir = moveDir;
    npc.wishJump = jump;
    npc.wishDash = dash;
    npc.wishAttack = attack;
    npc.wishDownDash = downDash;
    npc.baseTurnSpeedDegPerSec = npc.tuning.turnSpeed;
    npc.behaviorTurnSpeedDegPerSec =
        (npc.behavior.active && npc.behavior.turnSpeedDegPerSec > 0.0f)
            ? npc.behavior.turnSpeedDegPerSec : 0.0f;

    const ActorView self = npcActorView(npc);
    const Perception perception = npcPerception(npc);
    const Objective objective = npcObjective(npc);
    NpcWorldQueryBridge worldQuery;
    const ActorIntent intent =
        NpcBrain::decide(npc, self, perception, objective, worldQuery, dt);

    InputState input = ActorIntentAdapter::toInputState(
        intent, glm::length(moveDir) > 0.001f, npc.currentFacing);
    input.downDashPressed = downDash;

    // The rendered model yaw follows the smoothly-turned facing (this is the
    // ONLY place body.yaw updates — no snapping on fire).
    npc.body.yaw = glm::degrees(std::atan2(npc.currentFacing.y, npc.currentFacing.x));
    glm::vec3 lookForward = npc.currentFacing;
    if (intent.targetActorId != 0) {
        const glm::vec3 eye = npc.body.pos + glm::vec3(0.0f, 0.0f, 0.8f);
        const glm::vec3 toAim = intent.aimPoint - eye;
        const float horizontal = glm::length(glm::vec2(toAim.x, toAim.y));
        if (horizontal > 0.05f) {
            const float yawRad = std::atan2(npc.currentFacing.y,
                                            npc.currentFacing.x);
            const float pitchRad = std::atan2(toAim.z, horizontal);
            lookForward = glm::normalize(glm::vec3(
                std::cos(pitchRad) * std::cos(yawRad),
                std::cos(pitchRad) * std::sin(yawRad),
                std::sin(pitchRad)));
        }
    }
    input.camForward = lookForward;
    return input;
}

} // anonymous namespace

void NpcSystem::notifyCombatSound(glm::vec3 position, float intensity)
{
    int i = heardSoundHead;
    heardSounds[i] = {position, currentTime, intensity};
    heardSoundHead = (i + 1) % MAX_HEARD_SOUNDS;
    if (heardSoundCount < MAX_HEARD_SOUNDS)
        heardSoundCount++;
}

bool NpcSystem::recentCombatSoundNear(glm::vec3 pos, float maxAge, float maxDist, glm::vec3& outSource) const
{
    int count = std::min(heardSoundCount, MAX_HEARD_SOUNDS);
    int tail = (heardSoundHead - 1 + MAX_HEARD_SOUNDS) % MAX_HEARD_SOUNDS;
    for (int j = 0; j < count; ++j)
    {
        int i = (tail - j + MAX_HEARD_SOUNDS) % MAX_HEARD_SOUNDS;
        const auto& s = heardSounds[i];
        if (currentTime - s.time > maxAge)
            continue;
        float d = glm::length(s.position - pos);
        if (d < maxDist)
        {
            outSource = s.position;
            return true;
        }
    }
    return false;
}

bool NpcSystem::isNpcNear(glm::vec3 pos, float radius, uint32_t excludeId) const
{
    for (const Npc& n : npcs)
    {
        if (n.id == excludeId) continue;
        if (glm::length(n.body.pos - pos) < radius)
            return true;
    }
    return false;
}

float NpcSystem::nearestOtherNpc(glm::vec3 pos, uint32_t excludeId, glm::vec3& outPos) const
{
    float bestDist = 1e9f;
    for (const Npc& n : npcs)
    {
        if (n.id == excludeId) continue;
        float d = glm::length(n.body.pos - pos);
        if (d < bestDist)
        {
            bestDist = d;
            outPos = n.body.pos;
        }
    }
    return bestDist;
}

int NpcSystem::npcCountNear(glm::vec3 pos, float radius) const
{
    int count = 0;
    for (const Npc& n : npcs)
    {
        if (glm::length(n.body.pos - pos) < radius)
            count++;
    }
    return count;
}

void NpcSystem::recordPlayerInput(const InputFrame& frame, float time)
{
    PlayerMovementEvent evt;
    evt.time = time;
    evt.moveDir = {frame.moveX, frame.moveY};
    evt.jumped = frame.jumpPressed;
    evt.dashed = frame.dashPressed;
    evt.downDashed = frame.downDashPressed;
    evt.froze = frame.freezePressed;

    int i = playerHistoryHead;
    playerHistory[i] = evt;
    playerHistoryHead = (i + 1) % MAX_PLAYER_HISTORY;
    if (playerHistoryCount < MAX_PLAYER_HISTORY)
        playerHistoryCount++;
}

const PlayerMovementEvent* NpcSystem::findPlayerEvent(float targetTime) const
{
    if (playerHistoryCount == 0) return nullptr;

    int bestIdx = -1;
    float bestDist = 1e10f;

    int count = std::min(playerHistoryCount, MAX_PLAYER_HISTORY);
    int tail = (playerHistoryHead - 1 + MAX_PLAYER_HISTORY) % MAX_PLAYER_HISTORY;

    for (int j = 0; j < count; ++j)
    {
        int i = (tail - j + MAX_PLAYER_HISTORY) % MAX_PLAYER_HISTORY;
        float dist = std::abs(playerHistory[i].time - targetTime);
        if (dist < bestDist)
        {
            bestDist = dist;
            bestIdx = i;
        }
    }

    return bestIdx >= 0 ? &playerHistory[bestIdx] : nullptr;
}

// R-NPC-GOAL-01: side-table identity for the active authored goal, keyed by
// actor id so the hot-module public Npc layout stays unchanged. The decision
// ID joins the accepted request event, the native goal change and the outcome.
namespace {
struct ScriptGoalTrace
{
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::string label;
    std::uint32_t requestTick = 0;
    bool outcomePending = false;
    bool preempted = false;
    int lastKind = -1;
    std::uint32_t lastActor = 0;
    glm::vec3 lastPos{0.0f};
    std::uint64_t lastDecision = 0;
    int lastSource = 0;
};
std::unordered_map<std::uint32_t, ScriptGoalTrace> gScriptGoalTraces;
std::unordered_map<std::uint32_t, bool> gScriptPolicyOwned;

ScriptGoalTrace& scriptGoalTrace(std::uint32_t id)
{
    if (gScriptGoalTraces.size() > 4096)
        gScriptGoalTraces.clear();
    return gScriptGoalTraces[id];
}

// R-NPC-GOAL-01 / R-PAYLOAD-LUAU-NAV-01: one edge record when an actor's
// navigation/role policy becomes script-owned and when ownership releases.
// Native mode policy checks this state instead of silently overwriting a
// script goal with a role, Return latch or home-press destination.
void updateScriptPolicyOwnership(const Npc& npc)
{
    const bool alive = !npc.body.dead && npc.body.currentHp > 0;
    const bool owned = alive && npc.scriptGoalTicks > 0;
    bool wasOwned = false;
    const auto it = gScriptPolicyOwned.find(npc.id);
    if (it != gScriptPolicyOwned.end())
        wasOwned = it->second;
    if (owned == wasOwned)
        return;
    if (gScriptPolicyOwned.size() > 4096)
        gScriptPolicyOwned.clear();
    if (owned)
        gScriptPolicyOwned[npc.id] = true;
    else
        gScriptPolicyOwned.erase(npc.id);
    const ScriptGoalTrace& trace = scriptGoalTrace(npc.id);
    const std::uint32_t tick = gNpcCurrentSimTick != 0
        ? gNpcCurrentSimTick
        : static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        owned ? "npc.policy-owned" : "npc.policy-released",
        std::to_string(npc.id),
        owned ? "script_goal" : "script_goal_inactive", tick,
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"owned", owned},
            {"script_id", trace.scriptId},
            {"source_hash", trace.sourceHash},
            {"decision_id", trace.decisionId},
            {"label", trace.label},
            {"policy", "luau"},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Outcome/goal events prefer the authoritative server tick so they order with
// the Luau request tick; offline mode falls back to the per-actor clock.
static std::uint32_t npcGoalEventTick(const Npc& npc)
{
    return gNpcCurrentSimTick != 0
        ? gNpcCurrentSimTick
        : static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
}

// One-shot outcome for the active script-goal decision. Edges only, never per
// tick: reached/expired/superseded/cleared clear the pending flag; preempted is
// reported once per decision and leaves it pending.
void emitScriptGoalOutcome(Npc& npc, const char* outcome, const char* reason)
{
    ScriptGoalTrace& trace = scriptGoalTrace(npc.id);
    const glm::vec3& pos = npc.body.pos;
    const glm::vec3& target = npc.scriptGoal.targetPos;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.goal.outcome", std::to_string(npc.id), reason,
        npcGoalEventTick(npc),
        nlohmann::json{
            {"actor", npc.id},
            {"outcome", outcome},
            {"reason", reason},
            {"decision_id", trace.decisionId},
            {"script_id", trace.scriptId},
            {"source_hash", trace.sourceHash},
            {"label", trace.label},
            {"request_tick", trace.requestTick},
            {"goal_kind", (int)npc.scriptGoal.kind},
            {"goal_pos", {target.x, target.y, target.z}},
            {"pos", {pos.x, pos.y, pos.z}},
            {"distance_units", glm::length(target - pos)},
            {"goal_tolerance", npc.scriptGoal.tolerance},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId}},
        __FILE__, __LINE__, __FUNCTION__);
    if (std::strcmp(outcome, "preempted") == 0)
        trace.preempted = true;
    else
        trace.outcomePending = false;
}

// R-NPC-MOVE-01: authored movement-input side table, keyed by actor id so the
// public Npc layout stays unchanged. Decision identity joins the accepted host
// request (luau.world.npc_move_input), the native applied row
// (npc.move-input.applied) and the one-shot outcome (npc.move-input.outcome).
struct ScriptMoveInputState
{
    bool active = false;
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint32_t requestTick = 0;
    int ticksRemaining = 0;
    float moveX = 0.0f;
    float moveY = 0.0f;
    bool jump = false;
    bool dash = false;
    bool downDash = false;
    bool sprint = false;
    bool crouch = false;
    float lookPitchDeg = 0.0f;
    float lookYawDeg = 0.0f;
    bool prevJump = false;
    bool prevWish = false;
    bool prevDash = false;
    bool prevDownDash = false;
    bool applied = false;
    std::uint32_t appliedTicks = 0;
    std::uint32_t firstAppliedTick = 0;
    glm::vec3 startPos{0.0f};
    glm::vec3 lastPos{0.0f};
    float pathDistance = 0.0f;
};
std::unordered_map<std::uint32_t, ScriptMoveInputState> gScriptMoveInputs;

ScriptMoveInputState* scriptMoveInputState(std::uint32_t id)
{
    auto it = gScriptMoveInputs.find(id);
    return it == gScriptMoveInputs.end() ? nullptr : &it->second;
}

void pruneScriptMoveInputs()
{
    if (gScriptMoveInputs.size() > 4096)
        gScriptMoveInputs.clear();
}

std::uint32_t npcMoveEventTick(const Npc& npc)
{
    return gNpcCurrentSimTick != 0
        ? gNpcCurrentSimTick
        : static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
}

void emitScriptMoveOutcome(Npc& npc, ScriptMoveInputState& state,
                           const char* outcome, const char* reason)
{
    const glm::vec3& pos = npc.body.pos;
    const glm::vec3 net = pos - state.startPos;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.move-input.outcome", std::to_string(npc.id), reason,
        npcMoveEventTick(npc),
        nlohmann::json{
            {"actor", npc.id},
            {"outcome", outcome},
            {"reason", reason},
            {"decision_id", state.decisionId},
            {"script_id", state.scriptId},
            {"source_hash", state.sourceHash},
            {"request_tick", state.requestTick},
            {"applied", state.applied},
            {"applied_ticks", state.appliedTicks},
            {"first_applied_tick", state.firstAppliedTick},
            {"path_distance_units", state.pathDistance},
            {"net_displacement_units", glm::length(net)},
            {"net_displacement", {net.x, net.y, net.z}},
            {"start_pos", {state.startPos.x, state.startPos.y,
                           state.startPos.z}},
            {"end_pos", {pos.x, pos.y, pos.z}},
            {"x", state.moveX}, {"y", state.moveY},
            {"jump", state.jump}, {"dash", state.dash},
            {"down_dash", state.downDash},
            {"sprint", state.sprint}, {"crouch", state.crouch},
            {"team", npc.body.matchTeam}},
        __FILE__, __LINE__, __FUNCTION__);
}

void markScriptMoveApplied(Npc& npc, ScriptMoveInputState& state,
                           std::uint32_t tick)
{
    if (state.applied)
        return;
    state.applied = true;
    state.firstAppliedTick = tick;
    state.startPos = npc.body.pos;
    state.lastPos = npc.body.pos;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.move-input.applied", std::to_string(npc.id), "script_move_input",
        tick,
        nlohmann::json{
            {"actor", npc.id},
            {"decision_id", state.decisionId},
            {"script_id", state.scriptId},
            {"source_hash", state.sourceHash},
            {"request_tick", state.requestTick},
            {"x", state.moveX}, {"y", state.moveY},
            {"jump", state.jump}, {"dash", state.dash},
            {"down_dash", state.downDash},
            {"sprint", state.sprint}, {"crouch", state.crouch},
            {"ticks_remaining", state.ticksRemaining},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
            {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
            {"on_ground", npc.sensors.touchFloor},
            {"team", npc.body.matchTeam}},
        __FILE__, __LINE__, __FUNCTION__);
}

InputState buildScriptMoveInputState(Npc& npc, ScriptMoveInputState& state)
{
    npc.wishMoveDir = glm::vec3(state.moveX, state.moveY, 0.0f);
    npc.wishJump = state.jump;
    npc.wishDash = state.dash;
    npc.wishAttack = false;
    npc.wishDownDash = state.downDash;
    const float len = std::sqrt(state.moveX * state.moveX +
                                state.moveY * state.moveY);
    const bool moving = len > 0.001f;
    if (moving)
    {
        npc.currentFacing = glm::vec3(state.moveX / len, state.moveY / len,
                                      0.0f);
        npc.body.yaw = glm::degrees(
            std::atan2(npc.currentFacing.y, npc.currentFacing.x));
    }
    else if (glm::length(npc.currentFacing) < 0.001f)
    {
        npc.currentFacing = glm::vec3(1.0f, 0.0f, 0.0f);
    }
    InputState input;
    input.wishMoveXY = glm::vec2(state.moveX, state.moveY);
    input.movementPressed = moving;
    input.movementJustPressed = moving && !state.prevWish;
    input.jumpHeld = state.jump;
    input.jumpPressed = state.jump && !state.prevJump;
    input.dashPressed = state.dash && !state.prevDash;
    input.downDashPressed = state.downDash && !state.prevDownDash;
    input.sprintHeld = state.sprint;
    input.crouchHeld = state.crouch;
    input.freezeHeld = false;
    input.freezePressed = false;
    input.groundReturnPressed = false;
    {
        const float baseYaw = std::atan2(npc.currentFacing.y,
                                         npc.currentFacing.x);
        const float yawRad = baseYaw + glm::radians(state.lookYawDeg);
        const float pitchRad = glm::radians(
            glm::clamp(state.lookPitchDeg, -89.0f, 89.0f));
        input.camForward = glm::normalize(glm::vec3(
            std::cos(pitchRad) * std::cos(yawRad),
            std::cos(pitchRad) * std::sin(yawRad),
            std::sin(pitchRad)));
    }
    state.prevWish = moving;
    state.prevJump = state.jump;
    state.prevDash = state.dash;
    state.prevDownDash = state.downDash;
    return input;
}

void finishScriptMoveTick(Npc& npc, ScriptMoveInputState& state)
{
    const glm::vec3 delta = npc.body.pos - state.lastPos;
    state.pathDistance += glm::length(delta);
    state.lastPos = npc.body.pos;
    ++state.appliedTicks;
    state.ticksRemaining = std::max(0, state.ticksRemaining - 1);
    if (state.ticksRemaining == 0)
    {
        emitScriptMoveOutcome(npc, state, "expired", "duration_elapsed");
        state.active = false;
    }
}
} // namespace

bool npcRequestScriptGoal(NpcSystem& system, std::uint32_t npcId,
                          const NpcGoal& goal, int ticks,
                          const NpcScriptGoalOrigin& origin)
{
    for (Npc& npc : system.all())
    {
        if (npc.id != npcId)
            continue;
        ScriptGoalTrace& trace = scriptGoalTrace(npcId);
        // A replaced goal is reported as superseded, never silently dropped.
        if (npc.scriptGoalTicks > 0 && trace.outcomePending)
            emitScriptGoalOutcome(npc, "superseded", "newer_script_goal");
        npc.scriptGoal = goal;
        npc.scriptGoalTicks = std::max(1, ticks);
        trace.decisionId = origin.decisionId;
        trace.scriptId = origin.scriptId;
        trace.sourceHash = origin.sourceHash;
        trace.label = origin.label;
        trace.requestTick = origin.requestTick;
        trace.outcomePending = origin.decisionId != 0;
        trace.preempted = false;
        return true;
    }
    return false;
}

bool NpcSystem::requestGoal(std::uint32_t npcId, const NpcGoal& goal, int ticks)
{
    return npcRequestScriptGoal(*this, npcId, goal, ticks,
                                NpcScriptGoalOrigin{});
}

bool npcSetScriptMoveInput(NpcSystem& system, std::uint32_t npcId,
                           const NpcScriptMoveInputRequest& request)
{
    for (Npc& npc : system.all())
    {
        if (npc.id != npcId)
            continue;
        pruneScriptMoveInputs();
        ScriptMoveInputState& state = gScriptMoveInputs[npcId];
        if (state.active)
            emitScriptMoveOutcome(npc, state, "replaced", "newer_move_input");
        state = ScriptMoveInputState{};
        state.active = true;
        state.decisionId = request.decisionId;
        state.scriptId = request.scriptId;
        state.sourceHash = request.sourceHash;
        state.requestTick = request.requestTick;
        state.ticksRemaining = std::max(1, request.ticks);
        state.moveX = request.moveX;
        state.moveY = request.moveY;
        state.jump = request.jump;
        state.dash = request.dash;
        state.downDash = request.downDash;
        state.sprint = request.sprint;
        state.crouch = request.crouch;
        state.lookPitchDeg = request.lookPitchDeg;
        state.lookYawDeg = request.lookYawDeg;
        state.startPos = npc.body.pos;
        state.lastPos = npc.body.pos;
        return true;
    }
    return false;
}

void npcClearScriptMoveInput(NpcSystem& system, std::uint32_t npcId)
{
    for (Npc& npc : system.all())
    {
        if (npc.id != npcId)
            continue;
        ScriptMoveInputState* state = scriptMoveInputState(npcId);
        if (state && state->active)
            emitScriptMoveOutcome(npc, *state, "cleared",
                                  "script_clear_move_input");
        if (state)
            *state = ScriptMoveInputState{};
        return;
    }
}

namespace
{
struct ScriptCombatInputState
{
    bool active = false;
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint32_t requestTick = 0;
    std::uint32_t targetId = 0;
    bool fire = false;
    std::uint32_t expiresTick = 0;
};
std::unordered_map<std::uint32_t, ScriptCombatInputState> gScriptCombatInputs;

void emitScriptCombatOutcome(std::uint32_t actorId,
                             const ScriptCombatInputState& state,
                             const char* outcome, const char* reason)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.combat-input.outcome", std::to_string(actorId), reason,
        state.requestTick,
        nlohmann::json{
            {"actor", actorId},
            {"outcome", outcome},
            {"reason", reason},
            {"decision_id", state.decisionId},
            {"script_id", state.scriptId},
            {"source_hash", state.sourceHash},
            {"target_id", state.targetId},
            {"fire", state.fire},
            {"request_tick", state.requestTick}},
        __FILE__, __LINE__, __FUNCTION__);
}
} // namespace

bool npcScriptCombatInputActive(std::uint32_t npcId, std::uint32_t tick,
                                std::uint32_t& targetId, bool& fire)
{
    auto it = gScriptCombatInputs.find(npcId);
    if (it == gScriptCombatInputs.end() || !it->second.active)
        return false;
    ScriptCombatInputState& state = it->second;
    if (tick >= state.expiresTick)
    {
        emitScriptCombatOutcome(npcId, state, "expired",
                                "duration_elapsed");
        state.active = false;
        return false;
    }
    targetId = state.targetId;
    fire = state.fire;
    return true;
}

bool npcSetScriptCombatInput(NpcSystem& system, std::uint32_t npcId,
                             const NpcScriptCombatRequest& request)
{
    for (Npc& npc : system.all())
    {
        if (npc.id != npcId)
            continue;
        if (gScriptCombatInputs.size() > 4096)
            gScriptCombatInputs.clear();
        ScriptCombatInputState& previous = gScriptCombatInputs[npcId];
        if (previous.active)
            emitScriptCombatOutcome(npcId, previous, "replaced",
                                    "newer_combat_input");
        ScriptCombatInputState state;
        state.active = true;
        state.decisionId = request.decisionId;
        state.scriptId = request.scriptId;
        state.sourceHash = request.sourceHash;
        state.requestTick = request.requestTick;
        state.targetId = request.targetId;
        state.fire = request.fire;
        state.expiresTick = request.requestTick +
            static_cast<std::uint32_t>(std::max(1, request.ticks));
        gScriptCombatInputs[npcId] = state;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcCombat, StructuredLevel::Important,
            "npc.combat-input.applied", std::to_string(npcId),
            "script_combat_input", request.requestTick,
            nlohmann::json{
                {"actor", npcId},
                {"decision_id", state.decisionId},
                {"script_id", state.scriptId},
                {"source_hash", state.sourceHash},
                {"target_id", state.targetId},
                {"fire", state.fire},
                {"ticks_remaining", request.ticks},
                {"request_tick", state.requestTick},
                {"team", npc.body.matchTeam}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    }
    return false;
}

void npcClearScriptCombatInput(NpcSystem& system, std::uint32_t npcId)
{
    for (Npc& npc : system.all())
    {
        if (npc.id != npcId)
            continue;
        auto it = gScriptCombatInputs.find(npcId);
        if (it != gScriptCombatInputs.end())
        {
            if (it->second.active)
                emitScriptCombatOutcome(npcId, it->second, "cleared",
                                        "script_clear_combat_input");
            gScriptCombatInputs.erase(it);
        }
        return;
    }
}

void NpcSystem::clearGoal(std::uint32_t npcId)
{
    for (Npc& npc : npcs)
        if (npc.id == npcId)
        {
            ScriptGoalTrace& trace = scriptGoalTrace(npcId);
            if (npc.scriptGoalTicks > 0 && trace.outcomePending)
                emitScriptGoalOutcome(npc, "cleared", "script_clear_goal");
            npc.scriptGoalTicks = 0;
            trace.outcomePending = false;
            trace.preempted = false;
        }
}

void NpcSystem::update(const World& world, Player& player, float dt, const InputFrame& frame)
{    Perf::ScopedTimer _updateTimer("NpcUpdate");
    Perf::state().current.npcCount = (int)npcs.size();
    currentTime += dt;

    // Record player movement for mirror mode
    recordPlayerInput(frame, currentTime);

    for (Npc& nc : npcs)
    {
        // Register NPC weapon fire for other NPCs' hearing
        if (nc.attackCooldown > 0.0f && nc.sensors.hasTarget)
            notifyCombatSound(nc.body.pos, 0.5f);

        // Offline/Sandbox path: the single local player is the target. The
        // shared executor owns all movement; this only supplies the context.
        NpcMovementContext context;
        context.target = &player;
        context.hasTarget = !player.dead && player.currentHp > 0;
        auto tNpcStart = std::chrono::steady_clock::now();
        updateOneNpc(nc, world, context, dt);
        auto tNpcEnd = std::chrono::steady_clock::now();
        double npcMs = std::chrono::duration<double, std::milli>(tNpcEnd - tNpcStart).count();
        Perf::collectNpcProfile(nc.id, "total", npcMs);
    }
    Perf::flushNpcProfiles();
    // Any NPC over the 4 ms frame budget is a defect. Emit the slowest one,
    // rate-limited to one record per second so the journal stays readable.
    {
        const auto& perfState = Perf::state();
        if (perfState.npcProfileCount > 0 &&
            perfState.npcProfiles[0].totalMs > 4.0) {
            static uint64_t lastNpcBudgetMs = 0;
            const uint64_t nowMs = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch())
                    .count());
            if (nowMs - lastNpcBudgetMs >= 1000) {
                lastNpcBudgetMs = nowMs;
                const auto& top = perfState.npcProfiles[0];
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance, StructuredLevel::Important,
                    "performance.npc-budget", "npc",
                    "NPC exceeded the 4ms budget", 0,
                    nlohmann::json{{"id", top.id},
                                   {"total_ms", top.totalMs},
                                   {"think_ms", top.thinkMs},
                                   {"path_ms", top.pathfindingMs},
                                   {"combat_ms", top.combatMs},
                                   {"collision_ms", top.collisionMs}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
}

void NpcSystem::updateOneWithTarget(uint32_t npcId, const World& world, Player& player,
                                    float dt, bool staggerThinking,
                                    bool thinkingDue)
{
    for (Npc& nc : npcs)
    {
        if (nc.id != npcId)
            continue;
        // Register NPC weapon fire for other NPCs' hearing (same as update()).
        if (nc.attackCooldown > 0.0f && nc.sensors.hasTarget)
            notifyCombatSound(nc.body.pos, 0.5f);
        // Server path: `player` is the mode-selected target mirror. The shared
        // executor owns all movement; the mode only chose who the target is.
        NpcMovementContext context;
        context.target = &player;
        context.hasTarget = !player.dead && player.currentHp > 0;
        context.targetActorId = nc.serverTargetId;
        context.staggerThinking = staggerThinking;
        context.thinkingDue = thinkingDue;
        updateOneNpc(nc, world, context, dt);
        break;
    }
}

// ── Bounded structured diagnostics (change-edge only, never per tick) ─────
static void emitCommitmentEvents(const Npc& npc, const NpcCommitmentUpdate& cu,
                                 const MovementCommitmentSettings& s)
{
    if (!cu.created && !cu.replaced && !cu.blocked && !cu.progressFailed)
        return;
    auto& log = StructuredLogger::instance();
    const uint32_t tick = (uint32_t)(npc.sensors.time * 60.0f);
    nlohmann::json fields{
        {"actor", npc.id},
        {"team", npc.body.matchTeam},
        {"profile", npc.behaviorProfileId},
        {"preset", npc.actorPresetId},
        {"executor", npcMovementExecutorName(npc.lastMovementExecutor)},
        {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
        {"committed_dir", {cu.direction.x, cu.direction.y}},
        {"previous_dir", {cu.previousDirection.x, cu.previousDirection.y}},
        {"progress_distance", cu.progressDistance},
        {"commit_seconds", s.directionCommitSeconds}};
    auto emit = [&](const char* name, const char* reason) {
        log.writeEvent(StructuredCategory::NpcMovement, StructuredLevel::Important,
                       name, std::to_string(npc.id), reason, tick, fields,
                       __FILE__, __LINE__, __FUNCTION__);
    };
    if (cu.created) emit("npc.movement-commitment-created", "created");
    if (cu.replaced) emit("npc.movement-commitment-replaced", "replaced");
    if (cu.blocked) emit("npc.movement-commitment-blocked", "blocked");
    if (cu.progressFailed) emit("npc.movement-progress-failed", "no_progress");
}

static void emitNavPlanEvents(Npc& npc, const NpcNavResult& nav,
                              const NpcNavigationSettings* settings)
{
    auto& log = StructuredLogger::instance();
    const uint32_t tick = (uint32_t)(npc.sensors.time * 60.0f);
    const bool recastPartial = !nav.recastCompareSuccess &&
        nav.recastFailure == "partial_route";
    const float straightDistance =
        glm::length(nav.destination - npc.body.pos);

    if (nav.recastCompareAttempted) {
        const bool importantSample = (npc.id % 8u) == 0u;
        log.writeEvent(
            StructuredCategory::NpcMovement,
            importantSample ? StructuredLevel::Important : StructuredLevel::Verbose,
            nav.recastAuthoritative ? "npc.nav.result" : "npc.nav.compare",
            std::to_string(npc.id),
            nav.recastAuthoritative ? "recast_route" :
                (nav.recastCompareSuccess ? "recast_success" :
                    (nav.recastFailure.empty() ? "recast_failed" :
                        nav.recastFailure.c_str())),
            tick,
            nlohmann::json{
                {"actor", npc.id},
                {"team", npc.body.matchTeam},
                {"profile", npc.behaviorProfileId},
                {"preset", npc.actorPresetId},
                {"backend_authoritative",
                 nav.recastAuthoritative ? "recast_detour" : "custom"},
                {"backend_compared", "recast_detour"},
                {"available", nav.recastCompareAvailable},
                {"success", nav.recastCompareSuccess},
                {"navmesh_version", nav.recastNavmeshVersion},
                {"polygon_count", nav.recastPolygonCount},
                {"path_length", nav.recastPathLength},
                {"straight_distance", straightDistance},
                {"complete", nav.recastCompareSuccess},
                {"partial", recastPartial},
                {"query_ms", nav.recastQueryMilliseconds},
                {"start_poly_found", nav.recastStartPolyFound},
                {"dest_poly_found", nav.recastDestPolyFound},
                {"start_poly_ref", nav.recastStartPolyRef},
                {"dest_poly_ref", nav.recastDestPolyRef},
                {"nearest_start", {nav.recastNearestStart.x, nav.recastNearestStart.y,
                                   nav.recastNearestStart.z}},
                {"nearest_dest", {nav.recastNearestDest.x, nav.recastNearestDest.y,
                                  nav.recastNearestDest.z}},
                {"start_projection_m", nav.recastStartProjectionDistance},
                {"dest_projection_m", nav.recastDestProjectionDistance},
                {"source", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                {"destination", {nav.destination.x, nav.destination.y,
                                  nav.destination.z}},
                {"important_sample", importantSample},
                {"failure", nav.recastFailure}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // A Detour partial corridor is a bad event, not a route. Rate limited to
    // 1 Hz per actor so a fragmented mesh cannot flood the journal. The map is
    // process-local diagnostics only; it is not gameplay state.
    if (recastPartial) {
        static std::unordered_map<uint32_t, uint32_t> lastPartialRouteTick;
        if (lastPartialRouteTick.size() > 256)
            lastPartialRouteTick.clear();
        uint32_t& lastTick = lastPartialRouteTick[npc.id];
        if (lastTick == 0 || tick - lastTick >= 60u) {
            lastTick = tick;
            log.writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.partial-route", std::to_string(npc.id),
                "partial_route", tick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                    {"destination", {nav.destination.x, nav.destination.y,
                                      nav.destination.z}},
                    {"path_length", nav.recastPathLength},
                    {"straight_distance", straightDistance},
                    {"polygon_count", nav.recastPolygonCount},
                    {"navmesh_version", nav.recastNavmeshVersion},
                    {"failure", nav.recastFailure}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Persistent travel goal changed (Explore retarget). Change-edge only.
    if (nav.travelTargetChanged) {
        log.writeEvent(StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.travel-goal-changed", std::to_string(npc.id), "travel_target",
            tick,
            nlohmann::json{
                {"actor", npc.id},
                {"team", npc.body.matchTeam},
                {"profile", npc.behaviorProfileId},
                {"preset", npc.actorPresetId},
                {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                {"travel_target", {nav.travelTargetOut.x, nav.travelTargetOut.y,
                                   nav.travelTargetOut.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (!nav.planCreated && !nav.planFailed)
        return;
    nlohmann::json fields{
        {"actor", npc.id},
        {"team", npc.body.matchTeam},
        {"profile", npc.behaviorProfileId},
        {"preset", npc.actorPresetId},
        {"executor", npcMovementExecutorName(npc.lastMovementExecutor)},
        {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
        {"destination", {nav.destination.x, nav.destination.y, nav.destination.z}},
        {"goal_kind", npc.lastNavGoalKind},
        {"path_nodes", nav.pathNodeCount},
        {"replan_reason", nav.replanReason ? nav.replanReason : ""},
        {"search_radius", settings ? settings->searchRadius : 0.0f}};
    if (nav.planFailed) {
        const std::string reason = nav.replanReason ? nav.replanReason : "failed";
        const bool changed = npc.lastNavFailureGoalKind != npc.lastNavGoalKind ||
            npc.lastNavFailureReason != reason || tick - npc.lastNavFailureTick >= 60;
        if (changed) {
            log.writeEvent(StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav-plan-failed", std::to_string(npc.id), reason, tick, fields,
                __FILE__, __LINE__, __FUNCTION__);
            npc.lastNavFailureTick = tick;
            npc.lastNavFailureGoalKind = npc.lastNavGoalKind;
            npc.lastNavFailureReason = reason;
        }
    } else {
        log.writeEvent(StructuredCategory::NpcMovement, StructuredLevel::Verbose,
            nav.replan ? "npc.nav-replan" : "npc.nav-plan-created",
            std::to_string(npc.id), nav.replanReason ? nav.replanReason : "planned",
            tick, fields, __FILE__, __LINE__, __FUNCTION__);
    }
}

static const char* goalSourceName(int source)
{
    switch (source)
    {
        case 1: return "script";
        case 2: return "mode";
        default: return "native";
    }
}

static void emitGoalChangedEvent(Npc& npc, const NpcGoal& goal, int source,
                                 std::uint64_t decisionId,
                                 const char* sourceHash)
{
    const int kind = (int)goal.kind;
    ScriptGoalTrace& trace = scriptGoalTrace(npc.id);
    // Native goals can retarget every tick (moving targets); keep their old
    // kind/actor change edge so this never becomes a per-tick log. Script
    // goals carry a fresh decision_id per request, so decision identity is the
    // change edge and a changed destination is always reported.
    const bool samePosition = source != 1 ||
        glm::length(goal.targetPos - trace.lastPos) <= 0.01f;
    if (npc.lastNavGoalKind == kind &&
        goal.targetActorId == npc.lastNavGoalActor &&
        source == trace.lastSource &&
        decisionId == trace.lastDecision &&
        samePosition)
        return;
    npc.lastNavGoalKind = kind;
    npc.lastNavGoalActor = goal.targetActorId;
    trace.lastKind = kind;
    trace.lastActor = goal.targetActorId;
    trace.lastPos = goal.targetPos;
    trace.lastSource = source;
    trace.lastDecision = decisionId;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.goal-changed", std::to_string(npc.id), "goal_changed",
        npcGoalEventTick(npc),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
            {"goal_kind", kind},
            {"target_actor", goal.targetActorId},
            {"goal_source", goalSourceName(source)},
            {"goal_decision", decisionId},
            {"goal_script_hash", sourceHash ? sourceHash : ""},
            {"goal_label", trace.label},
            {"goal_pos", {goal.targetPos.x, goal.targetPos.y, goal.targetPos.z}},
            {"goal_tolerance", goal.tolerance},
            {"state", (int)npc.stateMachine.currentState}},
        __FILE__, __LINE__, __FUNCTION__);
}

static const char* jumpReasonName(NpcJumpReason reason)
{
    switch (reason) {
        case NpcJumpReason::Obstacle:  return "obstacle";
        case NpcJumpReason::Navigation: return "navigation";
        case NpcJumpReason::Gap:       return "gap";
        case NpcJumpReason::Climbable: return "climbable";
        case NpcJumpReason::None:
        default:                       return "none";
    }
}

// Emit the once-per-second movement-decision snapshot after all overrides and
// physics have run. This is the one complete record that explains what the
// actor wanted, what it finally did, and how far it actually moved.
static const char* attackReasonName(std::uint32_t reason)
{
    using namespace mimita_npc_behavior;
    switch (reason) {
        case ATTACK_REASON_NO_TARGET:       return "no_visible_target";
        case ATTACK_REASON_LOS_BLOCKED:     return "line_of_sight_blocked";
        case ATTACK_REASON_WEAPON_NOT_READY:return "weapon_not_ready";
        case ATTACK_REASON_SAME_TEAM:       return "same_team";
        case ATTACK_REASON_REACTION:        return "reaction_delay";
        case ATTACK_REASON_COOLDOWN:        return "attack_cooldown";
        case ATTACK_REASON_ELIGIBLE:
        default:                            return "eligible";
    }
}

static void emitAttackGate(const Npc& npc, bool attack, bool sameTeam,
                           const char* moduleReason = nullptr)
{
    static std::unordered_map<uint32_t, float> sLast;
    const float now = npc.sensors.time;
    auto it = sLast.find(npc.id);
    if (it != sLast.end() && now - it->second < 1.0f)
        return;
    sLast[npc.id] = now;
    const char* reason = moduleReason ? moduleReason :
        !npc.sensors.hasTarget ? "no_visible_target" :
        npc.cachedLoSBlocked ? "line_of_sight_blocked" :
        sameTeam ? "same_team" :
        npc.attackCooldown > 0.0f ? "attack_cooldown" :
        npc.reactionTimer > 0.0f ? "reaction_delay" :
        !attack ? "behavior_did_not_request_attack" : "eligible";
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.attack-gate", std::to_string(npc.id),
        reason,
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"target_id", npc.serverTargetId},
            {"suppression_reason", reason},
            {"utility_goal", utilityGoalName(npc.utility.currentGoal)},
            {"payload_objective", npc.utilityContext.payloadObjective},
            {"objective", {npc.utilityContext.objectivePos.x,
                           npc.utilityContext.objectivePos.y,
                           npc.utilityContext.objectivePos.z}},
            {"travel_slot_known", npc.utilityContext.travelSlotKnown},
            {"travel_slot", {npc.utilityContext.travelSlot.x,
                             npc.utilityContext.travelSlot.y,
                             npc.utilityContext.travelSlot.z}},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"skill_tier", npc.behavior.skillTier},
            {"state", npcStateName(npc.stateMachine.currentState)},
            {"attack", attack},
            {"same_team_target", sameTeam},
            {"target_visible", npc.sensors.hasTarget},
            {"cached_los_blocked", npc.cachedLoSBlocked},
            {"attack_cooldown", npc.attackCooldown},
            {"reaction_timer", npc.reactionTimer},
            {"target_distance", npc.sensors.targetDistance},
            {"equipped", npc.body.equippedWeaponId},
            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void emitMovementDecision(Npc& npc, const char* replanReason,
                                 NpcJumpReason jumpReason, float dt)
{
    npc.movementDecisionTimer -= dt;
    if (npc.movementDecisionTimer > 0.0f)
        return;
    npc.movementDecisionTimer = 1.0f;

    const glm::vec3 moved = npc.body.pos - npc.previousPosition;
    const float horizontalMoved = glm::length(glm::vec2(moved.x, moved.y));
    const glm::vec2 finalDir = npc.lastMoveInput;
    const glm::vec3 committed = npc.navigator.commitmentActive
        ? npc.navigator.committedDirection : glm::vec3(0.0f);

    // Net progress toward the active route destination since the previous
    // snapshot. Positive = closing on the goal. This is the honest progress
    // metric; distance_moved alone counts jumping in place.
    float netProgress = 0.0f;
    glm::vec3 goalPos{0.0f};
    const bool haveGoal = npc.navigator.hasLastGoal;
    if (haveGoal) {
        goalPos = npc.navigator.lastGoal;
        const glm::vec2 toGoal(goalPos.x - npc.body.pos.x, goalPos.y - npc.body.pos.y);
        const float dist = glm::length(toGoal);
        if (npc.hasDecisionGoalDistance)
            netProgress = npc.lastDecisionGoalDistance - dist;
        npc.lastDecisionGoalDistance = dist;
        npc.hasDecisionGoalDistance = true;
    } else {
        npc.hasDecisionGoalDistance = false;
    }

    // This is a per-NPC, per-fixed-tick diagnostic. Keep it verbose so the
    // normal important journal cannot turn movement observation into a
    // blocking flush workload as NPC count grows.
    // Keep the complete diagnostic bounded in normal journals: one sampled
    // actor per eight IDs is important-level, while every actor remains
    // available through the opt-in verbose stream. This proves the
    // post-physics result without turning a large NPC roster into log spam.
    const bool sampledImportant = (npc.id % 8u) == 0u;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement,
        sampledImportant ? StructuredLevel::Important : StructuredLevel::Verbose,
        "npc.movement-decision", std::to_string(npc.id), "snapshot",
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"preset", npc.actorPresetId},
            {"executor", npcMovementExecutorName(npc.lastMovementExecutor)},
            {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
            {"state", npcStateName(npc.stateMachine.currentState)},
            {"target_id", npc.serverTargetId},
            {"target_visible", npc.sensors.hasTarget},
            {"target_remembered", npc.belief.hasTarget && !npc.belief.hasVisibleTarget},
            {"committed_direction", {committed.x, committed.y}},
            {"final_direction", {finalDir.x, finalDir.y}},
            {"replan_reason", replanReason ? replanReason : ""},
            {"jump_reason", jumpReasonName(jumpReason)},
            {"distance_moved", glm::length(moved)},
            {"horizontal_distance_moved", horizontalMoved},
            {"net_progress_toward_goal", netProgress},
            {"goal_position", {goalPos.x, goalPos.y, goalPos.z}},
            {"nav_valid", npc.staggeredNavResult.valid},
            {"nav_has_path", npc.staggeredNavResult.hasPath},
            {"nav_blocked", npc.staggeredNavResult.blocked},
            {"nav_plan_failed", npc.staggeredNavResult.planFailed},
            {"nav_dir", {npc.staggeredNavResult.dir.x,
                         npc.staggeredNavResult.dir.y}},
            {"nav_destination", {npc.staggeredNavResult.destination.x,
                                 npc.staggeredNavResult.destination.y,
                                 npc.staggeredNavResult.destination.z}},
            {"nav_height_delta", npc.staggeredNavResult.heightDelta},
            {"nav_goal_kind", npc.lastNavGoalKind},
            {"sense_has_target", npc.sensors.hasTarget},
            {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
            {"on_ground", npc.sensors.touchFloor},
            {"important_sample", sampledImportant}},
        __FILE__, __LINE__, __FUNCTION__);
}

void NpcSystem::setHazardEffects(const std::vector<AreaEffect>& effects)
{
    mHazardEffects = effects;
}

void NpcSystem::setProjectileHazards(const std::vector<AreaEffect>& effects)
{
    mProjectileHazards = effects;
}

void NpcSystem::updateOneNpc(Npc& npc, const World& world,
                             const NpcMovementContext& context, float dt)
{
    [[maybe_unused]] PerfNpcCpuProbe cpuProbe(
        PerfCpuProbeSite::NpcUpdate, __FILE__, __LINE__, __FUNCTION__);
    updateScriptPolicyOwnership(npc);
    if (npc.body.dead || npc.body.currentHp <= 0 || !context.valid()) {
        RagdollModeSystem::instance().clearNpcAim(npc.id);
        npc.body.updateModelWorldTransforms();
        return;
    }
    Player& player = *context.target;

    // Mode-selected objective flows into the shared utility context. Sandbox
    // and the current server path leave `hasObjective` false because TeamBrain
    // already writes npc.utilityContext directly; future mode code may fill it.
    if (context.hasObjective) {
        npc.utilityContext.objectiveKnown = context.objective.objectiveKnown;
        npc.utilityContext.objectivePos = context.objective.objectivePos;
        npc.utilityContext.atObjective = context.objective.atObjective;
        npc.utilityContext.canPlant = context.objective.canPlant;
        npc.utilityContext.canDefuse = context.objective.canDefuse;
        npc.utilityContext.onDefense = context.objective.onDefense;
        npc.utilityContext.timeRemaining = context.objective.timeRemaining;
        npc.utilityContext.enemyCount = context.objective.enemyCount;
        npc.utilityContext.teamAlive = context.objective.teamAlive;
    }

    float safeDt = std::max(dt, 0.0001f);

    // Behavior profiles are hot-reloaded. Re-resolve the living NPC when the
    // registry revision changes so pursuit settings take effect without a
    // respawn or server restart.
    {
        auto& profiles = BehaviorProfileRegistry::instance();
        const uint64_t revision = profiles.revision();
        const uint64_t techniqueRevision =
            NpcDifficultyConfig::instance().revision();
        if (!npc.behaviorProfileId.empty() &&
            (npc.behaviorRevision != revision ||
             npc.techniqueConfigRevision != techniqueRevision)) {
            npc.behavior = resolveNpcBehavior(npc.behaviorProfileId);
            npcApplyBehaviorDifficulty(npc);
            npc.behaviorRevision = revision;
            npc.techniqueConfigRevision = techniqueRevision;
            npc.cycleWeapon.clear();
            npc.cycleVisitShotsRemaining = 0;
            npc.cycleVisitShotsTotal = 0;
            npc.cycleVisitComplete = false;
            if (npc.behavior.active && npc.behavior.aggression >= 0.0f)
                npc.tuning.aggression = npc.behavior.aggression;
        }
    }

    if (npc.wakeupTimer > 0.0f) {
        npc.wakeupTimer -= safeDt;
        npc.body.updateModelWorldTransforms();
        return;
    }

    npc.dashCooldown = std::max(0.0f, npc.dashCooldown - safeDt);
    npc.downDashCooldown = std::max(0.0f, npc.downDashCooldown - safeDt);
    npc.optionalDashCooldown = std::max(0.0f, npc.optionalDashCooldown - safeDt);
    npc.slopeDashCooldown = std::max(0.0f, npc.slopeDashCooldown - safeDt);
    npc.downDashChainCooldown =
        std::max(0.0f, npc.downDashChainCooldown - safeDt);
    npc.jumpCooldown = std::max(0.0f, npc.jumpCooldown - safeDt);
    npc.airTime = npc.sensors.touchFloor ? 0.0f : npc.airTime + safeDt;
    npc.attackCooldown = std::max(0.0f, npc.attackCooldown - safeDt);
    npc.weaponSwitchCooldown = std::max(0.0f, npc.weaponSwitchCooldown - safeDt);
    npc.rocketJumpCooldown = std::max(0.0f, npc.rocketJumpCooldown - safeDt);
    npc.grenadeOpportunityCooldown = std::max(0.0f, npc.grenadeOpportunityCooldown - safeDt);
    npc.hitReactionTimer = std::max(0.0f, npc.hitReactionTimer - safeDt);
    npc.aimTimer = std::max(0.0f, npc.aimTimer);
    npc.stateMachine.stateTimer += safeDt;
    npc.stateMachine.nextDecisionTime -= safeDt;
    npc.stateMachine.retreatTimer += safeDt;

    npc.timeSinceLastShot += safeDt;
    npc.fireRhythmOffset = std::sin(npc.sensors.time * 0.4f + npc.id * 2.1f);

    // Advance mirror movement cycle timer
    {
        const auto& mc = NpcDifficultyConfig::instance().settings();
        if (mc.mirrorMovementEnabled)
            npc.mirrorCycleTimer += safeDt;
        else
            npc.mirrorCycleTimer = 0.0f;
    }

    // Update model-world transforms once per simulation tick
    // (collision code reads these without recomputing them)
    npc.body.updateModelWorldTransforms();

    // Cache weapon definition once per frame (avoids 3+ string-keyed map lookups)
    const WeaponDefinition* cachedWeaponDef = WeaponRegistry::instance().get(npc.body.equippedWeaponId);

    if (!npc.grenadeAvailabilityLogged) {
        npc.grenadeAvailabilityLogged = true;
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        const std::vector<std::string>& loadout =
            npc.loadoutOverride.empty() ? cfg.weaponLoadout : npc.loadoutOverride;
        nlohmann::json entries = nlohmann::json::array();
        for (const std::string& wid : loadout) {
            const WeaponDefinition* def = WeaponRegistry::instance().get(wid);
            auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
            const bool runtimeExists = it != npc.body.weaponRuntimeState().runtimes.end();
            entries.push_back(nlohmann::json{
                {"weapon", wid},
                {"definition_found", def != nullptr},
                {"behavior", def ? static_cast<int>(def->behaviorType) : -1},
                {"runtime_exists", runtimeExists},
                {"ammo", runtimeExists ? it->second.currentAmmo : -1},
                {"reserve", runtimeExists ? it->second.reserveAmmo : -1}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
            "npc.grenade-availability", std::to_string(npc.id), "life_start",
            (uint32_t)(npc.sensors.time * 60.0f),
            nlohmann::json{{"actor", npc.id}, {"team", npc.body.matchTeam},
                           {"equipped", npc.body.equippedWeaponId},
                           {"loadout", entries}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Background reload for ALL loadout weapons (not just the equipped one).
    // This enables the revolver→shotgun→revolver combo: when the NPC switches
    // away from a weapon, it starts reloading in the background.
    {
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        const std::vector<std::string>& loadout =
            npc.loadoutOverride.empty() ? cfg.weaponLoadout : npc.loadoutOverride;
        for (const auto& wid : loadout) {
            auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
            if (it == npc.body.weaponRuntimeState().runtimes.end()) continue;
            auto& rt = it->second;
            if (!rt.isReloading) continue;
            const WeaponDefinition* wdef = WeaponRegistry::instance().get(wid);
            if (!wdef) continue;
            rt.reloadTimer -= safeDt;
            if (rt.reloadTimer <= 0.0f) {
                int toLoad = wdef->magazineSize - rt.currentAmmo;
                int available = std::min(toLoad, rt.reserveAmmo);
                rt.currentAmmo += available;
                rt.reserveAmmo -= available;
                rt.isReloading = false;
                Debug::log(Debug::Category::NpcCombat,
                    "[NPC RELOAD] npc=%u weapon=%s complete ammo=%d reserve=%d",
                    npc.id, wid.c_str(), rt.currentAmmo, rt.reserveAmmo);
            }
        }
    }

    const auto npcSlowStart = std::chrono::steady_clock::now();
    auto npcSlowMark = npcSlowStart;
    double npcSenseMs = 0.0;
    double npcThinkMs = 0.0;
    double npcDecisionMs = 0.0;
    double npcPickMs = 0.0;
    double npcGatherMs = 0.0;
    double npcCommitMs = 0.0;
    double npcNavigatorMs = 0.0;
    double npcPathMs = 0.0;
    double npcPhysicsMs = 0.0;
    double npcPhysicsConfigMs = 0.0;
    double npcMovePreMs = 0.0;
    double npcCollisionMs = 0.0;
    double npcMovePostMs = 0.0;
    double npcFacingMs = 0.0;
    double npcAnimationMs = 0.0;
    bool npcAnimationSkipped = false;
    double npcAimMs = 0.0;
    bool npcAimSkipped = false;
    double npcPoseMs = 0.0;
    double npcCombatMs = 0.0;
    double npcTailMs = 0.0;
    double npcDecisionNavMs = 0.0; // decision block before the state/cover divide
    double npcDecisionDashMs = 0.0; // decision block up to the cover/state divide
    double npcEarlyDecisionMs = 0.0; // weapon cycle + state pick before gather
    double npcDashPolicyMs = 0.0;   // npcPolicyAllowsDash
    double npcDashShouldMs = 0.0;   // shouldDash calls
    uint64_t npcSenseRuns = 0;
    uint64_t npcSenseSkipped = 0;
    uint64_t npcNavigationRuns = 0;
    uint64_t npcNavigationSkipped = 0;

    npc.pendingThinkingDt += safeDt;
    const float accumulatedThinkingDt =
        std::max(npc.pendingThinkingDt, safeDt);
    const bool senseDue = !context.staggerThinking || context.thinkingDue ||
                          !npc.hasSenseSnapshot;
    if (senseDue) {
        ++npcSenseRuns;
        senseWorld(npc, world, player, accumulatedThinkingDt,
                   &mHazardEffects, &mProjectileHazards);
        npc.pendingThinkingDt = 0.0f;
        npc.hasSenseSnapshot = true;
        npcSenseMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcSlowMark).count();
        npcSlowMark = std::chrono::steady_clock::now();
    } else ++npcSenseSkipped;

    if (npc.behavior.active && npc.behavior.objectiveRush &&
        npc.utilityContext.objectiveKnown) {
        const uint32_t rushTick = (uint32_t)(npc.sensors.time * 60.0f);
        if ((rushTick % 300u) == 0u) {
            const float dist = glm::length(
                npc.utilityContext.objectivePos - npc.body.pos);
            const int remainingPathNodes = std::max(
                0, static_cast<int>(npc.navigator.path.size()) - npc.navigator.pathIndex);
            const char* pathState = npc.navigator.path.empty() ? "no_path" :
                remainingPathNodes == 0 ? "route_finished" : "following_route";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.rush", std::to_string(npc.id), "objective_route", rushTick,
                nlohmann::json{{"actor", npc.id},
                               {"team", npc.body.matchTeam},
                               {"goal", utilityGoalName(npc.utility.currentGoal)},
                               {"target_visible", npc.sensors.hasTarget},
                               {"objective_priority",
                                npc.behavior.active && npc.behavior.objectiveRush &&
                                npc.body.matchTeam == 1 &&
                                npc.utilityContext.objectiveKnown &&
                                !npc.utilityContext.planted &&
                                !npc.utilityContext.isRecoverer &&
                                !npc.utilityContext.canPlant &&
                                !npc.utilityContext.hazardActive &&
                                glm::length(glm::vec2(
                                    npc.utilityContext.objectivePos.x - npc.body.pos.x,
                                    npc.utilityContext.objectivePos.y - npc.body.pos.y)) > 4.0f},
                               {"distance_m", dist},
                               {"position", {npc.body.pos.x, npc.body.pos.y,
                                              npc.body.pos.z}},
                               {"path_state", pathState},
                               {"path_nodes_remaining", remainingPathNodes},
                               {"last_replan_reason",
                                npc.staggeredNavResult.replanReason
                                    ? npc.staggeredNavResult.replanReason : ""},
                               {"dash_available", npc.body.dash.dashAvailable},
                               {"objective", {npc.utilityContext.objectivePos.x,
                                              npc.utilityContext.objectivePos.y,
                                              npc.utilityContext.objectivePos.z}}});
        }
    }

    // Hearing: if no target, react to nearby combat sounds
    if (!npc.sensors.hasTarget && npc.stateMachine.lastKnownAge > 2.0f)
    {
        glm::vec3 soundSource;
        float hearRange = 20.0f + npc.tuning.awarenessRange * 0.5f;
        if (recentCombatSoundNear(npc.body.pos, 3.0f, hearRange, soundSource))
        {
            npc.stateMachine.lastKnownTarget = soundSource;
            npc.stateMachine.lastKnownAge = 0.0f;
        }
    }

    if (npc.stateMachine.pursuitSearchActive) {
        npc.stateMachine.pursuitSearchTimer = std::max(
            0.0f, npc.stateMachine.pursuitSearchTimer - safeDt);
        if (npc.stateMachine.pursuitSearchTimer <= 0.0f)
            npc.stateMachine.nextDecisionTime = 0.0f;
    }

    const auto npcEarlyDecisionStart = std::chrono::steady_clock::now();
    // ── Elite weapon visit cycle ───────────────────────────────────
    // While a target exists, elite profiles rotate through every usable
    // attack-capable weapon in their resolved loadout. A visit ends after the
    // configured number of accepted shots or an empty magazine; the next visit
    // starts on the following legal tick. This is the shotgun -> revolver ->
    // rocket -> reloaded-shotgun rhythm.
    const bool cycleEnabled = npc.behavior.active &&
        !npc.behavior.fastestKillWeapon &&
        !npc.behavior.weaponCycle.empty() && npc.sensors.hasTarget;
    if (cycleEnabled && npc.weaponSwitchCooldown <= 0.0f)
    {
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        const std::vector<std::string>& loadout =
            npc.loadoutOverride.empty() ? cfg.weaponLoadout : npc.loadoutOverride;
        auto defFor = [](const std::string& wid) {
            return WeaponRegistry::instance().get(wid);
        };
        auto isAttackCapable = [&](const WeaponDefinition& def) {
            switch (def.behaviorType) {
                case WeaponBehaviorType::Hitscan:
                case WeaponBehaviorType::Projectile:
                case WeaponBehaviorType::RocketLauncher:
                case WeaponBehaviorType::GrenadeLauncher:
                case WeaponBehaviorType::Godball:
                    return true;
                case WeaponBehaviorType::Melee:
                case WeaponBehaviorType::Swordsword:
                    return npc.behavior.weaponCycleIncludeMelee;
                default:
                    return false;
            }
        };
        auto ammoReady = [&](const std::string& wid) {
            const WeaponDefinition* def = defFor(wid);
            if (def && def->behaviorType == WeaponBehaviorType::Swordsword)
                return true; // continuous-contact melee has no magazine gate
            auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
            return it != npc.body.weaponRuntimeState().runtimes.end() && it->second.currentAmmo > 0;
        };
        auto visitCountFor = [&](const WeaponDefinition& def) {
            auto it = npc.behavior.weaponVisitShots.find(def.id);
            if (it != npc.behavior.weaponVisitShots.end())
                return std::max(1, it->second);
            const int magazine = std::max(1, def.magazineSize);
            return std::clamp(magazine, 1, 12);
        };
        auto beginVisit = [&](const std::string& wid) {
            const WeaponDefinition* def = defFor(wid);
            if (!def) return;
            int shots = visitCountFor(*def);
            if (npc.behavior.weaponVisitJitterShots > 0) {
                const int j = npc.behavior.weaponVisitJitterShots;
                const int jitter = (int)(random01(npc.rngState) * (float)(j * 2 + 1)) - j;
                shots = std::max(1, shots + jitter);
            }
            npc.cycleWeapon = wid;
            npc.cycleVisitShotsTotal = shots;
            npc.cycleVisitShotsRemaining = shots;
            npc.cycleVisitMeleeTimer = 0.6f;
            npc.cycleVisitComplete = false;
            ++npc.cycleVisitSerial;
        };
        auto finishVisit = [&](const char* reason,
                               const std::string& previous,
                               const std::string& selected) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.weapon-cycle", std::to_string(npc.id), reason,
                (uint32_t)(npc.sensors.time * 60.0f),
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"previous_weapon", previous},
                    {"next_weapon", selected},
                    {"visit_shots_total", npc.cycleVisitShotsTotal},
                    {"visit_shots_remaining", npc.cycleVisitShotsRemaining},
                    {"visit_serial", npc.cycleVisitSerial},
                    {"reason", reason},
                    {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        };

        // The resolved actor loadout is authoritative. A shared behavior
        // profile may list weapons for other modes, but it cannot grant those
        // weapons to this actor.
        std::vector<std::string> order;
        for (const std::string& wid : npc.behavior.weaponCycle)
            if (std::find(loadout.begin(), loadout.end(), wid) != loadout.end())
                order.push_back(wid);
        for (const std::string& wid : loadout)
            if (std::find(order.begin(), order.end(), wid) == order.end())
                order.push_back(wid);

        const WeaponDefinition* curDef = defFor(npc.body.equippedWeaponId);
        // Continuous-contact melee never emits a hitscan `fired` result, so
        // consume its visit on a short fixed-time cadence while it is held.
        if (curDef && curDef->behaviorType == WeaponBehaviorType::Swordsword &&
            npc.cycleWeapon == npc.body.equippedWeaponId &&
            npc.cycleVisitShotsRemaining > 0) {
            npc.cycleVisitMeleeTimer -= safeDt;
            if (npc.cycleVisitMeleeTimer <= 0.0f) {
                npc.cycleVisitMeleeTimer = 0.6f;
                --npc.cycleVisitShotsRemaining;
            }
        } else {
            npc.cycleVisitMeleeTimer = 0.6f;
        }
        const bool currentUsable = curDef && isAttackCapable(*curDef) &&
            ammoReady(npc.body.equippedWeaponId) &&
            npc.cycleVisitShotsRemaining > 0;
        bool needSwitch = npc.cycleWeapon.empty() ||
            npc.cycleWeapon != npc.body.equippedWeaponId || !currentUsable;

        // A fresh cycle normally starts at the authored first weapon (the
        // shotgun example). If the actor already holds that weapon, start the
        // visit instead of switching away from it.
        if (needSwitch && npc.cycleWeapon.empty() && currentUsable) {
            std::string firstReady;
            for (const std::string& wid : order) {
                const WeaponDefinition* d = defFor(wid);
                if (!d || !isAttackCapable(*d) || !ammoReady(wid)) continue;
                firstReady = wid;
                break;
            }
            if (firstReady == npc.body.equippedWeaponId) {
                beginVisit(npc.body.equippedWeaponId);
                needSwitch = false;
            }
        }

        if (needSwitch) {
            const char* reason = npc.cycleWeapon.empty() ? "cycle_start" :
                (npc.cycleVisitShotsRemaining <= 0 ? "visit_complete" :
                 (!curDef || !isAttackCapable(*curDef) ? "unsupported" :
                  !ammoReady(npc.body.equippedWeaponId) ? "empty" : "not_equipped"));
            std::string next;
            mimita_npc_behavior::WeaponChoiceV1 choice{};
            choice.version = mimita_npc_behavior::ABI_VERSION;
            choice.structSize = sizeof(choice);
            choice.actorId = npc.id;
            choice.tick = 0;
            choice.mode = mimita_npc_behavior::WEAPON_CHOICE_CYCLE;
            choice.flags = static_cast<std::uint32_t>(
                mimita_npc_behavior::WEAPON_CHOICE_HAS_TARGET);
            if (npc.cycleWeapon.empty()) {
                choice.flags |= static_cast<std::uint32_t>(
                    mimita_npc_behavior::WEAPON_CHOICE_CYCLE_EMPTY);
            }
            if (currentUsable) {
                choice.flags |= static_cast<std::uint32_t>(
                    mimita_npc_behavior::WEAPON_CHOICE_CURRENT_USABLE);
            }
            choice.currentVisitShotsRemaining =
                (std::uint32_t)std::max(0, npc.cycleVisitShotsRemaining);
            choice.targetDistance = npc.sensors.targetDistance;

            std::int32_t currentIndex = -1;
            std::int32_t firstReady = -1;
            for (std::size_t i = 0;
                 i < order.size() &&
                 choice.candidateCount <
                     mimita_npc_behavior::MAX_WEAPON_CANDIDATES;
                 ++i) {
                const std::string& wid = order[i];
                const WeaponDefinition* d = defFor(wid);
                if (!d) continue;
                mimita_npc_behavior::WeaponCandidateV1& c =
                    choice.candidates[choice.candidateCount];
                std::strncpy(c.id, wid.c_str(), sizeof(c.id) - 1);
                c.id[sizeof(c.id) - 1] = '\0';
                c.behaviorType = static_cast<std::uint32_t>(d->behaviorType);
                c.magazineSize = (std::uint32_t)std::max(0, d->magazineSize);
                auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
                const int ammo = it != npc.body.weaponRuntimeState().runtimes.end()
                    ? it->second.currentAmmo : 0;
                const int reserve = it != npc.body.weaponRuntimeState().runtimes.end()
                    ? it->second.reserveAmmo : 0;
                const bool reloading = it != npc.body.weaponRuntimeState().runtimes.end() &&
                    it->second.isReloading;
                c.currentAmmo = (std::uint32_t)std::max(0, ammo);
                c.reserveAmmo = (std::uint32_t)std::max(0, reserve);
                c.isReloading = reloading ? 1u : 0u;
                c.attackCapable = isAttackCapable(*d) ? 1u : 0u;
                c.ammoReady = ammoReady(wid) ? 1u : 0u;
                c.usable = (c.attackCapable && c.ammoReady) ? 1u : 0u;
                c.visitShots = (std::uint32_t)std::max(1, visitCountFor(*d));
                c.damage = d->damage;
                c.pelletCount = (std::uint32_t)std::max(0, d->pelletCount);
                c.effectiveRange = weaponSelectionRangeOf(*d);
                c.projectileSpeed = d->projectileSpeed;
                if (wid == npc.body.equippedWeaponId)
                    currentIndex = (std::int32_t)choice.candidateCount;
                if (firstReady < 0 && c.usable)
                    firstReady = (std::int32_t)choice.candidateCount;
                choice.cycleOrder[choice.cycleOrderCount] =
                    (std::int32_t)choice.candidateCount;
                ++choice.cycleOrderCount;
                ++choice.candidateCount;
            }
            choice.currentIndex = currentIndex;
            choice.firstReadyIndex = firstReady;

            const bool moduleCycle =
                ModuleHost::instance().npcWeaponChoice(&choice) &&
                choice.outUseModule != 0;
            if (moduleCycle) {
                if (!choice.outKeepCurrent && choice.outIndex >= 0 &&
                    choice.outIndex < (std::int32_t)choice.candidateCount) {
                    next = choice.candidates[choice.outIndex].id;
                }
                logModuleWeaponChoice(npc, choice,
                    next.empty() ? npc.body.equippedWeaponId : next);
            } else {
                size_t start = 0;
                const auto currentIt = std::find(order.begin(), order.end(),
                                                 npc.body.equippedWeaponId);
                if (currentIt != order.end())
                    start = (size_t)(currentIt - order.begin()) + 1;
                if (npc.cycleWeapon.empty())
                    start = 0;  // fresh cycle starts at the authored first weapon
                for (size_t i = 0; i < order.size(); ++i) {
                    const std::string& wid = order[(start + i) % order.size()];
                    if (wid == npc.body.equippedWeaponId) continue;
                    const WeaponDefinition* d = defFor(wid);
                    if (!d || !isAttackCapable(*d) || !ammoReady(wid)) continue;
                    next = wid;
                    break;
                }
            }
            if (!next.empty()) {
                const float delayMin = npc.behavior.weaponSwitchDelayMin >= 0.0f
                    ? npc.behavior.weaponSwitchDelayMin : cfg.switchCooldown;
                const float delayMax = npc.behavior.weaponSwitchDelayMax >= 0.0f
                    ? std::max(delayMin, npc.behavior.weaponSwitchDelayMax)
                    : std::max(delayMin, cfg.switchCooldown);
                const std::string previous = npc.body.equippedWeaponId;
                if (npcSwitchWeapon(npc, next)) {
                    npc.weaponSwitchCooldown =
                        delayMin + random01(npc.rngState) * (delayMax - delayMin);
                    beginVisit(next);
                    finishVisit(reason, previous, next);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcCombat, StructuredLevel::Important,
                        "npc.weapon-switched", std::to_string(npc.id), "weapon_cycle",
                        (uint32_t)(npc.sensors.time * 60.0f),
                        nlohmann::json{
                            {"actor", npc.id}, {"team", npc.body.matchTeam},
                            {"profile", npc.behaviorProfileId},
                            {"weapon", next}, {"previous_weapon", previous},
                            {"target_distance", npc.sensors.targetDistance},
                            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            } else if (curDef && isAttackCapable(*curDef) &&
                       ammoReady(npc.body.equippedWeaponId) &&
                       npc.cycleWeapon != npc.body.equippedWeaponId) {
                // No other ready weapon: keep firing the current one.
                beginVisit(npc.body.equippedWeaponId);
            }
        }
        // The cycle owns switching while a target exists. The legacy/scored
        // distance switch below is skipped.
    }
    else if (!cycleEnabled && npc.sensors.hasTarget &&
             npc.weaponSwitchCooldown <= 0.0f)
    {
        // Legacy/scored weapon switching: preserve existing behavior for
        // profiles that do not author a weapon cycle.
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        const std::vector<std::string>& loadout =
            npc.loadoutOverride.empty() ? cfg.weaponLoadout : npc.loadoutOverride;
        float dist = npc.sensors.targetDistance;
        std::string bestWeapon = npc.body.equippedWeaponId;

        // Force weapon mode: always use the specified weapon. A role loadout
        // override ignores the global forceWeapon so roles stay authoritative.
        if (npc.loadoutOverride.empty() && !cfg.forceWeapon.empty()) {
            bestWeapon = cfg.forceWeapon;
        } else {
            mimita_npc_behavior::WeaponChoiceV1 choice{};
            choice.version = mimita_npc_behavior::ABI_VERSION;
            choice.structSize = sizeof(choice);
            choice.actorId = npc.id;
            choice.tick = 0;
            choice.mode = npc.behavior.active
                ? mimita_npc_behavior::WEAPON_CHOICE_SCORED
                : mimita_npc_behavior::WEAPON_CHOICE_LEGACY;
            choice.flags = static_cast<std::uint32_t>(
                mimita_npc_behavior::WEAPON_CHOICE_HAS_TARGET);
            choice.targetDistance = dist;
            choice.healthFraction = (float)npc.body.currentHp /
                (float)std::max(1, npc.body.maxHp);
            choice.rangeBias = npc.behavior.weaponRangeBias;
            choice.damageBias = npc.behavior.weaponDamageBias;
            choice.safetyBias = npc.behavior.weaponSafetyBias;
            choice.switchThreshold = npc.behavior.weaponSwitchThreshold;
            choice.closeSwitchDist = cfg.closeSwitchDist;
            choice.farSwitchDist = cfg.farSwitchDist;

            std::int32_t currentIndex = -1;
            std::int32_t firstReady = -1;
            const auto& registry = WeaponRegistry::instance();
            for (std::size_t i = 0;
                 i < loadout.size() &&
                 choice.candidateCount <
                     mimita_npc_behavior::MAX_WEAPON_CANDIDATES;
                 ++i) {
                const WeaponDefinition* d = registry.get(loadout[i]);
                if (!d) continue;
                mimita_npc_behavior::WeaponCandidateV1& c =
                    choice.candidates[choice.candidateCount];
                std::strncpy(c.id, loadout[i].c_str(), sizeof(c.id) - 1);
                c.id[sizeof(c.id) - 1] = '\0';
                c.behaviorType = static_cast<std::uint32_t>(d->behaviorType);
                c.magazineSize = (std::uint32_t)std::max(0, d->magazineSize);
                auto it = npc.body.weaponRuntimeState().runtimes.find(loadout[i]);
                const int ammo = it != npc.body.weaponRuntimeState().runtimes.end()
                    ? it->second.currentAmmo : 0;
                const int reserve = it != npc.body.weaponRuntimeState().runtimes.end()
                    ? it->second.reserveAmmo : 0;
                const bool reloading = it != npc.body.weaponRuntimeState().runtimes.end() &&
                    it->second.isReloading;
                c.currentAmmo = (std::uint32_t)std::max(0, ammo);
                c.reserveAmmo = (std::uint32_t)std::max(0, reserve);
                c.isReloading = reloading ? 1u : 0u;
                c.attackCapable = 1;
                c.ammoReady = ammo > 0 ? 1u : 0u;
                c.usable = (ammo > 0 || reserve > 0 || reloading) ? 1u : 0u;
                c.damage = d->damage;
                c.pelletCount = (std::uint32_t)std::max(0, d->pelletCount);
                c.effectiveRange = weaponSelectionRangeOf(*d);
                c.projectileSpeed = d->projectileSpeed;
                if (loadout[i] == npc.body.equippedWeaponId)
                    currentIndex = (std::int32_t)choice.candidateCount;
                if (firstReady < 0 && c.ammoReady && c.usable)
                    firstReady = (std::int32_t)choice.candidateCount;
                ++choice.candidateCount;
            }
            choice.currentIndex = currentIndex;
            choice.firstReadyIndex = firstReady;

            const bool moduleChoice =
                ModuleHost::instance().npcWeaponChoice(&choice) &&
                choice.outUseModule != 0;
            if (moduleChoice) {
                if (choice.outKeepCurrent) {
                    bestWeapon = npc.body.equippedWeaponId;
                } else if (choice.outIndex >= 0 &&
                           choice.outIndex <
                               (std::int32_t)choice.candidateCount) {
                    bestWeapon = choice.candidates[choice.outIndex].id;
                } else {
                    bestWeapon = npc.body.equippedWeaponId;
                }
                logModuleWeaponChoice(npc, choice, bestWeapon);
            } else if (npc.behavior.active) {
            // Scored weapon selection from existing weapon metadata plus the
            // behavior profile weights. Ammo/legality remain authoritative.
            const NpcBehaviorTuning& b = npc.behavior;
            auto weaponScore = [&](const WeaponDefinition& def) {
                const float effRange = weaponSelectionRangeOf(def);
                const float rangeFit = 1.0f - glm::clamp(
                    std::fabs(effRange - dist) / std::max(effRange, 1.0f), 0.0f, 1.0f);
                const float burst = def.damage * (float)std::max(1, def.pelletCount);
                if (b.fastestKillWeapon) {
                    // Expected burst damage per second, with a small range fit
                    // so a melee weapon is not chosen across the room. Ammo,
                    // reload, and cooldown stay authoritative.
                    const float fireDelay = std::max(0.02f, def.fireDelay);
                    const float dps = burst / fireDelay;
                    return dps * 0.01f + rangeFit * 0.05f;
                }
                const float damageUtility = glm::clamp(burst / 80.0f, 0.0f, 1.0f);
                float safety = glm::clamp(effRange / 80.0f, 0.0f, 1.0f);
                if (def.behaviorType == WeaponBehaviorType::RocketLauncher ||
                    def.behaviorType == WeaponBehaviorType::GrenadeLauncher ||
                    def.behaviorType == WeaponBehaviorType::Projectile)
                    safety *= 0.5f;
                else if (def.behaviorType == WeaponBehaviorType::Melee ||
                         def.behaviorType == WeaponBehaviorType::Swordsword)
                    safety = 0.05f;
                return rangeFit * b.weaponRangeBias
                     + damageUtility * b.weaponDamageBias
                     + safety * b.weaponSafetyBias;
            };
            auto usable = [&](const std::string& wid) {
                auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
                if (it == npc.body.weaponRuntimeState().runtimes.end()) return false;
                const auto& rt = it->second;
                return rt.currentAmmo > 0 || rt.reserveAmmo > 0 || rt.isReloading;
            };

            const WeaponDefinition* curDef =
                WeaponRegistry::instance().get(npc.body.equippedWeaponId);
            const float currentScore = curDef ? weaponScore(*curDef) : -1e30f;

            float bestScore = -1e30f;
            for (const auto& wid : loadout) {
                if (!usable(wid)) continue;
                const WeaponDefinition* d = WeaponRegistry::instance().get(wid);
                if (!d) continue;
                const float s = weaponScore(*d);
                if (s > bestScore) { bestScore = s; bestWeapon = wid; }
            }
            // Keep the current weapon unless a candidate is clearly better.
            if (curDef && usable(npc.body.equippedWeaponId) &&
                bestWeapon != npc.body.equippedWeaponId &&
                bestScore <= currentScore + b.weaponSwitchThreshold)
                bestWeapon = npc.body.equippedWeaponId;
        } else {
            // Legacy distance-based switching (unchanged without a profile).
            // Check ammo: if current weapon is empty, force a switch
            auto curIt = npc.body.weaponRuntimeState().runtimes.find(npc.body.equippedWeaponId);
            bool currentEmpty = curIt != npc.body.weaponRuntimeState().runtimes.end()
                && curIt->second.currentAmmo <= 0 && !curIt->second.isReloading;

            if (currentEmpty) {
                for (const auto& wid : loadout) {
                    auto wit = npc.body.weaponRuntimeState().runtimes.find(wid);
                    if (wit != npc.body.weaponRuntimeState().runtimes.end() && wit->second.currentAmmo > 0) {
                        bestWeapon = wid;
                        break;
                    }
                }
            } else if (dist < cfg.closeSwitchDist) {
                for (const auto& wid : loadout) {
                    if (wid == "shotgun") {
                        auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
                        if (it != npc.body.weaponRuntimeState().runtimes.end() && it->second.currentAmmo > 0)
                            bestWeapon = wid;
                        break;
                    }
                }
            } else if (dist > cfg.farSwitchDist) {
                for (const auto& wid : loadout) {
                    if (wid == "rocket_launcher" || wid == "grenade_launcher") {
                        auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
                        if (it != npc.body.weaponRuntimeState().runtimes.end() && it->second.currentAmmo > 0) {
                            bestWeapon = wid;
                            break;
                        }
                    }
                }
            } else {
                for (const auto& wid : loadout) {
                    if (wid == "revolver") {
                        auto it = npc.body.weaponRuntimeState().runtimes.find(wid);
                        if (it != npc.body.weaponRuntimeState().runtimes.end() && it->second.currentAmmo > 0)
                            bestWeapon = wid;
                        break;
                    }
                }
            }
        }
        }

        if (bestWeapon != npc.body.equippedWeaponId) {
            const std::string previousWeapon = npc.body.equippedWeaponId;
            const std::string switched = bestWeapon;
            npcSwitchWeapon(npc, bestWeapon);
            npc.weaponSwitchCooldown = cfg.switchCooldown;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcCombat, StructuredLevel::Important,
                "npc.weapon-switched", std::to_string(npc.id), "weapon_switch",
                (uint32_t)(npc.sensors.time * 60.0f),
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"weapon", switched},
                    {"previous_weapon", previousWeapon},
                    {"target_distance", dist},
                    {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
            const WeaponDefinition* switchedDef = WeaponRegistry::instance().get(switched);
            if (switchedDef && switchedDef->behaviorType == WeaponBehaviorType::GrenadeLauncher) {
                npc.lastLoggedGrenadeWeapon = switched;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                    "npc.grenade-equipped", std::to_string(npc.id), "weapon_switch",
                    (uint32_t)(npc.sensors.time * 60.0f),
                    nlohmann::json{{"actor", npc.id}, {"team", npc.body.matchTeam},
                                   {"weapon", switched}, {"previous_weapon", previousWeapon},
                                   {"target_distance", dist}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    bool wantDownDash = npc.utility.shouldDownDash;
    if (!ModuleHost::instance().npcBehaviorLoaded() &&
        npc.utilityContext.downDashOpportunity)
        wantDownDash = random01(npc.rngState) <
            npc.utilityContext.downDashChance;
    bool bhopChosen = false;
    bool slopeChosen = false;

    // Panic/freeze on hit: gated by hitReactionEnabled config
    if (npc.hitReactionTimer > 0.0f)
    {
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        if (cfg.hitReactionEnabled) {
            npc.stateMachine.currentState = NpcState::Recover;
            npc.stateMachine.recoverTimer = npc.hitReactionTimer * cfg.hitReactionDurationScale;
            npc.stateMachine.nextDecisionTime = std::min(npc.stateMachine.nextDecisionTime,
                npc.hitReactionTimer * cfg.hitReactionDurationScale + 0.1f);
        }
    }

    if (npc.trainingMode != 2) {
        if (npc.trainingMode == 0) {
            npc.stateMachine.currentState = NpcState::Idle;
            npc.stateMachine.nextDecisionTime = 2.0f;
        } else if (npc.trainingMode == 1) {
            npc.stateMachine.currentState = NpcState::Retreat;
            npc.stateMachine.retreatTimer = 0.0f;
            npc.stateMachine.nextDecisionTime = 0.3f;
        }
    } else {
        if (npc.stateMachine.nextDecisionTime <= 0.0f)
        {
            Perf::ScopedTimer _decTimer("NpcSecondDecision");
            const auto npcPickStart = std::chrono::steady_clock::now();
            NpcState oldState = npc.stateMachine.currentState;
            NpcState newState = pickNextState(npc);

            bool moduleActorActive = false;
            float moduleMinT = 0.0f;
            float moduleMaxT = 0.0f;
            {
                mimita_npc_behavior::ActorStateV1 actor{};
                actor.version = mimita_npc_behavior::ABI_VERSION;
                actor.structSize = sizeof(actor);
                actor.tick = static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
                actor.actorId = npc.id;
                actor.hasTarget = npc.sensors.hasTarget ? 1u : 0u;
                actor.targetVisible = npc.sensors.hasTarget ? 1u : 0u;
                actor.targetRemembered =
                    (!npc.sensors.hasTarget && npc.targetMemory.hasMemory)
                        ? 1u : 0u;
                actor.currentState = static_cast<std::uint32_t>(newState);
                actor.trainingMode = static_cast<std::uint32_t>(npc.trainingMode);
                actor.onGround = npc.sensors.touchFloor ? 1u : 0u;
                actor.weaponReady = 1u;
                actor.attackCooldownReady = npc.attackCooldown <= 0.0f ? 1u : 0u;
                actor.difficulty01 = difficulty01(npc.difficulty);
                actor.healthFraction = npc.body.maxHp > 0
                    ? static_cast<float>(npc.body.currentHp) /
                      static_cast<float>(npc.body.maxHp)
                    : 1.0f;
                actor.aggression = npc.tuning.aggression;
                actor.preferredRange = npc.behavior.active
                    ? npc.behavior.preferredRange : 0.0f;
                actor.selfPos[0] = npc.body.pos.x;
                actor.selfPos[1] = npc.body.pos.y;
                actor.selfPos[2] = npc.body.pos.z;
                actor.selfVel[0] = npc.sensors.selfVel.x;
                actor.selfVel[1] = npc.sensors.selfVel.y;
                actor.selfVel[2] = npc.sensors.selfVel.z;
                actor.targetPos[0] = npc.sensors.targetPos.x;
                actor.targetPos[1] = npc.sensors.targetPos.y;
                actor.targetPos[2] = npc.sensors.targetPos.z;
                actor.targetVel[0] = npc.sensors.targetVel.x;
                actor.targetVel[1] = npc.sensors.targetVel.y;
                actor.targetVel[2] = npc.sensors.targetVel.z;
                actor.lastKnownPos[0] = npc.targetMemory.lastKnownPosition.x;
                actor.lastKnownPos[1] = npc.targetMemory.lastKnownPosition.y;
                actor.lastKnownPos[2] = npc.targetMemory.lastKnownPosition.z;
                actor.targetDistance = npc.sensors.targetDistance;
                actor.stateTimer = npc.stateMachine.stateTimer;
                actor.nextDecisionTime = npc.stateMachine.nextDecisionTime;
                if (ModuleHost::instance().npcActorState(&actor) &&
                    actor.outUseModule) {
                    moduleActorActive = true;
                    newState = static_cast<NpcState>(actor.outState);
                    moduleMinT = actor.outMinTime;
                    moduleMaxT = actor.outMaxTime;
                    npc.moduleDecisionActive = true;
                    npc.moduleAttack = actor.outAttack != 0;
                    npc.moduleJump = actor.outJump != 0;
                    npc.moduleDash = actor.outDash != 0;
                    npc.moduleMoveDir = glm::vec3(actor.outMoveDir[0],
                                                  actor.outMoveDir[1],
                                                  actor.outMoveDir[2]);
                }
            }

            if (newState == NpcState::Retreat && oldState != NpcState::Retreat)
                npc.stateMachine.retreatTimer = 0.0f;

            if (newState == NpcState::Recover)
                npc.stateMachine.recoverTimer = 0.2f + random01(npc.rngState) * 0.3f;

            if (newState == NpcState::Circle && oldState != NpcState::Circle)
            {
                npc.stateMachine.orbitSwapTimer = 0.1f + random01(npc.rngState) * 1.5f;
                glm::vec3 otherPos;
                float nearest;
                { Perf::ScopedTimer _t("NpcNearestOther"); nearest = nearestOtherNpc(npc.body.pos, npc.id, otherPos); }
                if (nearest < 8.0f)
                {
                    glm::vec2 toOther(otherPos.x - npc.body.pos.x, otherPos.y - npc.body.pos.y);
                    glm::vec2 toTarget(npc.sensors.targetPos.x - npc.body.pos.x, npc.sensors.targetPos.y - npc.body.pos.y);
                    float cross = toTarget.x * toOther.y - toTarget.y * toOther.x;
                    npc.stateMachine.orbitDirection = cross > 0.0f ? 1.0f : -1.0f;
                }
                else
                {
                    npc.stateMachine.orbitDirection = random01(npc.rngState) < 0.5f ? 1.0f : -1.0f;
                }
                npc.stateMachine.orbitDistance = 1.0f + random01(npc.rngState) * 9.0f;
            }

            if (newState == NpcState::Strafe && oldState != NpcState::Strafe)
            {
                glm::vec3 otherPos;
                float nearest;
                { Perf::ScopedTimer _t("NpcNearestOther"); nearest = nearestOtherNpc(npc.body.pos, npc.id, otherPos); }
                if (nearest < 8.0f)
                {
                    glm::vec2 toOther(otherPos.x - npc.body.pos.x, otherPos.y - npc.body.pos.y);
                    glm::vec2 toTarget(npc.sensors.targetPos.x - npc.body.pos.x, npc.sensors.targetPos.y - npc.body.pos.y);
                    float cross = toTarget.x * toOther.y - toTarget.y * toOther.x;
                    npc.stateMachine.strafeDirection = cross > 0.0f ? -1.0f : 1.0f;
                }
                else
                {
                    npc.stateMachine.strafeDirection = random01(npc.rngState) < 0.5f ? 1.0f : -1.0f;
                }
                npc.stateMachine.strafeSwapTimer = 0.3f + random01(npc.rngState) * 2.0f;
            }

            logStateChange(npc, oldState, newState);
            npc.stateMachine.previousState = oldState;
            npc.stateMachine.currentState = newState;
            npc.stateMachine.stateTimer = 0.0f;

            const float timingDifficulty = difficulty01(npc.difficulty);
            mimita_npc_behavior::StateTimingV1 timing{};
            timing.version = mimita_npc_behavior::ABI_VERSION;
            timing.structSize = sizeof(timing);
            timing.tick = static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
            timing.state = static_cast<std::uint32_t>(newState);
            timing.difficulty01 = timingDifficulty;
            float minT;
            float maxT;
            if (moduleActorActive) {
                minT = moduleMinT;
                maxT = moduleMaxT;
            } else if (ModuleHost::instance().npcStateTiming(&timing)) {
                minT = timing.outMinTime;
                maxT = timing.outMaxTime;
            } else {
                minT = stateMinTime(newState, timingDifficulty);
                maxT = stateMaxTime(newState, timingDifficulty);
            }
            npc.stateMachine.nextDecisionTime = minT + random01(npc.rngState) * (maxT - minT);
            npcPickMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - npcPickStart).count();
        }
    }

    npcEarlyDecisionMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcEarlyDecisionStart).count();

    const auto& npcDifficulty = NpcDifficultyConfig::instance().settings();
    // Pre-gather collision triangles once for local navigation checks.
    // The radius follows the configurable wall search distance.
    glm::vec3 gatherCenter = npc.body.pos + glm::vec3(0.0f, 0.0f, 0.5f);
    // The gather radius must cover the search lookahead so the planner can see
    // open space ahead, not just the immediate wall-avoid range.
    const float navigationGatherDistance = std::max({
        3.0f, npcDifficulty.wallSearchDistance + 0.5f,
        npcDifficulty.searchLookahead * 2.0f + 1.5f });
    AABB localBounds{gatherCenter - glm::vec3(navigationGatherDistance), gatherCenter + glm::vec3(navigationGatherDistance)};
    static thread_local std::vector<int> nearCandidates;
    nearCandidates.clear();
        const auto npcGatherStart = std::chrono::steady_clock::now();
        appendChunkTrianglesForAABB(world, localBounds, 0.0f, nearCandidates, "npcNearCandidates");
        npcGatherMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcGatherStart).count();

    // ── Movement commitment (single forward/pursuit direction owner) ────
    // Resolve the behavior-profile tuning once, then evaluate the commitment
    // before the state machine builds its direction, so Patrol and pursuit both
    // steer along one committed direction instead of re-deciding every tick.
    MovementCommitmentSettings commitmentSettings;
    {
        const NpcBehaviorTuning& b = npc.behavior;
        commitmentSettings.repathIntervalSeconds = b.repathIntervalSeconds;
        commitmentSettings.goalMoveThresholdMeters = b.goalMoveThresholdMeters;
        commitmentSettings.enabled = b.commitmentEnabled;
        commitmentSettings.directionCommitSeconds = b.commitmentDirectionSeconds;
        commitmentSettings.progressCheckSeconds = b.commitmentProgressCheckSeconds;
        commitmentSettings.minimumProgressMeters = b.commitmentMinimumProgressMeters;
        commitmentSettings.candidateDistanceMeters = b.commitmentCandidateDistanceMeters;
        commitmentSettings.allowReverse = b.commitmentAllowReverse;
        commitmentSettings.avoidRecentPath = b.commitmentAvoidRecentPath;
        commitmentSettings.recentPathAvoidRadius = b.commitmentRecentPathAvoidRadius;
        commitmentSettings.visibleEnemyAllowsCombatMovement =
            b.commitmentVisibleEnemyAllowsCombatMovement;
        commitmentSettings.forwardBias = b.commitmentForwardBias;
        commitmentSettings.targetProgressBias = b.commitmentTargetProgressBias;
        commitmentSettings.openDistanceBias = b.commitmentOpenDistanceBias;
        commitmentSettings.reversePenalty = b.commitmentReversePenalty;
        commitmentSettings.travelTargetDistanceMeters = b.travelTargetDistanceMeters;
        commitmentSettings.travelTargetReachedMeters = b.travelTargetReachedMeters;
        // config/npc-difficulty.json is the live, global knob file; its
        // movement/navigation values override the per-profile defaults so the
        // whole squad can be retuned while the game runs.
        const NpcDifficultySettings& diff = NpcDifficultyConfig::instance().settings();
        commitmentSettings.travelTargetDistanceMeters = diff.exploreDistanceMeters;
        commitmentSettings.travelTargetHoldSeconds = diff.exploreHoldSeconds;
        commitmentSettings.travelTargetMinProgressMeters = diff.exploreMinProgressMeters;
        commitmentSettings.useNavGraph = diff.useNavGraph;
        commitmentSettings.areaEscapeRadiusMeters = diff.areaEscapeRadiusMeters;
        commitmentSettings.areaEscapeSeconds = diff.areaEscapeSeconds;
        commitmentSettings.areaEscapeHoldSeconds = diff.areaEscapeHoldSeconds;
    }
    {
        const glm::vec3 committedPlanar(npc.navigator.committedDirection.x,
                                        npc.navigator.committedDirection.y, 0.0f);
        const glm::vec3 facingPlanar(npc.currentFacing.x, npc.currentFacing.y, 0.0f);
        const glm::vec3 forwardDir = (npc.navigator.commitmentActive &&
                                      glm::length(committedPlanar) > 0.001f)
            ? glm::normalize(committedPlanar)
            : (glm::length(facingPlanar) > 0.001f
                ? glm::normalize(facingPlanar) : glm::vec3(1.0f, 0.0f, 0.0f));
        // The committed direction must follow the CURRENT goal, not the old
        // heading. Previously only combat pursuit supplied a target direction,
        // so a newly selected objective/focus could be ignored for the whole
        // 10 s commit window.
        glm::vec3 targetPoint{0.0f};
        bool haveTargetPoint = false;
        switch (npc.utility.currentGoal) {
            case UtilityGoalKind::MoveToObjective:
            case UtilityGoalKind::RetakeSite:
            case UtilityGoalKind::RotateToSite:
            case UtilityGoalKind::DefendSite:
            case UtilityGoalKind::PlantObjective:
            case UtilityGoalKind::DefuseObjective:
                if (npc.utilityContext.objectiveKnown) {
                    targetPoint = npc.utilityContext.objectivePos;
                    haveTargetPoint = true;
                }
                break;
            case UtilityGoalKind::FocusTarget:
                if (npc.utilityContext.squadSlotKnown) {
                    targetPoint = npc.utilityContext.squadSlot;
                    haveTargetPoint = true;
                } else if (npc.utilityContext.focusKnown) {
                    targetPoint = npc.utilityContext.focusPos;
                    haveTargetPoint = true;
                }
                break;
            case UtilityGoalKind::HuntArea:
                if (npc.utilityContext.enemyAreaKnown) {
                    targetPoint = npc.utilityContext.enemyAreaPos;
                    haveTargetPoint = true;
                }
                break;
            default:
                break;
        }
        if (!haveTargetPoint && !npc.sensors.hasTarget &&
            (npc.stateMachine.currentState == NpcState::Chase ||
             npc.stateMachine.pursuitSearchActive ||
             npc.stateMachine.currentState == NpcState::Recover ||
             npc.targetMemory.hasMemory)) {
            targetPoint = npc.targetMemory.hasMemory
                ? npc.targetMemory.lastKnownPosition : npc.stateMachine.lastKnownTarget;
            haveTargetPoint = true;
        }
        glm::vec3 targetDir{0.0f};
        if (haveTargetPoint) {
            targetDir = glm::vec3(targetPoint.x - npc.body.pos.x,
                                  targetPoint.y - npc.body.pos.y, 0.0f);
        }
        const auto npcCommitStart = std::chrono::steady_clock::now();
        const NpcCommitmentUpdate cu = npc.navigator.updateCommitment(
            npc, forwardDir, targetDir, npc.sensors.hasTarget, world, nearCandidates,
            commitmentSettings, safeDt, npc.sensors.time, npcDifficulty.searchMemorySeconds);
        npcCommitMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcCommitStart).count();
        emitCommitmentEvents(npc, cu, commitmentSettings);
    }

    // Local-area trap escape: if the actor has been pacing inside a small area
    // for too long, commit to a single breakout direction. This maximizes net
    // movement instead of the forward/back oscillation at a wall or mid-slope.
    const glm::vec3 areaEscapeDir = npc.navigator.updateAreaEscape(
        npc, world, nearCandidates, commitmentSettings, safeDt, npc.sensors.time,
        npcDifficulty.searchMemorySeconds, npc.sensors.hasTarget);

    glm::vec3 moveDir;
    bool jump, dash, attack;
    bool inMirrorPhase = false;

    // Mirror movement cycle: alternate between normal AI and replaying player inputs
    const auto& mirrorCfg = NpcDifficultyConfig::instance().settings();
    if (mirrorCfg.mirrorMovementEnabled && npc.sensors.hasTarget)
    {
        float cycleDuration = mirrorCfg.mirrorNormalDuration + mirrorCfg.mirrorReplayDuration;
        float phaseTime = std::fmod(npc.mirrorCycleTimer, cycleDuration);
        inMirrorPhase = phaseTime >= mirrorCfg.mirrorNormalDuration;
        npc.mirrorPhaseActive = inMirrorPhase;

        if (inMirrorPhase)
        {
            float mirrorPhaseTime = phaseTime - mirrorCfg.mirrorNormalDuration;
            float targetTime = currentTime - mirrorCfg.mirrorHistorySeconds + mirrorPhaseTime;
            const PlayerMovementEvent* evt = findPlayerEvent(targetTime);

            if (evt)
            {
                moveDir = glm::vec3(evt->moveDir, 0.0f);
                jump = mirrorCfg.mirrorJumpEnabled && evt->jumped;
                dash = mirrorCfg.mirrorDashEnabled && evt->dashed;
                attack = false; // don't force attack from mirror
                if (mirrorCfg.mirrorKeepAimingAtTarget)
                    npc.facingTargetMode = true;
            }
            else
            {
                inMirrorPhase = false;
            }
        }
    }

    // Search-memory sampling + generic no-progress watchdog. The recent-path
    // rings and the committed direction live in the navigator now; this only
    // feeds them and forces a recommit when progress stops. Both run in every
    // state so a chasing NPC also breaks out of a local minimum.
    {
        auto& sm = npc.stateMachine;
        const float now = npc.sensors.time;

        sm.patrolSnapshotTimer -= safeDt;
        if (sm.patrolSnapshotTimer <= 0.0f)
        {
            sm.patrolSnapshotTimer = npcDifficulty.searchSnapshotSeconds;
            bool record = npc.navigator.recentVisitedCount == 0;
            if (!record) {
                const int last = (npc.navigator.recentVisitedHead - 1 + NpcNavigator::kRecentMax)
                                 % NpcNavigator::kRecentMax;
                record = glm::length(glm::vec2(
                    npc.body.pos.x - npc.navigator.recentVisited[last].pos.x,
                    npc.body.pos.y - npc.navigator.recentVisited[last].pos.y)) > 0.5f;
            }
            if (record)
                npc.navigator.pushVisited(npc.body.pos, now);
        }

        const float progress = glm::length(glm::vec2(
            npc.body.pos.x - sm.patrolLastProgressPos.x,
            npc.body.pos.y - sm.patrolLastProgressPos.y));
        if (progress > 0.5f) {
            sm.patrolLastProgressPos = npc.body.pos;
            sm.patrolNoProgressTimer = 0.0f;
        } else if (npc.body.ground.onGround && glm::length(npc.lastMoveInput) > 0.1f) {
            sm.patrolNoProgressTimer += safeDt;
        }

        if (sm.patrolNoProgressTimer > npcDifficulty.searchNoProgressSeconds)
        {
            npc.navigator.pushBlocked(npc.body.pos, now);
            if (sm.currentState != NpcState::Patrol && !inMirrorPhase)
            {
                // Break the local ram with a temporary lateral correction. The
                // long-range commitment remains intact; this is not a new goal.
                glm::vec3 base = glm::length(npc.lastMoveInput) > 0.1f
                    ? glm::normalize(glm::vec3(npc.lastMoveInput.x, npc.lastMoveInput.y, 0.0f))
                    : (glm::length(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f)) > 0.001f
                        ? glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f))
                        : glm::vec3(1.0f, 0.0f, 0.0f));
                const glm::vec3 side{-base.y, base.x, 0.0f};
                const glm::vec3 detour = npc.navigator.chooseBestOpenDirection(
                    npc, side, glm::vec3(0.0f), world, nearCandidates,
                    commitmentSettings, now, npcDifficulty.searchMemorySeconds);
                if (glm::length(detour) > 0.001f) {
                    npc.navigator.startLocalCorrection(detour, 1.0f);
                }
            }
            sm.patrolNoProgressTimer = 0.0f;
            sm.patrolLastProgressPos = npc.body.pos;
        }
    }

    if (!inMirrorPhase)
    {
        computeStateMovement(npc, moveDir, jump, dash, attack, safeDt);
    }

    // Hot actor-state boundary: when the module opted in this tick, its
    // movement/attack decision replaces the legacy state output. The navigator
    // may still refine the route (host mechanism) after this point.
    if (npc.moduleDecisionActive)
    {
        moveDir = npc.moduleMoveDir;
        jump = npc.moduleJump;
        dash = npc.moduleDash;
        attack = npc.moduleAttack;
        npc.moduleDecisionActive = false;
    }

    // ── Goal -> navigation -> movement ──────────────────────────────
    // The navigator turns the brain's abstract goal into a cached route and a
    // steering direction. It only overrides the tactical direction while a
    // multi-node route is active, so local strafing/circling is preserved when
    // no detour is needed. Movement execution still flows through the same
    // situational checks, buildInputState, and shared kernel below.
    const MovementConfig* navMovement =
        RoleMovementCache::instance().get(npc.movementProfileId);
    if (!navMovement)
        navMovement = NpcDifficultyConfig::instance().npcMovementConfig();

    // Actor-preset policy (null = legacy brain). It gates the special movement
    // decisions below without adding any Counter-Strike-specific branch.
    const NpcMovementPolicy* policy = activeMovementPolicy(npc);
    NpcJumpReason jumpReason = NpcJumpReason::None;

    // Generic executor selection. Every actor uses the same shared Sandbox
    // movement executor by default. If the actor preset has a navigation block,
    // the shared executor must honor it; this changes route-planning settings,
    // not the movement implementation. The direct executor still disables
    // surface planning explicitly.
    const NpcMovementExecutor executor = activeMovementExecutor(npc);
    npc.lastMovementExecutor = executor;
    const NpcNavigationSettings* navSettings = nullptr;
    NpcNavigationSettings directSettings;
    if (executor == NpcMovementExecutor::SandboxShared ||
        executor == NpcMovementExecutor::SurfaceNavigation) {
        navSettings = activeNavigationSettings(npc);
    } else if (executor == NpcMovementExecutor::Direct) {
        directSettings.configured = true;
        directSettings.mode = "direct";
        navSettings = &directSettings;
    }

    const char* replanReasonThisTick = nullptr;
    bool navHasPathThisTick = false;
    // R-PAYLOAD-LUAU-NAV-01: a script goal owns navigation; native navigation
    // still computes the route, but the script's destination remains
    // authoritative even while a combat target exists.
    const bool scriptPolicyOwned = npc.scriptGoalTicks > 0;
    if (!inMirrorPhase)
    {
        // R-NPC-GOAL-01: one arbitration point. A mode-owned objective remains
        // authoritative when explicitly set. Otherwise the live script goal
        // wins over the native goal mapping until its bounded duration expires
        // or the shared arrival test succeeds.
        NpcGoal navGoal;
        int goalSource = 0;
        std::uint64_t goalDecision = 0;
        const char* goalScriptHash = "";
        ScriptGoalTrace& goalTrace = scriptGoalTrace(npc.id);
        if (context.hasGoalOverride)
        {
            navGoal = context.goalOverride;
            goalSource = 2;
            if (npc.scriptGoalTicks > 0 && goalTrace.outcomePending &&
                !goalTrace.preempted)
            {
                emitScriptGoalOutcome(npc, "preempted", "mode_goal_override");
            }
        }
        else if (npc.scriptGoalTicks > 0)
        {
            navGoal = npc.scriptGoal;
            goalSource = 1;
            goalDecision = goalTrace.decisionId;
            goalScriptHash = goalTrace.sourceHash.c_str();
            --npc.scriptGoalTicks;
            const bool arrived =
                npc.scriptGoal.kind == NpcGoalKind::ReachPosition &&
                npcArrivedAtGoal3D(
                    npc.body.pos, npc.scriptGoal.targetPos,
                    npc.scriptGoal.tolerance,
                    npc.behavior.techniques.navigation.goalArrivalVerticalM);
            if (arrived)
            {
                // R-NPC-GOAL-01: report arrival once; keep the authored goal
                // committed until its bounded lifetime ends, a new goal
                // replaces it, or the script clears it, so native chase
                // movement cannot carry the actor away immediately.
                if (goalTrace.outcomePending)
                    emitScriptGoalOutcome(npc, "reached",
                                          "arrived_within_tolerance");
            }
            else if (npc.scriptGoalTicks == 0 && goalTrace.outcomePending)
            {
                emitScriptGoalOutcome(npc, "expired", "duration_elapsed");
            }
        }
        else
        {
            navGoal = makeNavGoal(npc);
        }
        emitGoalChangedEvent(npc, navGoal, goalSource, goalDecision,
                             goalScriptHash);
        const auto npcNavStart = std::chrono::steady_clock::now();
        const bool replanThisTick = !context.staggerThinking ||
            context.thinkingDue ||
            !npc.hasStaggeredNavResult;
        if (replanThisTick) {
            ++npcNavigationRuns;
            npc.staggeredNavResult = npc.navigator.update(
                npc, navGoal, world, navMovement,
                accumulatedThinkingDt, navSettings, policy,
                &commitmentSettings, this);
            npc.hasStaggeredNavResult = true;
        } else ++npcNavigationSkipped;
        // Ledge guard: an actor walking on a surface must not steer off an
        // exposed edge into a void. Ordinary drops (route height delta below
        // -1.5) stay exempt because they land somewhere; a drop with no landing
        // surface at all is a void drop and is guarded like an exposed edge.
        // Gap traversals remain exempt. The probe scales with speed so a fast
        // actor is caught before it leaves the floor. This is a movement
        // constraint, not a collision query replacement.
        const bool intendedDrop = npc.staggeredNavResult.heightDelta <= -1.5f;
        // A route whose next node is higher than this actor's body is an ascent
        // (step/ramp/jump link), not a walk toward an exposed edge. Guarding it
        // as a ledge rejected every steering option and returned a zero heading.
        // 1.5 m matches the navigator's waypoint arrival band.
        const bool risingRoute =
            npc.staggeredNavResult.heightDelta > 1.5f;
        bool voidDrop = false;
        if (intendedDrop && !npc.staggeredNavResult.hasGap &&
            glm::length(npc.staggeredNavResult.dir) > 0.01f)
        {
            const glm::vec3 dropDir = glm::normalize(npc.staggeredNavResult.dir);
            const float dropProbe = std::clamp(
                1.2f + glm::length(glm::vec2(npc.body.vel.x, npc.body.vel.y)) * 0.10f,
                1.2f, 4.0f);
            const glm::vec3 dropProbePos = npc.body.pos + dropDir * dropProbe;
            // 40 world units is deeper than any supported drop height; no
            // surface within it means the route would walk into the void.
            const float landingZ = NpcNavigation::groundHeightAt(
                world, dropProbePos, 40.0f, 0.35f);
            voidDrop = landingZ <= -1.0e5f;
        }
        if (!risingRoute && npc.sensors.touchFloor &&
            !npc.staggeredNavResult.hasGap &&
            !npc.body.movementState().ladder.attached &&
            npc.staggeredNavResult.capability != NavCapability::Ladder &&
            (!intendedDrop || voidDrop) &&
            glm::length(npc.staggeredNavResult.dir) > 0.01f)
        {

            const glm::vec3 dir = glm::normalize(npc.staggeredNavResult.dir);
            const float planarSpeed = glm::length(
                glm::vec2(npc.body.vel.x, npc.body.vel.y));
            const float probe = std::clamp(1.2f + planarSpeed * 0.10f,
                                           1.2f, 4.0f);
            auto floorAhead = [&](const glm::vec3& d) {
                const glm::vec3 p = npc.body.pos + d * probe;
                const float floorZ = NpcNavigation::groundHeightAt(
                    world, p, 2.0f, 0.35f);
                return floorZ > -1.0e5f && floorZ >= npc.body.pos.z - 2.0f;
            };
            if (!floorAhead(dir))
            {
                glm::vec3 chosen(0.0f);
                for (float angleDeg : {35.0f, -35.0f, 70.0f, -70.0f,
                                       110.0f, -110.0f})
                {
                    const float r = glm::radians(angleDeg);
                    const glm::vec3 d(
                        std::cos(r) * dir.x - std::sin(r) * dir.y,
                        std::sin(r) * dir.x + std::cos(r) * dir.y, 0.0f);
                    if (floorAhead(d)) { chosen = d; break; }
                }
                npc.staggeredNavResult.dir = chosen;
                if (glm::length(chosen) < 0.01f)
                {
                    // No adjacent floor in any probe direction. Never leave the
                    // actor at zero input: zero movement also disables the
                    // stuck/progress detector, so the roster froze here. Use the
                    // shared unstuck chooser as a bounded recovery instead
                    // (0.5 s correction; the normal plan retries after it).
                    chosen = NpcNavigation::unstuckDirection(
                        npc, npc.rngState, world);
                    if (glm::length(chosen) > 0.01f)
                    {
                        npc.staggeredNavResult.dir = chosen;
                        npc.navigator.startLocalCorrection(chosen, 0.5f);
                    }
                    else
                    {
                        npc.staggeredNavResult.blocked = true;
                    }
                }
                static thread_local auto sLastLedgeLog =
                    std::chrono::steady_clock::time_point{};
                const auto nowLedge = std::chrono::steady_clock::now();
                if (nowLedge - sLastLedgeLog >= std::chrono::seconds(1))
                {
                    sLastLedgeLog = nowLedge;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement,
                        // Important, not Verbose: npc_movement is configured at
                        // important in config/debuglogger.json, so a Verbose
                        // event never reaches events.jsonl and the ledge guard
                        // acceptance clause could not be evidenced. The 1 Hz
                        // thread-local bound above keeps this bounded.
                        StructuredLevel::Important, "npc.ledge-guard",
                        std::to_string(npc.id),
                        "exposed edge rejected a steering direction",
                        static_cast<uint32_t>(npc.sensors.time * 60.0f),
                        {{"actor", npc.id},
                         {"team", npc.body.matchTeam},
                         {"probe_m", probe},
                         {"dir", {dir.x, dir.y}},
                         {"chosen_dir", {chosen.x, chosen.y}},
                         {"pos", {npc.body.pos.x, npc.body.pos.y,
                                  npc.body.pos.z}},
                         {"velocity", {npc.body.vel.x, npc.body.vel.y,
                                        npc.body.vel.z}}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
        }
        NpcNavResult& mutableNav = npc.staggeredNavResult;
        bool objectivePlanFallback = false;
        bool objectivePlanAttempted = false;
        glm::vec3 objectivePlanDirection{0.0f};
        const char* objectivePlanDirectionSource = "none";
        const bool objectiveTravelGoal =
            npc.utility.currentGoal == UtilityGoalKind::MoveToObjective ||
            npc.utility.currentGoal == UtilityGoalKind::PlantObjective ||
            npc.utility.currentGoal == UtilityGoalKind::DefuseObjective ||
            npc.utility.currentGoal == UtilityGoalKind::RetakeSite ||
            npc.utility.currentGoal == UtilityGoalKind::RotateToSite ||
            npc.utility.currentGoal == UtilityGoalKind::DefendSite;
        if (replanThisTick && mutableNav.planFailed && !npc.sensors.hasTarget &&
            objectiveTravelGoal) {
            const glm::vec3 toGoal(mutableNav.destination.x - npc.body.pos.x,
                                   mutableNav.destination.y - npc.body.pos.y, 0.0f);
            if (glm::length(toGoal) > 0.1f) {
                objectivePlanAttempted = true;
                const glm::vec3 committedPlanar(
                    npc.navigator.committedDirection.x,
                    npc.navigator.committedDirection.y, 0.0f);
                const glm::vec3 toGoalPlanar(toGoal.x, toGoal.y, 0.0f);
                const bool commitmentStillAdvancesObjective =
                    npc.navigator.commitmentActive &&
                    !npc.navigator.commitmentProgressFailed &&
                    !npc.movementStuckEpisodeActive &&
                    !npc.navigator.areaEscapeActive &&
                    npc.stateMachine.stuckTimer <= 0.0f &&
                    glm::length(committedPlanar) > 0.1f &&
                    glm::length(toGoalPlanar) > 0.1f &&
                    glm::dot(glm::normalize(committedPlanar),
                             glm::normalize(toGoalPlanar)) > 0.25f;
                if (commitmentStillAdvancesObjective) {
                    objectivePlanDirection = npc.navigator.committedDirection;
                    objectivePlanDirectionSource = "movement_commitment";
                } else {
                    objectivePlanDirection = npc.navigator.chooseBestOpenDirection(
                        npc, toGoal, toGoal, world, nearCandidates, commitmentSettings,
                        npc.sensors.time,
                        NpcDifficultyConfig::instance().settings().searchMemorySeconds);
                    objectivePlanDirectionSource = "open_direction";
                    if (glm::length(objectivePlanDirection) > 0.1f)
                        npc.navigator.startLocalCorrection(objectivePlanDirection, 1.0f);
                }
                if (glm::length(objectivePlanDirection) > 0.1f) {
                    mutableNav.dir = objectivePlanDirection;
                    mutableNav.blocked = false;
                    mutableNav.detour = true;
                    objectivePlanFallback = true;
                }
            }
        }
        const NpcNavResult& nav = mutableNav;
        npcNavigatorMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcNavStart).count();
        emitNavPlanEvents(npc, nav, navSettings);
        const uint32_t navFailureEventTick = (uint32_t)(npc.sensors.time * 60.0f);
        if (objectivePlanAttempted && npc.lastNavFailureTick == navFailureEventTick) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav-objective-fallback", std::to_string(npc.id),
                objectivePlanFallback ? "open direction applied"
                                      : "no open direction found",
                navFailureEventTick,
                nlohmann::json{{"actor", npc.id},
                               {"goal_kind", (int)npc.utility.currentGoal},
                               {"failure_reason", nav.replanReason
                                    ? nav.replanReason : "failed"},
                               {"applied", objectivePlanFallback},
                               {"direction_source", objectivePlanDirectionSource},
                               {"destination", {nav.destination.x,
                                                 nav.destination.y,
                                                 nav.destination.z}},
                               {"direction", {objectivePlanDirection.x,
                                               objectivePlanDirection.y}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        replanReasonThisTick = nav.replanReason;
        // While a route is being followed toward a non-visible goal, recovery
        // jumps are harmful: in the air the actor's control is too weak to turn,
        // so it orbits the waypoint. Jumps stay available for legal navigation
        // links (trav.jump) and for combat.
        navHasPathThisTick = nav.hasPath && (!npc.sensors.hasTarget || scriptPolicyOwned);
        const NpcTraversalStep trav =
            npc.traversal.update(npc, nav, navMovement, safeDt);
        // Traversal steers when following a detour route or performing a
        // non-walk traversal; otherwise the tactical direction is preserved.
        const bool traversalSteers = nav.detour ||
            (trav.active && trav.type != TraversalType::Walk);
        if (trav.active && traversalSteers &&
            glm::length(trav.direction) > 0.01f)
            moveDir = trav.direction;
        // No visible enemy: the navigator owns non-combat steering whenever it
        // has a valid target, INCLUDING a zero direction (arrived, stop). This
        // makes the route authoritative and stops the actor running past its
        // objective; combat and local wall-avoid keep priority.
        if ((!npc.sensors.hasTarget || scriptPolicyOwned) && nav.valid)
            moveDir = nav.dir;
        // Failed plans have no valid route, but the objective fallback still
        // selected a concrete open direction. Feed it to movement instead of
        // leaving the previous patrol/commitment heading in control.
        if (objectivePlanFallback)
            moveDir = nav.dir;
        // A blocked route owns the steering: turn/hold from the navigator, and
        // never let traversal launch a jump/dash into the confirmed obstacle.
        if (nav.blocked)
        {
            moveDir = nav.dir;
        }
        else
        {
            if (trav.jump && npc.sensors.touchFloor)
            {
                jump = true;
                jumpReason = NpcJumpReason::Navigation;
            }
            if (trav.dash && navMovement && navMovement->dashEnabled)
                dash = true;
            if (trav.downDash && navMovement && navMovement->downDashEnabled)
                wantDownDash = true;
            if (trav.rocketJump && npc.sensors.touchFloor &&
                npc.rocketJumpCooldown <= 0.0f)
            {
                // A rocket jump is legal movement: arm the launcher from the
                // loadout for this launch, then let the normal weapon choice
                // pick the best combat weapon again next tick. The launch is
                // spread per actor by the traversal so a spawn wave does not
                // fire one synchronized volley.
                std::string rocketId;
                if (npcFindRocketJumpWeapon(npc, rocketId))
                {
                    if (npc.body.equippedWeaponId != rocketId)
                        npcSwitchWeapon(npc, rocketId);
                    auto rt = npc.body.weaponRuntimeState().runtimes.find(rocketId);
                    if (rt != npc.body.weaponRuntimeState().runtimes.end())
                        rt->second.isReloading = false;
                    npc.rocketJumpRequested = true;
                }
            }
        }
    }

    // Situational jump: only a real obstacle ahead justifies it. A stuck actor
    // may also hop to escape a local pocket. This recovery BYPASSES the actor
    // policy on purpose: a policy actor (e.g. Counter-Strike) that spawns facing
    // a wall must still be able to leave it. The policy is still enforced for
    // the jump reason at the bottom of this function via
    // npcPolicyAllowsJump(), so a preset that forbids obstacle jumps never
    // receives one.
    // A hop is only justified when the actor is actually stuck (no progress).
    // A moving actor that merely senses a wall ahead must turn or repath, not
    // hop on every cooldown; that produced constant jumping at walls.
    if (npc.sensors.touchFloor && !jump && npc.jumpCooldown <= 0.0f &&
        !navHasPathThisTick && !npc.navigator.areaEscapeActive &&
        !npc.body.movementState().ladder.attached &&
        npc.staggeredNavResult.capability != NavCapability::Ladder &&
        glm::length(moveDir) > 0.1f && NpcNavigation::isStuck(npc))
    {
        jump = true;
        jumpReason = NpcJumpReason::Obstacle;
    }

    // Low-obstacle hop: a leg-high blocker that the torso clears (a crate, a low
    // ledge, a lip that catches the legs). This is a deliberate traversal, not
    // an arbitrary recovery, so it applies even while following a route. A tall
    // wall blocks both the leg and torso rays and is correctly rejected.
    {
        const NpcDifficultySettings& hopCfg = NpcDifficultyConfig::instance().settings();
        if (!jump && hopCfg.lowObstacleJumpEnabled && npc.sensors.touchFloor &&
            npc.jumpCooldown <= 0.0f && glm::length(moveDir) > 0.1f &&
            !npc.body.movementState().ladder.attached &&
            npc.staggeredNavResult.capability != NavCapability::Ladder &&
            NpcNavigation::lowObstacleAhead(npc, moveDir, world,
                hopCfg.lowObstacleProbe, hopCfg.lowObstacleLowOffset,
                hopCfg.lowObstacleHighOffset, nearCandidates))
        {
            jump = true;
            jumpReason = NpcJumpReason::Obstacle;
        }
    }

    // Wall climb. A climbable wall is normal movement, including while a
    // route is being followed: jump on the wall and keep steering into it so
    // the shared contact reset can chain the climb. Airborne orbit risk is
    // bounded by the wall probe and the moveDir requirement.
    if (npc.sensors.touchFloor && !jump &&
        !npc.navigator.areaEscapeActive && glm::length(moveDir) > 0.1f &&
        !npc.body.movementState().ladder.attached &&
        npc.staggeredNavResult.capability != NavCapability::Ladder)
    {
        glm::vec3 wallNormal;
        if (NpcNavigation::isClimbableWall(npc, moveDir, world, wallNormal, nearCandidates))
        {
            jump = true;
            jumpReason = NpcJumpReason::Climbable;
            static thread_local auto sLastWallJumpLog =
                std::chrono::steady_clock::time_point{};
            const auto wallNow = std::chrono::steady_clock::now();
            if (wallNow - sLastWallJumpLog >= std::chrono::seconds(1)) {
                sLastWallJumpLog = wallNow;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.wall-jump", std::to_string(npc.id),
                    "climbable wall jump",
                    static_cast<uint32_t>(npc.sensors.time * 60.0f),
                    nlohmann::json{{"actor", npc.id},
                                   {"team", npc.body.matchTeam},
                                   {"wall_normal", {wallNormal.x, wallNormal.y,
                                                    wallNormal.z}},
                                   {"z", npc.body.pos.z},
                                   {"nav_has_path", navHasPathThisTick}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    // LOS is owned by perception (senseWorld), which uses the same shared ray
    // trace; cachedLoSBlocked is kept in sync there. Dash and combat decisions
    // reuse it instead of tracing a second time.

    // Decision phase marks are unconditional prefixes of decision_ms: nav ends
    // at the dash divide, dash ends at the cover divide. Keeping them inside
    // the dash/cover branches made them zero whenever the branch did not run,
    // which read as "no cost" for the expensive first half of the block.
    npcDecisionNavMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcSlowMark).count();

    // Situational dash (skip LOS gather when dash is on cooldown). A policy
    // only permits a dash for an explicit reason: attacking or escaping (the
    // navigator owns the navigation-gap dash via the traversal step above).
    if (!dash && npc.sensors.hasTarget && npc.dashCooldown <= 0.0f)
    {
        bool dashAllowed = true;
        if (policy)
        {
            const NpcState st = npc.stateMachine.currentState;
            NpcDashReason reason = NpcDashReason::None;
            if (st == NpcState::Advance || st == NpcState::Attack || st == NpcState::Chase)
                reason = NpcDashReason::Attack;
            else if (st == NpcState::Retreat)
                reason = NpcDashReason::Escape;
            const auto dashPolicyStart = std::chrono::steady_clock::now();
            dashAllowed = npcPolicyAllowsDash(*policy, reason);
            npcDashPolicyMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - dashPolicyStart).count();
        }
        if (dashAllowed)
        {
            bool targetCanSee = !npc.cachedLoSBlocked;
            const auto dashShouldStart = std::chrono::steady_clock::now();
            dash = shouldDash(npc, difficulty01(npc.difficulty), npc.sensors.targetDistance, cachedWeaponDef, targetCanSee);
            npcDashShouldMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - dashShouldStart).count();
        }
    }

    // Fun Counter Strike objective rush: allow profile-tuned dash requests on
    // a known route when no enemy is visible. Shared ability availability and
    // cooldown still decide whether a requested dash can execute.
    const bool safeObjectiveRushRoute = npc.staggeredNavResult.valid &&
        npc.staggeredNavResult.hasPath && !npc.staggeredNavResult.planFailed &&
        !npc.staggeredNavResult.blocked && !npc.movementStuckEpisodeActive &&
        !npc.body.movementState().ladder.attached &&
        npc.staggeredNavResult.capability != NavCapability::Ladder &&
        !NpcNavigation::isStuck(npc) && npc.stateMachine.stuckTimer <= 0.0f &&
        !npc.navigator.localCorrectionActive &&
        !npc.navigator.areaEscapeActive && !npc.navigator.backtrackActive &&
        glm::length(moveDir) > 0.1f;
    const bool objectiveRushNoEnemy = npc.behavior.active &&
        npc.behavior.objectiveRush && npc.utilityContext.objectiveKnown &&
        !npc.sensors.hasTarget;
    // Module and traversal requests are evaluated earlier. In FCS, a blind
    // objective dash is only safe while following a live, unblocked route;
    // stale module/traversal requests must not launch the actor into a corner.
    if (objectiveRushNoEnemy && !safeObjectiveRushRoute)
        dash = false;
    if (!dash && safeObjectiveRushRoute &&
        npc.behavior.active && npc.behavior.objectiveRush &&
        npc.utilityContext.objectiveKnown && !npc.sensors.hasTarget &&
        npc.dashCooldown <= 0.0f && npc.body.dash.dashAvailable) {
        const auto dashShouldStart = std::chrono::steady_clock::now();
        dash = shouldDash(npc, difficulty01(npc.difficulty),
                          npc.sensors.targetDistance, cachedWeaponDef, false);
        npcDashShouldMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - dashShouldStart).count();
    }

    // Ultra TDM squad rush: no objective, so dash toward the shared focus or
    // distributed squad slot when the route is safe and the target is far.
    const bool squadRushNoEnemy = npc.behavior.active &&
        npc.behavior.dashToTarget && !npc.sensors.hasTarget &&
        (npc.utilityContext.focusKnown || npc.utilityContext.squadSlotKnown);
    if (!dash && squadRushNoEnemy && safeObjectiveRushRoute &&
        npc.dashCooldown <= 0.0f && npc.body.dash.dashAvailable) {
        const glm::vec3 goal = npc.utilityContext.focusKnown
            ? npc.utilityContext.focusPos
            : npc.utilityContext.squadSlot;
        const glm::vec2 planar(goal.x - npc.body.pos.x,
                               goal.y - npc.body.pos.y);
        const float chance = npc.behavior.dashChance >= 0.0f
            ? npc.behavior.dashChance : 1.0f;
        if (glm::length(planar) > 10.0f &&
            random01(npc.rngState) < std::clamp(chance, 0.0f, 1.0f))
            dash = true;
    }

    // Cover seeking
    npcDecisionDashMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcSlowMark).count();
    if (npc.sensors.hasTarget && glm::length(moveDir) > 0.001f)
    {
        bool wantsCover = npc.stateMachine.currentState == NpcState::Recover;
        if (!wantsCover)
        {
            const float coverThreshold = policy ? policy->retreatHealthFraction : 0.4f;
            wantsCover = npcHealthFraction(npc.body.currentHp, npc.body.maxHp) < coverThreshold;
        }
        if (!wantsCover)
        {
            const auto& rt = npc.body.weaponRuntimeState().runtimes.find(npc.body.equippedWeaponId);
            wantsCover = rt != npc.body.weaponRuntimeState().runtimes.end() && rt->second.isReloading;
        }

        if (wantsCover)
        {
            glm::vec3 coverDir = NpcNavigation::findCoverDirection(npc, npc.sensors.targetPos, world);
            if (glm::length(coverDir) > 0.001f)
            {
                float coverBlend = 0.5f;
                moveDir = glm::normalize(moveDir + coverDir * coverBlend);
            }
        }

        // A local correction temporarily steers around an obstacle while the
        // navigator keeps the same long-range commitment. Return to the main
        // direction as soon as it is open again; never turn the correction into
        // a new patrol goal.
        if (npc.navigator.localCorrectionActive)
        {
            const glm::vec3 correction = npc.navigator.localCorrectionDirection;
            const bool correctionBlocked = NpcNavigation::obstacleInDirection(
                npc, correction, npcDifficulty.wallCastDistance, world, nearCandidates);
            const bool commitmentOpen = npc.navigator.commitmentActive &&
                glm::length(npc.navigator.committedDirection) > 0.001f &&
                !NpcNavigation::obstacleInDirection(
                    npc, npc.navigator.committedDirection,
                    npcDifficulty.wallCastDistance, world, nearCandidates);
            if (commitmentOpen || correctionBlocked)
            {
                npc.navigator.clearLocalCorrection();
            }
            else
            {
                moveDir = correction;
            }
        }
    }

    if (npc.bombTagActive)
    {
        if (npc.bombTagHasBomb)
        {
            glm::vec3 toTarget = npc.bombTagChaseTarget - npc.body.pos;
            float dist = glm::length(toTarget);
            if (dist > 0.5f)
            {
                moveDir = toTarget / dist;
                jump = dist > 2.0f && npc.body.pos.z < npc.bombTagChaseTarget.z - 0.5f;
                attack = false;
                dash = dist > 4.0f && npc.dashCooldown <= 0.0f;
            }
            npc.sensors.hasTarget = true;
            npc.sensors.targetPos = npc.bombTagChaseTarget;
        }
        else
        {
            glm::vec3 fromTarget = npc.body.pos - npc.bombTagFleeFrom;
            float dist = glm::length(fromTarget);
            if (dist > 0.1f)
            {
                moveDir = fromTarget / dist;
                if (dist < 3.0f && npc.dashCooldown <= 0.0f)
                    dash = true;
            }
            if (dist < 8.0f)
                npc.sensors.hasTarget = true;
        }
    }

    // No-progress recovery can override the tactical direction for a short
    // window so the actor physically leaves the spot it is stuck on.
    if (!inMirrorPhase && npc.stateMachine.patrolForcedDetourTicks > 0)
    {
        moveDir = npc.stateMachine.patrolForcedDetourDir;
        --npc.stateMachine.patrolForcedDetourTicks;
    }

    npcDecisionMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcSlowMark).count();
    npcSlowMark = std::chrono::steady_clock::now();
    {
        Perf::ScopedTimer _pathTimer("NpcPathfinding");
        if (glm::length(moveDir) > 0.001f)
        {
            const auto& navCfg = NpcDifficultyConfig::instance().settings();
            const glm::vec3 requestedDir = moveDir;
            // On a ladder route the shared ladder runtime owns the face snap
            // and climb; wall avoidance/turning must not pull the actor off
            // the ladder plane or launch an obstacle jump.
            const bool ladderSteering =
                npc.body.movementState().ladder.attached ||
                npc.staggeredNavResult.capability == NavCapability::Ladder;
            // Objective travel has no visible target, so the combat-only
            // correction consumer below does not run. Keep following the
            // navigator's saved local correction here; otherwise the route
            // direction is restored next tick and can repeatedly point into
            // the same corner.
            const bool requestedBlocked = !ladderSteering &&
                navCfg.wallAvoidanceEnabled &&
                NpcNavigation::obstacleInDirection(
                    npc, requestedDir, navCfg.wallCastDistance, world, nearCandidates);
            if (!npc.sensors.hasTarget && npc.navigator.localCorrectionActive) {
                const glm::vec3 correction = npc.navigator.localCorrectionDirection;
                const bool correctionOpen = glm::length(correction) > 0.01f &&
                    !NpcNavigation::obstacleInDirection(
                        npc, correction, navCfg.wallCastDistance, world, nearCandidates);
                if (correctionOpen && requestedBlocked) {
                    moveDir = correction;
                } else {
                    // Resume corridor following as soon as its original
                    // direction opens; do not hold a stale side step.
                    npc.navigator.clearLocalCorrection();
                }
            }
            const glm::vec3 steeringBefore = moveDir;
            if (!ladderSteering)
                moveDir = NpcNavigation::wallAvoidDirection(npc, moveDir, world, nearCandidates);

            if (requestedBlocked)
            {
                // Log wall avoidance only when it actually changed the requested
                // direction and only when the adjusted direction is new, so a
                // sustained wall does not produce a record every tick.
                const glm::vec3 adjusted(moveDir.x, moveDir.y, 0.0f);
                const bool changedByAvoid =
                    glm::length(glm::vec3(moveDir.x - steeringBefore.x,
                                          moveDir.y - steeringBefore.y, 0.0f)) > 0.05f;
                if (changedByAvoid && glm::length(adjusted) > 0.001f) {
                    const glm::vec3 adjustedN = glm::normalize(adjusted);
                    const bool newAvoidDir = glm::length(npc.lastWallAvoidDir) < 0.001f ||
                        glm::dot(adjustedN, npc.lastWallAvoidDir) < 0.99f;
                    npc.lastWallAvoidDir = adjustedN;
                    if (npc.movementStuckEpisodeActive)
                        ++npc.movementStuckWallAvoidCount;
                    npc.navigator.startLocalCorrection(adjustedN, 1.0f);
                    if (!npc.sensors.hasTarget && npc.navigator.localCorrectionActive)
                        moveDir = npc.navigator.localCorrectionDirection;
                    if (newAvoidDir) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement, StructuredLevel::Verbose,
                            "npc.wall-avoid", std::to_string(npc.id), "wall_ahead",
                            (uint32_t)(npc.sensors.time * 60.0f),
                            nlohmann::json{
                                {"actor", npc.id},
                                {"team", npc.body.matchTeam},
                                {"profile", npc.behaviorProfileId},
                                {"preset", npc.actorPresetId},
                                {"state", npcStateName(npc.stateMachine.currentState)},
                                {"requested_dir", {requestedDir.x, requestedDir.y}},
                                {"adjusted_dir", {adjustedN.x, adjustedN.y}},
                                {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }

                const bool stillBlocked = NpcNavigation::obstacleInDirection(
                    npc, moveDir, navCfg.wallCastDistance, world, nearCandidates);
                // Even after the local turn the goal direction is still walled
                // off. Back away and repath. This escape BYPASSES the actor
                // policy on purpose: a policy actor (e.g. Counter-Strike) that
                // spawns in a wall pocket must still be able to leave it. The
                // policy's blocked_behavior still shapes the steering above
                // (turn vs hold); only this physical escape is unconditional.
                if (stillBlocked && navCfg.wallBacktrackEnabled)
                {
                    // Emit the diagnostic once per backtrack episode, not once
                    // per tick: while the actor cannot make progress it re-asks
                    // for the same escape every tick, and an unthrottled event
                    // would flood events.jsonl. A new episode begins only after
                    // the previous backtrack finished.
                    const bool newBacktrackEpisode = !npc.navigator.backtrackActive;
                    npc.navigator.startBacktrack(
                        requestedDir,
                        navCfg.wallBacktrackDistance,
                        navCfg.wallBacktrackDuration);
                    moveDir = -glm::normalize(glm::vec3(
                        requestedDir.x, requestedDir.y, 0.0f));
                    // Canonical append-only diagnostic: read
                    // logs/<date>/<run>/events.jsonl while the exe runs.
                    if (newBacktrackEpisode)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement, StructuredLevel::Important,
                            "npc.wall-escape", std::to_string(npc.id), "backtrack",
                            (uint32_t)(npc.sensors.time * 60.0f),
                            nlohmann::json{
                                {"actor", npc.id},
                                {"preset", npc.actorPresetId},
                                {"team", npc.body.matchTeam},
                                {"policy", policy ? policy->blockedBehavior : "none"},
                                {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                                {"blocked_dir", {requestedDir.x, requestedDir.y}}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
            else
            {
                npc.lastWallAvoidDir = glm::vec3(0.0f);
            }
        }

        // A low-speed tick alone is not a wall stuck state. Combat circling,
        // turning, slope contact, and a single slow tick can all look "stuck"
        // to the one-tick displacement test. Start an episode only when a
        // static side-world contact is present; once started, keep the existing
        // timer/recovery continuity until it clears.
        bool staticWallContact = false;
        for (uint8_t ci = 0; ci < npc.body.movementState().movementContacts.count; ++ci) {
            const MovementContact& contact = npc.body.movementState().movementContacts.items[ci];
            if (contact.source != MovementContactSource::StaticWorld)
                continue;
            if (std::fabs(contact.normal.z) >= 0.5f)
                continue;
            if (glm::length(glm::vec2(contact.normal.x, contact.normal.y)) < 0.1f)
                continue;
            staticWallContact = true;
            break;
        }
        const bool stuckNow = NpcNavigation::isStuck(npc) &&
            (staticWallContact || npc.stateMachine.stuckTimer > 0.0f);
        if (stuckNow)
        {
            if (!npc.wasStuck)
            {
                // Rising edge: the actor is grounded, trying to move, and not
                // progressing. One record per stuck episode.
                npc.movementStuckEpisodeActive = true;
                npc.movementStuckClearTimer = 0.0f;
                npc.movementStuckWallAvoidCount = 0;
                npc.movementStuckRecoveryCount = 0;
                npc.movementStuckJumpCount = 0;
                npc.movementStuckEpisodeStartPos = npc.body.pos;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Verbose,
                    "npc.stuck", std::to_string(npc.id), "stuck_detected",
                    (uint32_t)(npc.sensors.time * 60.0f),
                    nlohmann::json{
                        {"actor", npc.id},
                        {"team", npc.body.matchTeam},
                        {"profile", npc.behaviorProfileId},
                        {"preset", npc.actorPresetId},
                        {"state", npcStateName(npc.stateMachine.currentState)},
                        {"move_input", {npc.lastMoveInput.x, npc.lastMoveInput.y}},
                        {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
                        {"support_actor_key", npc.body.collision.supportActorKey},
                        {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            npc.stateMachine.stuckTimer += safeDt;
            if (npc.stateMachine.stuckTimer > 0.3f &&
                !npc.navigator.localCorrectionActive)
            {
                // One shared recovery for every actor (policy or legacy): choose
                // the most open local direction first, then optionally jump
                // (still gated by the policy below), then request a fresh route.
                // The actor never keeps pushing the blocked direction.
                const bool objectiveRecovery = npc.behavior.active &&
                    npc.behavior.objectiveRush && !npc.sensors.hasTarget &&
                    npc.utilityContext.objectiveKnown &&
                    npc.staggeredNavResult.valid;
                glm::vec3 openDir{0.0f};
                const glm::vec3 objectiveTarget =
                    npc.staggeredNavResult.destination;
                const glm::vec3 toObjective(
                    objectiveTarget.x - npc.body.pos.x,
                    objectiveTarget.y - npc.body.pos.y, 0.0f);
                const float objectiveDistance = glm::length(toObjective);
                const char* recoveryStrategy = "random_open_direction";
                glm::vec3 contactEscapeDirection{0.0f};
                if (objectiveRecovery && objectiveDistance > 0.1f) {
                    for (const MovementContact& contact : npc.body.movementState().movementContacts) {
                        if (contact.source != MovementContactSource::StaticWorld ||
                            std::fabs(contact.normal.z) > 0.5f)
                            continue;
                        glm::vec3 normal(contact.normal.x, contact.normal.y, 0.0f);
                        if (glm::length(normal) > 0.1f)
                            contactEscapeDirection += glm::normalize(normal);
                    }
                    const bool hasContactEscape =
                        glm::length(contactEscapeDirection) > 0.1f;
                    MovementCommitmentSettings recoverySettings = commitmentSettings;
                    if (hasContactEscape) {
                        contactEscapeDirection = glm::normalize(contactEscapeDirection);
                        // Escape direction is the clear side of static contact
                        // normals. During recovery it temporarily outweighs the
                        // objective bearing that led into the corner.
                        recoverySettings.forwardBias = 20.0f;
                        recoveryStrategy = "objective_contact_escape";
                    }
                    openDir = npc.navigator.chooseBestOpenDirection(
                        npc, hasContactEscape ? contactEscapeDirection : toObjective,
                        toObjective, world, nearCandidates,
                        recoverySettings, npc.sensors.time,
                        NpcDifficultyConfig::instance().settings().searchMemorySeconds);
                    if (glm::length(openDir) > 0.1f && !hasContactEscape)
                        recoveryStrategy = "objective_progress_open_direction";
                }
                if (glm::length(openDir) <= 0.1f) {
                    openDir = NpcNavigation::unstuckDirection(
                        npc, npc.rngState, world, nearCandidates);
                    if (objectiveRecovery)
                        recoveryStrategy = "objective_boxed_in_escape";
                }
                if (glm::length(openDir) > 0.1f)
                {
                    moveDir = openDir;
                    npc.navigator.startLocalCorrection(openDir, 1.0f);
                }
                if (npc.sensors.touchFloor && npc.jumpCooldown <= 0.0f &&
                    !navHasPathThisTick && glm::length(moveDir) > 0.1f) {
                    jump = true;
                    jumpReason = NpcJumpReason::Obstacle;
                }
                npc.stateMachine.nextDecisionTime = std::min(npc.stateMachine.nextDecisionTime, 0.3f);
                std::string key = "npc-nav-stuck-" + std::to_string(npc.id);
                Debug::logThrottled(Debug::Category::NpcMovement, key.c_str(), 1.0f,
                    "[NPC NAV] actor=%u stuck=1 recovery=open_turn_repath\n", npc.id);
                // Canonical append-only diagnostic, emitted once per stuck
                // episode (the first tick the timer crosses the recovery
                // threshold). Read logs/<date>/<run>/events.jsonl live.
                if (npc.stateMachine.stuckTimer - safeDt <= 0.3f)
                {
                    ++npc.movementStuckRecoveryCount;
                    nlohmann::json contactEvidence = nlohmann::json::array();
                    for (const MovementContact& contact : npc.body.movementState().movementContacts) {
                        if (contactEvidence.size() >= 4) break;
                        contactEvidence.push_back({
                            {"source", static_cast<int>(contact.source)},
                            {"source_entity", contact.sourceEntityId},
                            {"surface_id", contact.surfaceId},
                            {"material_id", contact.materialId},
                            {"point", {contact.point.x, contact.point.y, contact.point.z}},
                            {"normal", {contact.normal.x, contact.normal.y, contact.normal.z}},
                            {"penetration", contact.penetrationDepth}});
                    }
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "npc.stuck-recovery", std::to_string(npc.id), "open_turn_repath",
                        (uint32_t)(npc.sensors.time * 60.0f),
                        nlohmann::json{
                            {"actor", npc.id},
                            {"preset", npc.actorPresetId},
                            {"team", npc.body.matchTeam},
                            {"policy", policy ? policy->blockedBehavior : "none"},
                            {"recovery_strategy", recoveryStrategy},
                            {"open_dir", {openDir.x, openDir.y}},
                            {"contact_escape_dir", {contactEscapeDirection.x,
                                                       contactEscapeDirection.y}},
                            {"objective_target", {objectiveTarget.x,
                                                   objectiveTarget.y,
                                                   objectiveTarget.z}},
                            {"move_input", {npc.lastMoveInput.x, npc.lastMoveInput.y}},
                            {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
                            {"support_actor_key", npc.body.collision.supportActorKey},
                            {"static_wall_contact", staticWallContact},
                            {"contacts", std::move(contactEvidence)},
                            {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                            {"stuck_seconds", npc.stateMachine.stuckTimer}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
        }
        else
        {
            npc.stateMachine.stuckTimer = 0.0f;
            if (npc.movementStuckEpisodeActive) {
                npc.movementStuckClearTimer += safeDt;
                if (npc.movementStuckClearTimer >= 0.5f) {
                    const glm::vec3 delta = npc.body.pos - npc.movementStuckEpisodeStartPos;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "npc.stuck-episode", std::to_string(npc.id), "recovered",
                        (uint32_t)(npc.sensors.time * 60.0f),
                        nlohmann::json{
                            {"actor", npc.id}, {"team", npc.body.matchTeam},
                            {"profile", npc.behaviorProfileId},
                            {"state", npcStateName(npc.stateMachine.currentState)},
                            {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                            {"velocity", {npc.body.vel.x, npc.body.vel.y, npc.body.vel.z}},
                            {"support_actor_key", npc.body.collision.supportActorKey},
                            {"episode_start", {npc.movementStuckEpisodeStartPos.x,
                                                npc.movementStuckEpisodeStartPos.y,
                                                npc.movementStuckEpisodeStartPos.z}},
                            {"net_displacement", glm::length(delta)},
                            {"wall_avoid_count", npc.movementStuckWallAvoidCount},
                            {"static_wall_contact", staticWallContact},
                            {"recovery_count", npc.movementStuckRecoveryCount},
                            {"jump_count", npc.movementStuckJumpCount}},
                        __FILE__, __LINE__, __FUNCTION__);
                    npc.movementStuckEpisodeActive = false;
                    npc.movementStuckClearTimer = 0.0f;
                }
            }
        }
        npc.wasStuck = stuckNow;
    }
    npcPathMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcSlowMark).count();
    npcSlowMark = std::chrono::steady_clock::now();

    // A policy jump always needs an explicit, allowed reason. This also catches
    // any jump set outside the sources above (e.g. mirror/bomb-tag) so a policy
    // actor cannot jump "just because".
    if (jump && policy && !npcPolicyAllowsJump(*policy, jumpReason))
        jump = false;

    // Elite objective-travel bhop. Hold the shared jump input for a short
    // window so the movement preset's auto-bhop chains on a clear, unblocked
    // route with no visible target. This is a legal shared input, not an
    // NPC-only jump rule. Any target, hazard, stuck episode, failed route, or
    // local correction ends the hold immediately.
    const auto& bhopTuning = npc.behavior.techniques.bhop;
    if (npc.eliteBhopTicks > 0) {
        const bool bhopInterrupted =
            (bhopTuning.requiresNoTarget && npc.sensors.hasTarget) ||
            npc.utilityContext.hazardActive ||
            npc.movementStuckEpisodeActive || npc.navigator.areaEscapeActive ||
            npc.navigator.localCorrectionActive || npc.navigator.backtrackActive ||
            (bhopTuning.requiresLiveRoute &&
             (!npc.staggeredNavResult.valid ||
              !npc.staggeredNavResult.hasPath ||
              npc.staggeredNavResult.blocked)) ||
            (policy && !npcPolicyAllowsJump(*policy, NpcJumpReason::Navigation));
        if (bhopInterrupted) {
            npc.eliteBhopTicks = 0;
        } else {
            --npc.eliteBhopTicks;
            jump = true;
            jumpReason = NpcJumpReason::Navigation;
            bhopChosen = true;
        }
    } else if (bhopTuning.enabled && npc.behavior.active &&
               (npc.behavior.objectiveRush || npc.behavior.dashToTarget ||
                npc.behavior.focusEnabled) &&
               (!bhopTuning.requiresNoTarget || !npc.sensors.hasTarget) &&
               !npc.utilityContext.hazardActive && npc.sensors.touchFloor &&
               npc.jumpCooldown <= 0.0f &&
               (!bhopTuning.requiresLiveRoute ||
                (npc.staggeredNavResult.valid &&
                 npc.staggeredNavResult.hasPath &&
                 !npc.staggeredNavResult.blocked)) &&
               !npc.movementStuckEpisodeActive &&
               !npc.navigator.areaEscapeActive &&
               !npc.navigator.localCorrectionActive &&
               !npc.navigator.backtrackActive &&
               (!policy || npcPolicyAllowsJump(*policy, NpcJumpReason::Navigation)) &&
               random01(npc.rngState) < bhopTuning.startChancePerTick) {
        const int bhopBase = bhopTuning.holdTicksMin;
        const int bhopSpan = std::max(
            0, bhopTuning.holdTicksMax - bhopTuning.holdTicksMin);
        npc.eliteBhopTicks = bhopBase + static_cast<int>(
            random01(npc.rngState) * static_cast<float>(bhopSpan));
        jump = true;
        jumpReason = NpcJumpReason::Navigation;
        bhopChosen = true;
    }

    // Bound recovery hopping (live-tunable). Without this an actor pinned
    // against geometry jumped nearly every tick.
    // Wall jumps are legal repeated contact jumps; do not gate them behind the
    // recovery-hop cooldown or a wall climb can never chain.
    if (jump && jumpReason != NpcJumpReason::Climbable)
        npc.jumpCooldown = std::max(npc.jumpCooldown,
            NpcDifficultyConfig::instance().settings().jumpCooldownSeconds);

    // Jump decision edge: keep the last emitted reason across idle ticks so a
    // repeated hop on the same obstacle does not flood events.jsonl.
    {
        const int reasonNow = (int)jumpReason;
        if (jump && npc.movementStuckEpisodeActive)
            ++npc.movementStuckJumpCount;
        if (jump && reasonNow != (int)NpcJumpReason::None &&
            reasonNow != npc.lastJumpReason) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Verbose,
                    "npc.jump", std::to_string(npc.id), jumpReasonName(jumpReason),
                    (uint32_t)(npc.sensors.time * 60.0f),
                    nlohmann::json{
                        {"actor", npc.id},
                        {"team", npc.body.matchTeam},
                        {"profile", npc.behaviorProfileId},
                        {"jump_reason", jumpReasonName(jumpReason)},
                        {"state", npcStateName(npc.stateMachine.currentState)},
                        {"on_ground", npc.sensors.touchFloor},
                        {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            npc.lastJumpReason = reasonNow;
        }
    }

    // Freeze: occasionally freeze to dodge shots / break prediction
    // (skipped when mirror phase provides its own freeze input)
    bool freeze = false;
    if (!inMirrorPhase)
    {
        if (npc.sensors.hasTarget && npc.sensors.touchFloor && npc.dashCooldown <= 0.0f
            && npc.body.freeze.freezeAvailable && npc.body.freeze.freezeTimer <= 0.0f)
        {
            const auto& cfg = NpcDifficultyConfig::instance().settings();
            freeze = random01(npc.rngState) < (0.003f * cfg.freezeChance);
        }
    }
    else if (mirrorCfg.mirrorFreezeEnabled)
    {
        // Mirror phase: check if the historical event had a freeze
        float cycleDuration = mirrorCfg.mirrorNormalDuration + mirrorCfg.mirrorReplayDuration;
        float phaseTime = std::fmod(npc.mirrorCycleTimer, cycleDuration);
        float mirrorPhaseTime = phaseTime - mirrorCfg.mirrorNormalDuration;
        float targetTime = currentTime - mirrorCfg.mirrorHistorySeconds + mirrorPhaseTime;
        const PlayerMovementEvent* evt = findPlayerEvent(targetTime);
        if (evt)
            freeze = evt->froze;
    }

    // Mirror phase: override wantDownDash from player history
    if (inMirrorPhase)
    {
        float cycleDuration = mirrorCfg.mirrorNormalDuration + mirrorCfg.mirrorReplayDuration;
        float phaseTime = std::fmod(npc.mirrorCycleTimer, cycleDuration);
        float mirrorPhaseTime = phaseTime - mirrorCfg.mirrorNormalDuration;
        float targetTime = currentTime - mirrorCfg.mirrorHistorySeconds + mirrorPhaseTime;
        const PlayerMovementEvent* evt = findPlayerEvent(targetTime);
        if (evt && mirrorCfg.mirrorDownDashEnabled)
            wantDownDash = evt->downDashed;
        else
            wantDownDash = false;
    }

    // A committed area-escape breakout owns steering for its hold: it is the one
    // thing that guarantees the actor leaves a trap instead of pacing in it.
    // Combat (a visible target) is never overridden.
    if (npc.navigator.areaEscapeActive && !npc.sensors.hasTarget &&
        glm::length(areaEscapeDir) > 0.001f)
    {
        moveDir = areaEscapeDir;
    }

    // Nearby-actor separation: keep teammates from stacking on the same
    // objective point. This is a bounded steering hint; actor-pair collision
    // remains the final contact owner.
    if (!npc.sensors.hasTarget && npc.behavior.active &&
        glm::length(moveDir) > 0.001f) {
        const float separation = npc.behavior.separationMeters > 0.0f
            ? npc.behavior.separationMeters : 1.5f;
        glm::vec3 repulse(0.0f);
        for (const Npc& other : npcs) {
            if (&other == &npc || other.body.dead || other.body.currentHp <= 0)
                continue;
            glm::vec3 delta = npc.body.pos - other.body.pos;
            delta.z = 0.0f;
            const float dist = glm::length(delta);
            if (dist > 0.01f && dist < separation)
                repulse += (delta / dist) * (separation - dist);
        }
        if (glm::length(repulse) > 0.001f) {
            moveDir = glm::normalize(
                moveDir + glm::normalize(repulse) * 0.7f);
        }
    }

    // In FCS, stuck recovery and failed objective navigation own movement.
    // Do not let combat or stale module intent add a dash impulse into the
    // corner while the navigator is trying to break out.
    const bool objectiveRecoveryOwnsDash = npc.behavior.active &&
        npc.behavior.objectiveRush &&
        (npc.movementStuckEpisodeActive || npc.navigator.areaEscapeActive ||
         npc.navigator.commitmentProgressFailed ||
         npc.stateMachine.stuckTimer > 0.0f ||
         (npc.staggeredNavResult.planFailed &&
          !npc.staggeredNavResult.hasPath));
    if (objectiveRecoveryOwnsDash)
        dash = false;

    // A designated CT defuser must travel to the bomb, not chase enemies or
    // oscillate at the interaction boundary. Use the navigator direction while
    // outside the close stop radius; stop inside it. A real hazard releases
    // the lock above.
    const bool defuseTravelLock = npc.utilityContext.planted &&
        npc.utilityContext.isDefuserId && !npc.utilityContext.hazardActive;
    if (defuseTravelLock) {
        const glm::vec3 toBomb =
            npc.utilityContext.objectivePos - npc.body.pos;
        const glm::vec2 planar(toBomb.x, toBomb.y);
        const float planarDistance = glm::length(planar);
        if (planarDistance > 2.5f) {
            glm::vec3 approach = glm::vec3(planar / planarDistance, 0.0f);
            const glm::vec3 navDir(npc.staggeredNavResult.dir.x,
                                   npc.staggeredNavResult.dir.y, 0.0f);
            if (npc.staggeredNavResult.valid &&
                glm::length(navDir) > 0.1f)
                approach = glm::normalize(navDir);
            moveDir = approach;
        } else {
            moveDir = glm::vec3(0.0f);
        }
        jump = false;
        dash = false;
        wantDownDash = false;
        freeze = false;
    } else if (!npc.utilityContext.hazardActive && npc.utilityContext.canPlant) {
        moveDir = glm::vec3(0.0f);
        jump = false;
        dash = false;
        wantDownDash = false;
        freeze = false;
    }

    // Slope launch: a grounded actor running up a 25-60 degree ramp jumps at
    // the lip. The along-ramp velocity is already in the body, so the jump
    // converts it into height and distance. Dash into the ramp when available.
    const auto& slopeTuning = npc.behavior.techniques.slopeLaunch;
    if (!npc.replayControlled && npc.behavior.active && slopeTuning.enabled &&
        npc.sensors.touchFloor && navMovement && navMovement->dashEnabled &&
        glm::length(moveDir) > 0.1f)
    {
        glm::vec3 slopeNormal(0.0f, 0.0f, 1.0f);
        float slopeZ = 0.0f;
        // The capsule center sits ~1.75 units above the feet (3.5 unit capsule),
        // so a 1.5 m downward search misses the floor. Use the capsule height
        // plus margin.
        const float slopeSearch = std::max(
            2.0f, glm::length(npc.body.getCapsule().b -
                              npc.body.getCapsule().a) + 1.5f);
        if (NpcNavigation::groundNormalAt(world, npc.body.pos, slopeSearch,
                                          0.35f, slopeNormal, slopeZ))
        {
            const glm::vec3 velH(npc.body.vel.x, npc.body.vel.y, 0.0f);
            const float speed = glm::length(velH);
            // Up-slope is opposite the horizontal part of the surface normal.
            const glm::vec3 upSlope(-slopeNormal.x, -slopeNormal.y, 0.0f);
            // The configured normal range selects valid ramps. The default
            // accepts the 5-85 degree range; 90 degrees is a wall and the
            // shared wall traversal owns that case.
            const bool ramp = slopeNormal.z > slopeTuning.minNormalZ &&
                              slopeNormal.z < slopeTuning.maxNormalZ;
            float upDot = 0.0f;
            if (speed > 0.5f && glm::length(upSlope) > 0.05f)
                upDot = glm::dot(glm::normalize(velH),
                                 glm::normalize(upSlope));
            const bool climbing = ramp && speed > 1.0f &&
                                  upDot > slopeTuning.minUpDot;
            glm::vec3 aheadNormal(0.0f, 0.0f, 1.0f);
            float aheadZ = 0.0f;
            bool lipAhead = false;
            if (climbing && glm::length(upSlope) > 0.05f) {
                lipAhead = !NpcNavigation::groundNormalAt(
                    world,
                    npc.body.pos + glm::normalize(upSlope) *
                                       slopeTuning.probeDistanceM,
                    slopeSearch, slopeTuning.probeHeightOffsetM,
                    aheadNormal, aheadZ) ||
                    aheadNormal.z > 0.98f;
            }
            // Diagnostic: one bounded sample per actor per second, so the
            // surface normal/speed/up-slope distribution on a map is visible.
            // Remove or gate once slope launch is proven.
            static thread_local std::unordered_map<uint32_t,
                std::chrono::steady_clock::time_point> sSlopeProbeTimes;
            const auto slopeProbeNow = std::chrono::steady_clock::now();
            auto& lastSlopeProbe = sSlopeProbeTimes[npc.id];
            if (slopeProbeNow - lastSlopeProbe >= std::chrono::seconds(1)) {
                lastSlopeProbe = slopeProbeNow;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement,
                    StructuredLevel::Important, "npc.slope-probe",
                    std::to_string(npc.id), "grounded surface sample",
                    static_cast<uint32_t>(npc.sensors.time * 60.0f),
                    nlohmann::json{{"actor", npc.id},
                                   {"normal_z", slopeNormal.z},
                                   {"speed", speed},
                                   {"up_dot", upDot},
                                   {"ramp", ramp},
                                   {"climbing", climbing},
                                   {"lip_ahead", lipAhead},
                                   {"z", npc.body.pos.z}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            if (climbing && speed > slopeTuning.minSpeed)
            {
                slopeChosen = true;
                if (slopeTuning.dashOnRamp && npc.body.dash.dashAvailable &&
                    npc.slopeDashCooldown <= 0.0f) {
                    dash = true;
                    npc.slopeDashCooldown = slopeTuning.dashCooldownSeconds;
                }
                // Jump on the ramp itself: the along-ramp velocity is already
                // in the body, so the jump converts it into height and
                // distance. The lip is a bonus, not a requirement; requiring it
                // meant long ramps never launched.
                if (npc.jumpCooldown <= 0.0f)
                {
                    jump = true;
                    jumpReason = NpcJumpReason::Navigation;
                    static thread_local auto sLastSlopeLog =
                        std::chrono::steady_clock::time_point{};
                    const auto slopeNow = std::chrono::steady_clock::now();
                    if (slopeNow - sLastSlopeLog >= std::chrono::seconds(1))
                    {
                        sLastSlopeLog = slopeNow;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement,
                            StructuredLevel::Important, "npc.slope-launch",
                            std::to_string(npc.id), "ramp lip launch",
                            static_cast<uint32_t>(npc.sensors.time * 60.0f),
                            nlohmann::json{
                                {"actor", npc.id},
                                {"team", npc.body.matchTeam},
                                {"speed", speed},
                                {"normal", {slopeNormal.x, slopeNormal.y,
                                            slopeNormal.z}},
                                {"lip_ahead", lipAhead},
                                {"z", npc.body.pos.z}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
    }

    // Optional tactical rocket jump. Required route launches remain owned by
    // the traversal layer; this is the configured player-like choice to spend
    // health and ammo for mobility. Health, ammo, cooldown, and hazard gates
    // stay authoritative.
    {
        const auto& rocketTuning = npc.behavior.techniques.rocketJump;
        if (!npc.rocketJumpRequested && rocketTuning.enabled &&
            rocketTuning.optionalChance > 0.0f && npc.sensors.touchFloor &&
            npc.rocketJumpCooldown <= 0.0f &&
            static_cast<float>(npc.body.currentHp) >=
                rocketTuning.minHealth &&
            !npc.utilityContext.hazardActive &&
            !npc.movementStuckEpisodeActive &&
            random01(npc.rngState) < rocketTuning.optionalChance)
        {
            std::string rocketId;
            if (npcFindRocketJumpWeapon(npc, rocketId)) {
                if (npc.body.equippedWeaponId != rocketId)
                    npcSwitchWeapon(npc, rocketId);
                auto rt = npc.body.weaponRuntimeState().runtimes.find(rocketId);
                if (rt != npc.body.weaponRuntimeState().runtimes.end())
                    rt->second.isReloading = false;
                npc.rocketJumpRequested = true;
            }
        }
    }

    // Source-style air strafe: alternate a lateral wish component while
    // airborne so air acceleration adds speed toward the goal. Aim/facing is
    // unchanged, so this is a legal shared input.
    const auto& airTuning = npc.behavior.techniques.airStrafe;
    if (!npc.replayControlled && npc.behavior.active && airTuning.enabled &&
        !npc.sensors.touchFloor && npc.airTime >= airTuning.minAirSeconds &&
        !npc.body.movementState().ladder.attached &&
        npc.staggeredNavResult.capability != NavCapability::Ladder)
    {
        glm::vec3 planar(moveDir.x, moveDir.y, 0.0f);
        if (glm::length(planar) > 0.05f)
        {
            planar = glm::normalize(planar);
            const glm::vec3 lateral(-planar.y, planar.x, 0.0f);
            const float phase = std::sin(
                npc.sensors.time * airTuning.frequencyRadPerSec);
            moveDir = glm::normalize(
                planar + lateral * (airTuning.strength * phase));
        }
    }

    // R-PAYLOAD-NPC-01 / R-NPC-OBJECTIVE-01: the cart is the movement home,
    // not a combat preference. The navigator can return a zero direction when
    // the cart centre is not a standable point, and combat may stop to aim.
    // Keep the shared movement intent pressing toward the home/nav target while
    // preserving any lateral dodge. Normal collision resolves the crowd; this
    // supplies input, not a force.
    if (!scriptPolicyOwned && npc.utilityContext.payloadObjective &&
        npc.utilityContext.objectiveKnown) {
        glm::vec3 homeDir{};
        if (npc.utilityContext.atObjective) {
            homeDir = npc.utilityContext.payloadCartPos - npc.body.pos;
        } else if (npc.staggeredNavResult.valid &&
                   glm::length(npc.staggeredNavResult.dir) >
                       glm::epsilon<float>()) {
            homeDir = npc.staggeredNavResult.dir;
        } else {
            homeDir = npc.utilityContext.travelSlot - npc.body.pos;
        }
        homeDir.z = 0;
        const float homeLen = glm::length(homeDir);
        if (homeLen > glm::epsilon<float>()) {
            homeDir /= homeLen;
            glm::vec3 planarMove(moveDir);
            planarMove.z = 0;
            const float inward = glm::dot(planarMove, homeDir);
            if (glm::length(planarMove) <= glm::epsilon<float>() ||
                inward < -glm::epsilon<float>()) {
                // Drop the outward part, keep the lateral dodge, and add a
                // positive press. A zero intent becomes the press.
                const glm::vec3 lateral = planarMove - homeDir * inward;
                const glm::vec3 pressed = homeDir + lateral;
                moveDir = glm::length(pressed) > glm::epsilon<float>()
                    ? glm::normalize(pressed) : homeDir;
            }
        }
    }

    // R-NPC-MOVE-01: authored movement input owns the shared movement kernel
    // input for this actor. While active it replaces every native movement
    // decision above (state machine, behavior module, navigator, traversal,
    // situational dash, recovery, air strafe) and does not consult NpcBrain or
    // behavior presets. Shared physics, collision and ability legality still
    // execute below.
    ScriptMoveInputState* scriptMove = scriptMoveInputState(npc.id);
    const bool scriptMoveOwnsInput = scriptMove && scriptMove->active &&
        scriptMove->ticksRemaining > 0;
    InputState scriptMoveInput;
    if (scriptMoveOwnsInput)
    {
        const std::uint32_t moveTick = npcMoveEventTick(npc);
        markScriptMoveApplied(npc, *scriptMove, moveTick);
        scriptMoveInput = buildScriptMoveInputState(npc, *scriptMove);
        moveDir = glm::vec3(scriptMove->moveX, scriptMove->moveY, 0.0f);
        jump = scriptMove->jump;
        dash = scriptMove->dash;
        attack = false;
        wantDownDash = scriptMove->downDash;
        freeze = false;
        bhopChosen = false;
        slopeChosen = false;
        jumpReason = NpcJumpReason::None;
        npc.rocketJumpRequested = false;
    }

    // One bounded technique record per actor. This is the evidence surface for
    // the profile numbers; it reports the action this tick actually chose.
    {
        const char* chosen = "walk";
        if (scriptMoveOwnsInput)
        {
            if (scriptMoveInput.downDashPressed)
                chosen = "down_dash";
            else if (scriptMoveInput.dashPressed)
                chosen = "dash";
            else if (scriptMoveInput.jumpPressed)
                chosen = "jump";
        }
        else if (npc.rocketJumpRequested)
            chosen = "rocket_jump";
        else if (wantDownDash)
            chosen = "down_dash";
        else if (bhopChosen)
            chosen = "bhop";
        else if (slopeChosen)
            chosen = "slope_launch";
        else if (dash)
            chosen = "dash";
        else if (!npc.sensors.touchFloor && airTuning.enabled)
            chosen = "air_strafe";
        else if (jump)
            chosen = "jump";

        static thread_local std::unordered_map<uint32_t, std::string>
            sLastTechnique;
        static thread_local std::unordered_map<uint32_t, float>
            sLastTechniqueLog;
        const float now = npc.sensors.time;
        const auto last = sLastTechnique.find(npc.id);
        const auto lastLog = sLastTechniqueLog.find(npc.id);
        const bool changed =
            last == sLastTechnique.end() || last->second != chosen;
        const bool due = lastLog == sLastTechniqueLog.end() ||
                         now - lastLog->second >= 1.0f;
        if (changed || due) {
            sLastTechnique[npc.id] = chosen;
            sLastTechniqueLog[npc.id] = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.technique", std::to_string(npc.id), chosen,
                static_cast<uint32_t>(now * 60.0f),
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"technique", chosen},
                    {"changed", changed},
                    {"config_revision",
                     BehaviorProfileRegistry::instance().revision()},
                    {"dash_chance",
                     npc.behavior.techniques.dash.optionalChance},
                    {"dash_cooldown_s",
                     npc.behavior.techniques.dash.optionalCooldownSeconds},
                    {"bhop_chance",
                     npc.behavior.techniques.bhop.startChancePerTick},
                    {"rocket_chance",
                     npc.behavior.techniques.rocketJump.optionalChance},
                    {"on_ground", npc.sensors.touchFloor},
                    {"position", {npc.body.pos.x, npc.body.pos.y,
                                  npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    InputState input;
    if (scriptMoveOwnsInput)
    {
        // R-NPC-MOVE-01: direct generic movement input; no NpcBrain/behavior
        // preset translation is consulted.
        input = scriptMoveInput;
    }
    else if (npc.replayControlled && npc.replayUseRecordedIntent && npc.hasReplayInput)
    {
        // Human-recorded collision replay: the recorded accepted intent is fed
        // through the same shared movement/collision kernel. The actor is not
        // snapped to the recorded transform.
        input = npc.replayInput;
    }
    else
    {
        input = buildInputState(npc, moveDir, jump, dash, attack,
                                wantDownDash, safeDt);
        input.freezeHeld = freeze;
        input.groundReturnPressed = false;
    }
    npc.lastAcceptedInput = input;
    npc.hasLastAcceptedInput = true;
    if (input.dashPressed)
        npc.dashCommandConsumed = true;

    bool downDashAvailableBefore = npc.body.dash.downDashAvailable;
    {
        Perf::ScopedTimer _npcCollision("NpcCollision");
        char entityLabel[32];
        std::snprintf(entityLabel, sizeof(entityLabel), "NPC_%u", npc.id);
        setCollisionEntityContext(entityLabel, npc.id, true);

        glm::vec3 velocityBefore = npc.body.vel;
        float planarSpeedBefore = glm::length(glm::vec2(velocityBefore.x, velocityBefore.y));

        // navMovement (resolved above) carries the actor's role movement config
        // through the same shared kernel as the human actor.
        npcThinkMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcSlowMark).count();
        npcSlowMark = std::chrono::steady_clock::now();
        // Every executed NPC update advances pose with root. The prior
        // distance/stride/budget skip left root_tick one ahead of pose_tick on
        // far NPCs (run 20261219_202000: 104 server anim.pose.tick_pair_mismatch
        // events), even though measured animation cost was only ~0.7 ms/s total
        // across all nine NPCs. Presentation LOD still controls how often an
        // actor is updated; when it is updated, its pose advances.
        const bool animateNpc = true;
        LuauAnim::bindActor(npc.body, npc.id);
        physicsMainUpdate(npc.body, world, input, safeDt, 1, navMovement,
                          animateNpc);
        if (scriptMoveOwnsInput && scriptMove)
            finishScriptMoveTick(npc, *scriptMove);
        const PhysicsStageCost& physicsStages = physicsStageCost();
        npcPhysicsConfigMs = physicsStages.configMs;
        npcMovePreMs = physicsStages.movePreMs;
        npcCollisionMs = physicsStages.collisionMs;
        npcMovePostMs = physicsStages.movePostMs;
        npcFacingMs = physicsStages.facingMs;
        npcAnimationMs = physicsStages.animationMs;
        npcAnimationSkipped = !physicsStages.animationUpdated;
        if (physicsStages.animationUpdated)
            gNpcAnimationBudgetUsedMs += physicsStages.animationMs;
        npcPhysicsMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcSlowMark).count();
        npcSlowMark = std::chrono::steady_clock::now();

        // NPCs use the same AimBody hybrid body/animation solver as players.
        // Navigation supplies movement intent only; target/facing supplies the
        // equivalent aim input and the solver writes the final body transforms.
        glm::vec3 aimForward = glm::length(npc.body.aimDirection) > 0.1f
            ? glm::normalize(npc.body.aimDirection) : npc.currentFacing;
        glm::vec3 aimPoint = npc.body.pos + aimForward * 100.0f;
        if (npc.sensors.hasTarget) {
            aimPoint = npc.sensors.predictedTarget;
            aimForward = aimPoint - npc.body.pos;
        }
        const WeaponDefinition* npcWeaponDef =
            WeaponRegistry::instance().get(npc.body.equippedWeaponId);
        const ArmRagdollConfig* npcArmRagdoll = npcWeaponDef &&
            npcWeaponDef->armRagdoll.enabled &&
            !npcWeaponDef->armRagdoll.actionScoped
            ? &npcWeaponDef->armRagdoll : nullptr;
        npcAimSkipped = !animateNpc;
        if (animateNpc) {
            const auto aimStart = std::chrono::steady_clock::now();
            RagdollModeSystem::instance().updateNpcAim(
                safeDt, world, npc, aimForward, aimPoint, attack, npcArmRagdoll);
            npcAimMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - aimStart).count();
            gNpcAnimationBudgetUsedMs += npcAimMs;
        }

        const uint32_t poseTick =
            static_cast<uint32_t>(npc.body.movementSimulationTick);
        const bool hadClearPose = npc.finalPose.hasClearPose;
        ActorFinalPoseResult poseResult;
        const auto poseStart = std::chrono::steady_clock::now();
        const bool poseClear =
            containActorFinalPose(npc.body, world, npc.finalPose,
                                  poseResult, 0.02f, "post_animation");
        npcPoseMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - poseStart).count();
        npc.lastRootInsideClosedSolid = poseResult.rootInsideClosedSolid;
        npc.lastContainmentKnown = true;
        npc.lastFinalPenetration = poseResult.finalPenetration;
        npc.lastContainmentStage = poseResult.stage;
        npc.lastFinalPoseContacts.clear();
        for (const ActorFinalPoseContact& contact : poseResult.contacts)
        {
            Npc::FinalPoseContactSnapshot snapshot;
            snapshot.actorPart = contact.actorPart ? contact.actorPart : "";
            snapshot.worldTriangle = contact.worldTriangle >= 0
                ? static_cast<uint32_t>(contact.worldTriangle) : 0u;
            snapshot.solidId = contact.solidId;
            snapshot.point = contact.point;
            snapshot.normal = contact.normal;
            snapshot.surfaceNormal = contact.surfaceNormal;
            snapshot.penetration = contact.penetration;
            npc.lastFinalPoseContacts.push_back(std::move(snapshot));
        }
        if (poseClear && !hadClearPose)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.pose.last_clear", std::to_string(npc.id),
                "final NPC body and weapon meshes accepted a clear pose",
                poseTick,
                {{"actor", npc.id},
                 {"avatar", npc.avatarName},
                 {"position", {npc.body.pos.x, npc.body.pos.y,
                                npc.body.pos.z}},
                 {"initial_penetration_m", poseResult.initialPenetration},
                 {"part_count", poseResult.partCount},
                 {"extra_part_count", poseResult.extraPartCount},
                 {"skip_reason", poseResult.skipReason}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (poseResult.initialPenetration > 0.02f &&
            !poseResult.contacts.empty() &&
            (!npc.finalPosePenetrating ||
             poseTick - npc.finalPoseLastPenetrationLogTick >= 60))
        {
            npc.finalPosePenetrating = true;
            npc.finalPoseLastPenetrationLogTick = poseTick;
            nlohmann::json partContacts = nlohmann::json::array();
            for (const ActorFinalPoseContact& contact : poseResult.contacts)
            {
                partContacts.push_back({
                    {"actor_part", contact.actorPart ? contact.actorPart : ""},
                    {"world_triangle", contact.worldTriangle},
                    {"point", {contact.point.x, contact.point.y, contact.point.z}},
                    {"normal", {contact.normal.x, contact.normal.y,
                                contact.normal.z}},
                    {"surface_normal",
                     {contact.surfaceNormal.x, contact.surfaceNormal.y,
                      contact.surfaceNormal.z}},
                    {"penetration_m", contact.penetration}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.pose.penetration", std::to_string(npc.id),
                "final NPC body or weapon mesh entered static geometry",
                poseTick,
                {{"actor", npc.id},
                 {"avatar", npc.avatarName},
                 {"position", {npc.body.pos.x, npc.body.pos.y,
                                npc.body.pos.z}},
                 {"max_penetration_m", poseResult.initialPenetration},
                 {"stage", poseResult.stage},
                 {"parts", std::move(partContacts)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        else if (poseResult.contacts.empty())
        {
            npc.finalPosePenetrating = false;
        }

        if (poseResult.corrected)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.pose.contained", std::to_string(npc.id),
                "final NPC pose contained by translating the root",
                poseTick,
                {{"actor", npc.id},
                 {"position", {npc.body.pos.x, npc.body.pos.y,
                                npc.body.pos.z}},
                 {"iterations", poseResult.iterations},
                 {"correction", {poseResult.correction.x,
                                  poseResult.correction.y,
                                  poseResult.correction.z}},
                 {"final_penetration_m", poseResult.finalPenetration},
                 {"stage", poseResult.stage},
                 {"budget_exceeded", poseResult.budgetExceeded},
                 {"clear", poseClear}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        if (poseResult.restored || poseResult.usedSafePoint ||
            poseResult.failed)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.pose.reset", std::to_string(npc.id),
                poseResult.resetReason, poseTick,
                {{"actor", npc.id},
                 {"position", {npc.body.pos.x, npc.body.pos.y,
                                npc.body.pos.z}},
                 {"yaw", npc.body.yaw},
                 {"grounded", npc.body.ground.onGround},
                 {"velocity", {npc.body.vel.x, npc.body.vel.y,
                                npc.body.vel.z}},
                 {"restored", poseResult.restored},
                 {"used_safe_point", poseResult.usedSafePoint},
                 {"failed", poseResult.failed},
                 {"stage", poseResult.stage},
                 {"budget_exceeded", poseResult.budgetExceeded},
                 {"final_penetration_m", poseResult.finalPenetration}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        clearCollisionEntityContext();

        float planarSpeedAfter = glm::length(glm::vec2(npc.body.vel.x, npc.body.vel.y));
        npc.lastMoveInput = input.wishMoveXY;
        npc.lastAcceleration = (npc.body.vel - velocityBefore) / safeDt;
        npc.lastGravityDelta = npc.body.vel.z - velocityBefore.z;
        npc.lastFrictionDelta = input.movementPressed ? 0.0f : planarSpeedAfter - planarSpeedBefore;
        npc.lastFinalSpeed = glm::length(npc.body.vel + npc.body.externalImpulse);

        // One bounded, per-life movement measurement per second for every NPC.
        // The npc_movement log level in config/debuglogger.json is the switch:
        // set it to "off" to disable the metric. Raw world-space distances and
        // speeds are retained; calibrated metres use the provisional shared
        // scale documented next to kNpcMetersPerWorldUnit.
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::NpcMovement, StructuredLevel::Important)) {
            const glm::vec3 measuredPos = npc.body.pos;
            if (!npc.movementMetricsInitialized) {
                npc.movementMetricsInitialized = true;
                npc.movementMetricsLifeStartPos = measuredPos;
                npc.movementMetricsPreviousPos = measuredPos;
                npc.movementMetricsLocalAnchor = measuredPos;
            }
            const glm::vec3 measuredDelta =
                measuredPos - npc.movementMetricsPreviousPos;
            const float planarDistanceUnits =
                glm::length(glm::vec2(measuredDelta.x, measuredDelta.y));
            const float distanceUnits = glm::length(measuredDelta);
            const float localDwellRadiusUnits =
                kNpcLocalDwellRadiusMeters / kNpcMetersPerWorldUnit;
            const float localDistanceUnits = glm::length(
                glm::vec2(measuredPos.x - npc.movementMetricsLocalAnchor.x,
                          measuredPos.y - npc.movementMetricsLocalAnchor.y));
            const bool airborne = !npc.sensors.touchFloor;
            // Per-second gain windows for the two movement questions: does air
            // strafe add speed, and does a bhop landing preserve/add speed?
            static thread_local std::unordered_map<uint32_t, float> sAirGain;
            static thread_local std::unordered_map<uint32_t, uint32_t> sAirGainTicks;
            static thread_local std::unordered_map<uint32_t, float> sBhopGain;
            if (airborne && input.movementPressed) {
                const float gain = std::max(0.0f,
                    planarSpeedAfter - planarSpeedBefore);
                if (gain > 0.0f) {
                    sAirGain[npc.id] += gain;
                    ++sAirGainTicks[npc.id];
                }
            }
            const float planarSpeedUnits = glm::length(glm::vec2(
                npc.body.vel.x + npc.body.externalImpulse.x,
                npc.body.vel.y + npc.body.externalImpulse.y));

            npc.movementMetricsLifeSeconds += safeDt;
            npc.movementMetricsDistanceM += distanceUnits;
            npc.movementMetricsPlanarDistanceM += planarDistanceUnits;
            npc.movementMetricsSampleSeconds += safeDt;
            if (airborne) {
                npc.movementMetricsAirSeconds += safeDt;
                if (input.movementPressed)
                    npc.movementMetricsAirMoveSeconds += safeDt;
            }
            if (input.movementPressed) {
                npc.movementMetricsIntentSeconds += safeDt;
                if (planarDistanceUnits < 0.02f)
                    npc.movementMetricsBlockedMotionSeconds += safeDt;
            }
            if (localDistanceUnits <= localDwellRadiusUnits) {
                npc.movementMetricsLocalDwellSeconds += safeDt;
                npc.movementMetricsMaxLocalDwellSeconds = std::max(
                    npc.movementMetricsMaxLocalDwellSeconds,
                    npc.movementMetricsLocalDwellSeconds);
            } else {
                npc.movementMetricsLocalAnchor = measuredPos;
                npc.movementMetricsLocalDwellSeconds = 0.0f;
            }
            if (!poseResult.contacts.empty()) {
                ++npc.movementMetricsPoseContactSamples;
                ++npc.movementMetricsWallContactSamples;
                npc.movementMetricsWallContactSeconds += safeDt;
            }
            if (glm::length(npc.lastWallAvoidDir) > 0.01f)
            {
                ++npc.movementMetricsWallAvoidSamples;
                npc.movementMetricsWallAvoidSeconds += safeDt;
            }
            if (npc.body.dash.didDash) {
                ++npc.movementMetricsDashCount;
                if (airborne) ++npc.movementMetricsAirDashCount;
            }
            if (npc.body.dash.didDownDash)
                ++npc.movementMetricsDownDashCount;
            if (npc.body.freeze.didFreeze)
                ++npc.movementMetricsFreezeCount;
            const bool jumpTopped =
                jump && !npc.movementMetricsJumpHeldLast;
            if (jumpTopped)
                ++npc.movementMetricsJumpCount;
            if (jump && npc.sensors.touchFloor &&
                npc.movementMetricsWasAirborne) {
                ++npc.movementMetricsBhopCount;
                const float gain = std::max(0.0f,
                    planarSpeedAfter - planarSpeedBefore);
                if (gain > 0.0f) sBhopGain[npc.id] += gain;
            }
            npc.movementMetricsJumpHeldLast = jump;
            npc.movementMetricsWasAirborne = airborne;
            npc.movementMetricsMaxPlanarSpeedUnits = std::max(
                npc.movementMetricsMaxPlanarSpeedUnits, planarSpeedUnits);
            npc.movementMetricsPreviousPos = measuredPos;

            if (npc.movementMetricsSampleSeconds >= 1.0f) {
                const glm::vec3 netDisplacement =
                    measuredPos - npc.movementMetricsLifeStartPos;
                const float lifeSeconds = std::max(
                    npc.movementMetricsLifeSeconds, 0.0001f);
                const float perMinuteScale = 60.0f / lifeSeconds;
                const bool probableWallBlock = input.movementPressed &&
                    planarDistanceUnits < 0.02f &&
                    glm::length(npc.lastWallAvoidDir) > 0.01f;
                nlohmann::json fields{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"meters_per_world_unit", kNpcMetersPerWorldUnit},
                    {"unit_scale_source",
                     "capsule_3.6_world_units_equals_1.8_m_and_20_unit_block_in_1s"},
                    {"measurement_scope", "current_life"},
                    {"life_elapsed_seconds", npc.movementMetricsLifeSeconds},
                    {"life_planar_distance_units",
                     npc.movementMetricsPlanarDistanceM},
                    {"life_planar_distance_m",
                     npc.movementMetricsPlanarDistanceM *
                         kNpcMetersPerWorldUnit},
                    {"life_distance_3d_units", npc.movementMetricsDistanceM},
                    {"life_distance_3d_m",
                     npc.movementMetricsDistanceM *
                         kNpcMetersPerWorldUnit},
                    {"life_average_speed_3d_units_per_second",
                     npc.movementMetricsDistanceM / lifeSeconds},
                    {"life_average_speed_3d_mps",
                     npc.movementMetricsDistanceM / lifeSeconds *
                         kNpcMetersPerWorldUnit},
                    {"life_average_planar_speed_units_per_second",
                     npc.movementMetricsPlanarDistanceM / lifeSeconds},
                    {"life_average_planar_speed_mps",
                     npc.movementMetricsPlanarDistanceM / lifeSeconds *
                         kNpcMetersPerWorldUnit},
                    {"current_planar_speed_units_per_second",
                     planarSpeedUnits},
                    {"current_planar_speed_mps",
                     planarSpeedUnits * kNpcMetersPerWorldUnit},
                    {"current_planar_speed_source", "velocity_external_impulse"},
                    {"velocity_planar_units_per_second", planarSpeedUnits},
                    {"velocity_planar_mps",
                     planarSpeedUnits * kNpcMetersPerWorldUnit},
                    {"max_planar_speed_units_per_second",
                     npc.movementMetricsMaxPlanarSpeedUnits},
                    {"max_planar_speed_mps",
                     npc.movementMetricsMaxPlanarSpeedUnits *
                         kNpcMetersPerWorldUnit},
                    {"life_net_displacement_units",
                     glm::length(netDisplacement)},
                    {"life_net_displacement_m",
                     glm::length(netDisplacement) *
                         kNpcMetersPerWorldUnit},
                    {"life_net_planar_displacement_units",
                     glm::length(glm::vec2(netDisplacement.x,
                                           netDisplacement.y))},
                    {"life_net_planar_displacement_m",
                     glm::length(glm::vec2(netDisplacement.x,
                                           netDisplacement.y)) *
                         kNpcMetersPerWorldUnit},
                    {"life_path_efficiency",
                     npc.movementMetricsPlanarDistanceM > 0.001f
                         ? glm::length(glm::vec2(netDisplacement.x,
                                                 netDisplacement.y)) /
                               npc.movementMetricsPlanarDistanceM
                         : 0.0f},
                    {"local_radius_units", localDwellRadiusUnits},
                    {"local_radius_m", kNpcLocalDwellRadiusMeters},
                    {"local_dwell_seconds",
                     npc.movementMetricsLocalDwellSeconds},
                    {"max_local_dwell_seconds",
                     npc.movementMetricsMaxLocalDwellSeconds},
                    {"stuck_episode_active",
                     npc.movementStuckEpisodeActive},
                    {"stuck_seconds_current_episode",
                     npc.stateMachine.stuckTimer},
                    {"movement_intent_seconds",
                     npc.movementMetricsIntentSeconds},
                    {"blocked_motion_seconds",
                     npc.movementMetricsBlockedMotionSeconds},
                    {"blocked_motion_ratio_of_intent",
                     npc.movementMetricsIntentSeconds > 0.0f
                         ? npc.movementMetricsBlockedMotionSeconds /
                               npc.movementMetricsIntentSeconds
                         : 0.0f},
                    {"probable_wall_block_this_tick", probableWallBlock},
                    {"pose_penetration_contact_samples",
                     npc.movementMetricsPoseContactSamples},
                    {"wall_contact_seconds",
                     npc.movementMetricsWallContactSeconds},
                    {"wall_contact_samples",
                     npc.movementMetricsWallContactSamples},
                    {"wall_contact_ratio_of_life",
                     npc.movementMetricsWallContactSeconds / lifeSeconds},
                    {"wall_contact_seconds_per_minute",
                     npc.movementMetricsWallContactSeconds * perMinuteScale},
                    {"wall_avoid_samples",
                     npc.movementMetricsWallAvoidSamples},
                    {"near_wall_avoid_seconds",
                     npc.movementMetricsWallAvoidSeconds},
                    {"wall_contact_measure", "final_pose_contact_samples"},
                    {"exact_wall_contact_count_available", false},
                    {"air_seconds", npc.movementMetricsAirSeconds},
                    {"air_seconds_ratio_of_life",
                     npc.movementMetricsAirSeconds / lifeSeconds},
                    {"air_movement_seconds",
                     npc.movementMetricsAirMoveSeconds},
                    {"air_movement_ratio_of_air",
                     npc.movementMetricsAirSeconds > 0.0f
                         ? npc.movementMetricsAirMoveSeconds /
                               npc.movementMetricsAirSeconds
                         : 0.0f},
                    {"jump_count", npc.movementMetricsJumpCount},
                    {"jump_count_per_minute",
                     npc.movementMetricsJumpCount * perMinuteScale},
                    {"bhop_count", npc.movementMetricsBhopCount},
                    {"bhop_count_per_minute",
                     npc.movementMetricsBhopCount * perMinuteScale},
                    {"air_strafe_gain_mps",
                     sAirGain[npc.id] * kNpcMetersPerWorldUnit},
                    {"air_strafe_gain_ticks", sAirGainTicks[npc.id]},
                    {"bhop_gain_mps",
                     sBhopGain[npc.id] * kNpcMetersPerWorldUnit},
                    {"dash_count", npc.movementMetricsDashCount},
                    {"dash_count_per_minute",
                     npc.movementMetricsDashCount * perMinuteScale},
                    {"air_dash_count", npc.movementMetricsAirDashCount},
                    {"down_dash_count", npc.movementMetricsDownDashCount},
                    {"down_dash_count_per_minute",
                     npc.movementMetricsDownDashCount * perMinuteScale},
                    {"freeze_count", npc.movementMetricsFreezeCount},
                    {"freeze_count_per_minute",
                     npc.movementMetricsFreezeCount * perMinuteScale},
                    {"objective_known", npc.utilityContext.objectiveKnown},
                    {"objective_distance_units",
                     npc.utilityContext.objectiveKnown
                         ? glm::length(npc.utilityContext.objectivePos -
                                       measuredPos)
                         : -1.0f},
                    {"objective_distance_m",
                     npc.utilityContext.objectiveKnown
                         ? glm::length(npc.utilityContext.objectivePos -
                                       measuredPos) *
                               kNpcMetersPerWorldUnit
                         : -1.0f}};
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement,
                    StructuredLevel::Important, "npc.movement-metric",
                    std::to_string(npc.id), "one_second_sample",
                    static_cast<uint32_t>(npc.sensors.time * 60.0f),
                    fields, __FILE__, __LINE__, __FUNCTION__);
                sAirGain[npc.id] = 0.0f;
                sAirGainTicks[npc.id] = 0;
                sBhopGain[npc.id] = 0.0f;
                npc.movementMetricsSampleSeconds -= 1.0f;
            }
        }

        if (DebugConfig::DEBUG_NPC)
        {
            std::string cmdKey = "npc-cmd-" + std::to_string(npc.id);
            Debug::logThrottled(Debug::Category::General, cmdKey.c_str(), DebugConfig::PRINT_INTERVAL,
                "[NPC] id=%u state=%s jump=%d dash=%d freeze=%d move=(%.2f %.2f)\n",
                npc.id, npcStateName(npc.stateMachine.currentState).c_str(),
                (int)input.jumpHeld, (int)input.dashPressed, (int)input.freezeHeld,
                input.wishMoveXY.x, input.wishMoveXY.y);

            std::string physKey = "npc-phys-" + std::to_string(npc.id);
            Debug::logThrottled(Debug::Category::General, physKey.c_str(), DebugConfig::PRINT_INTERVAL,
            "[NPC PHYS] id=%u floor=%d vel=(%.2f %.2f %.2f) finalSpeed=%.2f\n",
            npc.id, (int)npc.sensors.touchFloor,
            npc.body.vel.x, npc.body.vel.y, npc.body.vel.z,
            npc.lastFinalSpeed);

            if (NpcDifficultyConfig::instance().settings().mirrorMovementEnabled)
            {
                std::string mirrorKey = "npc-mirror-" + std::to_string(npc.id);
                Debug::logThrottled(Debug::Category::NpcMovement, mirrorKey.c_str(), DebugConfig::PRINT_INTERVAL,
                    "[NPC MIRROR] id=%u phase=%s timer=%.2f history=%d move=(%.2f %.2f) jump=%d dash=%d freeze=%d\n",
                    npc.id,
                    npc.mirrorPhaseActive ? "MIRROR" : "NORMAL",
                    npc.mirrorCycleTimer,
                    playerHistoryCount,
                    input.wishMoveXY.x, input.wishMoveXY.y,
                    (int)input.jumpHeld, (int)input.dashPressed, (int)input.freezeHeld);
            }
        }
    }

    if (input.dashPressed && npc.body.dash.didDash)
    {
        const auto& dashTuning = npc.behavior.techniques.dash;
        const float d01 = difficulty01(npc.difficulty);
        npc.dashCooldown =
            (npc.behavior.active && npc.behavior.dashCooldownTicks >= 0)
                ? static_cast<float>(npc.behavior.dashCooldownTicks) / 60.0f
                : (dashTuning.abilityCooldownMaxSeconds -
                   d01 * (dashTuning.abilityCooldownMaxSeconds -
                          dashTuning.abilityCooldownMinSeconds));
        EffectPartSystem::instance().spawnDash(npc.body.pos);
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::NpcMovement, StructuredLevel::Verbose)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Verbose,
                "npc.dash", std::to_string(npc.id), "shared_dash",
                (uint32_t)(npc.sensors.time * 60.0f),
                nlohmann::json{
                {"actor", npc.id},
                {"team", npc.body.matchTeam},
                {"profile", npc.behaviorProfileId},
                {"difficulty", npc.difficulty},
                {"target_distance", npc.sensors.targetDistance},
                {"target_visible", npc.sensors.hasTarget},
                {"objective_rush_no_enemy", objectiveRushNoEnemy},
                {"objective_route_safe", safeObjectiveRushRoute},
                {"module_dash_requested", npc.moduleDash},
                {"nav_path_active", npc.staggeredNavResult.hasPath},
                {"nav_plan_failed", npc.staggeredNavResult.planFailed},
                {"stuck_episode_active", npc.movementStuckEpisodeActive},
                {"local_correction_active", npc.navigator.localCorrectionActive},
                {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (wantDownDash && downDashAvailableBefore && !npc.body.dash.downDashAvailable)
    {
        npc.downDashCooldown =
            npc.behavior.techniques.downDash.cooldownSeconds;
    }

    // Early-use grenade policy: when a safe opportunity exists, switch to a
    // ready grenade and let the shared fire path throw it. Safety checks reject
    // self-blasts, teammates in the blast, and reloading/empty grenades.
    if (npc.grenadeOpportunityCooldown <= 0.0f && npc.sensors.hasTarget &&
        npc.attackCooldown <= 0.0f && npc.reactionTimer <= 0.0f) {
        const auto& cfg = NpcDifficultyConfig::instance().settings();
        const std::vector<std::string>& loadout =
            npc.loadoutOverride.empty() ? cfg.weaponLoadout : npc.loadoutOverride;
        const glm::vec3 targetPoint = npc.sensors.targetPos;
        std::string chosen;
        WeaponGrenadeAreaKind chosenKind = WeaponGrenadeAreaKind::None;
        float chosenRadius = 0.0f;
        int chosenPreference = -1;
        int friendlyNear = 0;
        int enemyDensity = 0;
        const float targetDistance = npc.sensors.targetDistance;
        for (const std::string& wid : loadout) {
            const WeaponDefinition* def = WeaponRegistry::instance().get(wid);
            if (!def || def->behaviorType != WeaponBehaviorType::GrenadeLauncher)
                continue;
            auto rtIt = npc.body.weaponRuntimeState().runtimes.find(wid);
            if (rtIt == npc.body.weaponRuntimeState().runtimes.end()) continue;
            const WeaponRuntime& rt = rtIt->second;
            if (rt.currentAmmo <= 0 || rt.isReloading) continue;
            const float radius = def->grenadeEffect.radius > 0.0f
                ? def->grenadeEffect.radius : 6.0f;
            if (targetDistance < radius + 1.0f || targetDistance > 40.0f)
                continue;
            const WeaponGrenadeAreaKind kind = def->grenadeEffect.areaKind;
            const bool preferUtility = npc.cachedLoSBlocked;
            const bool frag = wid == "frag";
            const int preference = preferUtility
                ? (kind == WeaponGrenadeAreaKind::Smoke ? 3 :
                   kind == WeaponGrenadeAreaKind::Fire ? 2 :
                   kind == WeaponGrenadeAreaKind::DarkBang ? 1 : 0)
                : (frag ? 3 :
                   kind == WeaponGrenadeAreaKind::Fire ? 2 :
                   kind == WeaponGrenadeAreaKind::Smoke ? 1 :
                   kind == WeaponGrenadeAreaKind::DarkBang ? 1 : 0);
            if (preference <= chosenPreference) continue;
            chosen = wid;
            chosenKind = kind;
            chosenRadius = radius;
            chosenPreference = preference;
        }
        if (!chosen.empty()) {
            for (const Npc& other : npcs) {
                if (&other == &npc || other.body.currentHp <= 0) continue;
                const float dist = glm::length(other.body.pos - targetPoint);
                if (other.body.matchTeam == npc.body.matchTeam &&
                    dist <= chosenRadius)
                    ++friendlyNear;
                if (other.body.matchTeam != npc.body.matchTeam &&
                    dist <= 6.0f)
                    ++enemyDensity;
            }
            GrenadeThrowContext ctx;
            ctx.hasTarget = true;
            ctx.haveGrenade = true;
            ctx.targetBehindCover = npc.cachedLoSBlocked;
            ctx.enemyGroupDensity = std::max(1, enemyDensity);
            ctx.friendlyNearImpact = friendlyNear;
            ctx.selfInBlast = glm::length(npc.body.pos - targetPoint) <=
                chosenRadius + 0.5f;
            ctx.siteDefense = npc.utilityContext.onDefense;
            ctx.siteRetake = npc.utilityContext.canDefuse;
            const float score = scoreGrenadeThrow(ctx);
            const bool allowed = grenadeThrowAllowed(ctx);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "npc.grenade-decision", std::to_string(npc.id),
                allowed ? "throw" : "reject",
                (uint32_t)(npc.sensors.time * 60.0f),
                {{"actor", npc.id}, {"team", npc.body.matchTeam},
                 {"weapon", chosen}, {"kind", (int)chosenKind},
                 {"target_distance", targetDistance},
                 {"radius_m", chosenRadius}, {"score", score},
                 {"friendly_near", friendlyNear},
                 {"enemy_density", enemyDensity},
                 {"behind_cover", npc.cachedLoSBlocked},
                 {"self_in_blast", ctx.selfInBlast}});
            if (allowed && npcSwitchWeapon(npc, chosen)) {
                npc.weaponSwitchCooldown = std::max(npc.weaponSwitchCooldown, 1.0f);
                npc.grenadeOpportunityCooldown = 8.0f;
                npc.lastLoggedGrenadeWeapon = chosen;
            }
        }
    }

    // R-TDM-LUAU-NPC-01: active script combat decision owns target/fire intent.
    uint32_t scriptCombatTargetId = 0;
    bool scriptCombatFire = false;
    const bool scriptCombatActive = npcScriptCombatInputActive(
        npc.id, npcMoveEventTick(npc), scriptCombatTargetId,
        scriptCombatFire);
    if (scriptCombatActive)
        npc.reactionTimer = 0.0f;

    // Reaction delay: after acquiring a target, wait before the first shot.
    // Uses the behavior profile when it sets one; otherwise falls back to the
    // perception reaction delay (default 8 ticks) so every NPC reacts like a
    // human rather than firing the instant a target becomes visible.
    if (!scriptCombatActive && npc.sensors.hasTarget && !npc.prevHadTarget)
    {
        const float perceptionDelay = (float)NpcDifficultyConfig::instance()
            .settings().perceptionReactionTicks / 60.0f;
        const float baseDelay = npc.behavior.reactionDelay > 0.0f
            ? npc.behavior.reactionDelay : perceptionDelay;
        // A spawn wave acquires its target on the same tick, so an identical
        // delay made every NPC fire on one tick (a synchronized volley). Spread
        // the first shot deterministically per actor over a short bounded window
        // while keeping the configured reaction time as the floor.
        const float spread =
            0.45f * (float)((npc.id * 2654435761u) % 1024u) / 1024.0f;
        npc.reactionTimer = std::max(baseDelay, 0.05f) + spread;
        if (npc.reactionTimer > 0.0f)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcCombat, StructuredLevel::Important,
                "npc.reaction", std::to_string(npc.id), "reaction_delay",
                (uint32_t)(npc.sensors.time * 60.0f),
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", npc.body.matchTeam},
                    {"profile", npc.behaviorProfileId},
                    {"delay_seconds", npc.reactionTimer},
                    {"target_id", npc.serverTargetId},
                    {"target_distance", npc.sensors.targetDistance},
                    {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
            std::string reactKey = "npc-react-" + std::to_string(npc.id);
            Debug::logThrottled(Debug::Category::NpcCombat, reactKey.c_str(),
                DebugConfig::PRINT_INTERVAL,
                "[NPC REACTION] npc=%u delay=%.2f\n", npc.id, npc.reactionTimer);
        }
    }
    else if (!npc.sensors.hasTarget)
    {
        npc.reactionTimer = 0.0f;
    }
    else
    {
        npc.reactionTimer = std::max(0.0f, npc.reactionTimer - safeDt);
    }
    npc.prevHadTarget = npc.sensors.hasTarget;

    // Defensive team gate: never fire at a same-team target, even if target
    // selection upstream ever misfires. Friendly splash damage is unaffected
    // (this only gates direct fire). Teams < 0 mean "no team" (sandbox/FFA).
    const bool sameTeamTarget =
        npc.body.matchTeam >= 0 && player.matchTeam >= 0 &&
        npc.body.matchTeam == player.matchTeam;

    // Aggression guarantee: a visible, legal target is enough to shoot. The
    // state machine normally requests attack, but an elite squad must not stand
    // idle because the current movement state forgot to set the flag. The
    // module owns the intent policy; the host still applies weapon legality.
    mimita_npc_behavior::AttackIntentV1 attackIntent{};
    attackIntent.version = mimita_npc_behavior::ABI_VERSION;
    attackIntent.structSize = sizeof(attackIntent);
    attackIntent.actorId = npc.id;
    attackIntent.tick = static_cast<std::uint32_t>(npc.sensors.time * 60.0f);
    attackIntent.targetDistance = npc.sensors.targetDistance;
    attackIntent.healthFraction = npc.body.maxHp > 0
        ? static_cast<float>(npc.body.currentHp) /
          static_cast<float>(npc.body.maxHp) : 1.0f;
    auto setAttackFlag = [&](mimita_npc_behavior::AttackFlag flag, bool enabled) {
        if (enabled)
            attackIntent.flags |= static_cast<std::uint32_t>(flag);
    };
    setAttackFlag(mimita_npc_behavior::ATTACK_HAS_TARGET, npc.sensors.hasTarget);
    setAttackFlag(mimita_npc_behavior::ATTACK_TARGET_VISIBLE, npc.sensors.hasTarget);
    setAttackFlag(mimita_npc_behavior::ATTACK_LOS_CLEAR, !npc.cachedLoSBlocked);
    setAttackFlag(mimita_npc_behavior::ATTACK_WEAPON_READY,
                  npc.utilityContext.weaponReady);
    setAttackFlag(mimita_npc_behavior::ATTACK_SAME_TEAM, sameTeamTarget);
    setAttackFlag(mimita_npc_behavior::ATTACK_REACTION_READY,
                  npc.reactionTimer <= 0.0f);
    setAttackFlag(mimita_npc_behavior::ATTACK_COOLDOWN_READY,
                  npc.attackCooldown <= 0.0f);
    const bool moduleAttackIntent =
        !scriptCombatActive &&
        ModuleHost::instance().npcAttackIntent(&attackIntent);
    if (scriptCombatActive) {
        attack = scriptCombatFire;
    } else if (moduleAttackIntent) {
        if (!attack && attackIntent.outAttack)
            attack = true;
    } else if (!attack && npc.sensors.hasTarget && !npc.cachedLoSBlocked &&
               npc.attackCooldown <= 0.0f && npc.reactionTimer <= 0.0f) {
        attack = true;
    }

    // Rocket-jump self-launch owns this tick's attack intent. The traversal
    // layer requested it; the shared projectile/explosion path applies the
    // self-damage and knockback.
    if (npc.rocketJumpRequested)
    {
        npc.rocketJumpRequested = false;
        if (NpcCombat::trySelfLaunch(npc, world, safeDt))
        {
            attack = false;
            npc.timeSinceLastShot = 0.0f;
        }
    }

    emitAttackGate(npc, attack, sameTeamTarget,
        moduleAttackIntent
            ? attackReasonName(attackIntent.outReason)
            : nullptr);

    if (attack && !sameTeamTarget &&
        npc.attackCooldown <= 0.0f && npc.reactionTimer <= 0.0f)
    {
        Debug::log(Debug::Category::NpcCombat,
            "[NPC FIRE] npc=%u timeSinceLastShot=%.3f\n",
            npc.id, npc.timeSinceLastShot);
        Perf::ScopedTimer _combatTimer("NpcCombat");
        const auto npcCombatStart = std::chrono::steady_clock::now();
        bool fired = NpcCombat::tryFire(npc, world, player, safeDt);
        npcCombatMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - npcCombatStart).count();
        npc.justFired = fired;
        if (fired)
        {
            npc.timeSinceLastShot = 0.0f;
            // Do NOT reset nextDecisionTime — let the state machine keep its
            // current state for its minimum duration to prevent jitter.
        }
    }

    const double npcSlowTotalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcSlowStart).count();
    // Untimed remainder. If this is large, a cost sits between the phase marks
    // (attack/emit tail, pose containment, module call) and needs its own timer.
    npcTailMs = std::max(0.0, npcSlowTotalMs -
        (npcSenseMs + npcNavigatorMs + npcDecisionMs + npcPathMs +
         npcThinkMs + npcPhysicsMs + npcPoseMs + npcCombatMs));
    constexpr double kNpcUpdateBudgetMs = 1000.0 / 60.0;
    if (npcSlowTotalMs > kNpcUpdateBudgetMs) {
        static std::unordered_map<uint32_t, uint32_t> lastSlowUpdateTick;
        const uint32_t slowTick = (uint32_t)(npc.sensors.time * 60.0f);
        auto last = lastSlowUpdateTick.find(npc.id);
        if (last == lastSlowUpdateTick.end() ||
            slowTick >= last->second + 60u) {
            if (lastSlowUpdateTick.size() > 128)
                lastSlowUpdateTick.clear();
            lastSlowUpdateTick[npc.id] = slowTick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.slow-update", std::to_string(npc.id),
                "single_npc_update_exceeded_60hz_budget", slowTick,
                nlohmann::json{{"actor", npc.id},
                               {"team", npc.body.matchTeam},
                               {"profile", npc.behaviorProfileId},
                               {"preset", npc.actorPresetId},
                               {"tick_budget_ms", kNpcUpdateBudgetMs},
                               {"over_budget_ratio", npcSlowTotalMs / kNpcUpdateBudgetMs},
                               {"total_ms", npcSlowTotalMs},
                               {"tail_ms", npcTailMs},
                               {"sense_ms", npcSenseMs},
                               {"think_ms", npcThinkMs},
                               {"decision_ms", npcDecisionMs},
                               {"decision_nav_ms", npcDecisionNavMs},
                               {"decision_dash_ms", npcDecisionDashMs},
                               {"early_decision_ms", npcEarlyDecisionMs},
                               {"dash_policy_ms", npcDashPolicyMs},
                               {"dash_should_ms", npcDashShouldMs},
                               {"pick_ms", npcPickMs},
                               {"gather_ms", npcGatherMs},
                               {"commit_ms", npcCommitMs},
                               {"navigator_ms", npcNavigatorMs},
                               {"path_ms", npcPathMs},
                               {"physics_ms", npcPhysicsMs},
                               {"physics_config_ms", npcPhysicsConfigMs},
                               {"move_pre_ms", npcMovePreMs},
                               {"collision_ms", npcCollisionMs},
                               {"move_post_ms", npcMovePostMs},
                               {"facing_ms", npcFacingMs},
                               {"animation_ms", npcAnimationMs},
                               {"animation_skipped", npcAnimationSkipped},
                               {"aim_ms", npcAimMs},
                               {"aim_skipped", npcAimSkipped},
                               {"pose_ms", npcPoseMs},
                               {"combat_ms", npcCombatMs},
                               {"state", npcStateName(npc.stateMachine.currentState)},
                               {"equipped", npc.body.equippedWeaponId},
                               {"has_target", npc.sensors.hasTarget},
                               {"los_blocked", npc.cachedLoSBlocked},
                               {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Final movement snapshot after all overrides, physics, and combat: one
    // complete record per NPC per second (never per tick). This is the record
    // that explains wanted vs final direction and actual distance moved.
    emitMovementDecision(npc, replanReasonThisTick, jumpReason, safeDt);

    // Record this actor's already-measured costs into the server window. The
    // server NPC tick owner drains the window once per second and emits the
    // single reconciled npc.phase-window, so actor, server-NPC, and canonical
    // tick timing cannot drift into three independent timing families.
    {
        NpcActorPhaseWindow sample;
        sample.senseRuns = npcSenseRuns;
        sample.senseSkipped = npcSenseSkipped;
        sample.navigationRuns = npcNavigationRuns;
        sample.navigationSkipped = npcNavigationSkipped;
        sample.navCandidateGathers = 1;
        sample.navCandidates = nearCandidates.size();
        sample.animationSkipped = npcAnimationSkipped ? 1 : 0;
        sample.aimSkipped = npcAimSkipped ? 1 : 0;
        sample.senseMs = npcSenseMs;
        sample.decisionMs = npcDecisionMs;
        sample.decisionNavMs = npcDecisionNavMs;
        sample.navigatorMs = npcNavigatorMs;
        sample.pathMs = npcPathMs;
        sample.physicsMs = npcPhysicsMs;
        sample.physicsConfigMs = npcPhysicsConfigMs;
        sample.movePreMs = npcMovePreMs;
        sample.collisionMs = npcCollisionMs;
        sample.movePostMs = npcMovePostMs;
        sample.facingMs = npcFacingMs;
        sample.animationMs = npcAnimationMs;
        sample.aimMs = npcAimMs;
        sample.poseMs = npcPoseMs;
        sample.combatMs = npcCombatMs;
        sample.tailMs = npcTailMs;
        sample.totalMs = npcSlowTotalMs;
        npcActorPhaseWindowAccumulate(npc.id, sample);
    }
}

void NpcSystem::render(const Camera& camera, int localTeam) const
{
    Perf::ScopedTimer _t("NpcRender");
    for (const Npc& npc : npcs)
    {
        // Local NPCs are not the local player. Render them through the remote
        // actor path so team outlines and the enemy/teammate presentation apply
        // to every avatar, including the single-mesh monster fallbacks.
        renderNetworkPlayer(npc.body, camera, npc.id, false,
                            localTeam, npc.body.matchTeam);
    }
}

void NpcSystem::drawDebug(const Camera& camera) const
{
    DebugVis::drawNpcDebugStuff(debugInfo(), camera);

    // Toggled from config/npc-difficulty.json (npcDebugVisuals), hot-reloaded.
    if (!DebugVis::masterEnabled() ||
        !NpcDifficultyConfig::instance().settings().npcDebugVisuals)
        return;

    for (const Npc& npc : npcs)
    {
        glm::vec3 eye = npc.body.pos + glm::vec3(0.0f, 0.0f, 0.8f);

        // Line of sight to player target
        glm::vec3 playerEye = npc.sensors.targetPos + glm::vec3(0.0f, 0.0f, 0.8f);
        DebugVis::drawLine(camera, eye, playerEye, glm::vec4(0.0f, 1.0f, 0.0f, 0.3f));

        // Perfect aim direction (yellow)
        glm::vec3 toTarget = playerEye - eye;
        float tLen = glm::length(toTarget);
        if (tLen > 0.1f)
        {
            glm::vec3 idealDir = toTarget / tLen;
            DebugVis::drawLine(camera, eye, eye + idealDir * 10.0f, glm::vec4(1.0f, 1.0f, 0.0f, 0.6f));
        }

        // Where the gun/model is actually pointing (white) — compare to the
        // yellow aim line to see any "shoots to the side" mismatch.
        glm::vec3 facingDir = glm::length(npc.currentFacing) > 0.001f
            ? glm::normalize(npc.currentFacing) : glm::vec3(1.0f, 0.0f, 0.0f);
        DebugVis::drawLine(camera, eye, eye + facingDir * 6.0f, glm::vec4(1.0f, 1.0f, 1.0f, 0.7f));

        // Target point (red sphere)
        DebugVis::drawWireSphere(camera, playerEye, 0.1f, glm::vec4(1.0f, 0.0f, 0.0f, 0.9f));

        // Accuracy info label
        float maxErr = NpcCombat::aimErrorDegrees(npc.difficulty);
        float dist = glm::length(npc.sensors.toTarget);
        glm::vec3 planarFacing = glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f));
        glm::vec3 planarAim = tLen > 0.1f
            ? glm::normalize(glm::vec3(toTarget.x, toTarget.y, 0.0f)) : glm::vec3(0.0f);
        float facingAim = (glm::length(planarFacing) > 0.001f && glm::length(planarAim) > 0.001f)
            ? glm::degrees(std::acos(std::clamp(glm::dot(planarFacing, planarAim), -1.0f, 1.0f)))
            : 0.0f;
        char label[256];
        int n = snprintf(label, sizeof(label), "NPC %u maxErr=%.1fdeg dist=%.1fm facingAim=%.1fdeg",
            npc.id, maxErr, dist, facingAim);
        const WeaponDefinition* wDef = WeaponRegistry::instance().get(npc.body.equippedWeaponId);
        if (wDef)
        {
            auto it = npc.body.weaponRuntimeState().runtimes.find(wDef->id);
            if (it != npc.body.weaponRuntimeState().runtimes.end())
            {
                snprintf(label + n, sizeof(label) - n,
                    " ammo=%d%s cd=%.3f",
                    it->second.currentAmmo,
                    it->second.isReloading ? " RELOAD" : "",
                    npc.attackCooldown);
            }
        }
        DebugVis::drawWorldLabel(eye + glm::vec3(0.0f, 0.0f, 0.5f), label,
            glm::vec4(0.0f, 1.0f, 1.0f, 0.9f));
    }
}

std::vector<DebugVis::NpcDebugInfo> NpcSystem::debugInfo() const
{
    std::vector<DebugVis::NpcDebugInfo> out;
    out.reserve(npcs.size());

    for (const Npc& npc : npcs)
    {
        DebugVis::NpcDebugInfo info;
        info.position = npc.body.pos;
        info.velocity = npc.body.vel + npc.body.externalImpulse;
        info.acceleration = npc.lastAcceleration;
        info.targetPosition = npc.sensors.targetPos;
        info.moveDirection = glm::vec3(npc.lastMoveInput, 0.0f);
        info.pathTarget = npc.stateMachine.wanderTarget;
        info.action = npcStateName(npc.stateMachine.currentState);
        info.difficulty = npc.difficulty;
        info.awarenessRadius = npc.tuning.awarenessRange;
        info.finalSpeed = npc.lastFinalSpeed;
        info.onFloor = npc.sensors.touchFloor;
        info.hasTarget = npc.sensors.hasTarget;
        out.push_back(info);
    }

    return out;
}
