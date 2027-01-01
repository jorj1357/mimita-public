// 07 21 2026, 17 10
/* purpose
* Owns client-side remote entity interpolation and remote movement presentation triggers.
* Filters remote snapshots by server tick, spawn generation, and transform epoch.
* Applies accepted snapshot targets to rendered remote player replicas.
* Does NOT parse sockets, validate client movement reports, or own packet schemas.
* Does NOT simulate authoritative server movement or local prediction.
* Does NOT interpolate across respawn, teleport, or stale lifecycle boundaries.
*/

#include "combat/player-weapon-runtime.h"
#include <nlohmann/json.hpp>
#include "entities/player-geometry.h"
#include "vip/vip-appearance.h"
#include "camera.h"
#include "network/multiplayer-context.h"
#include "game/resident-state-module.h"
#include "network/net_common.h"
#include "network/simulation-constants.h"
#include "network/remote-entity-lifecycle.h"
#include "network/disagreement-visuals.h"
#include "config/networking-config.h"
#include "config/ragdoll-death-config.h"
#include "avatar/avatar.h"
#include "entities/player.h"
#include "entities/player-avatar-animations.h"
#include "config/player-settings.h"
#include "ragdoll/ragdoll-mode.h"
#include "ragdoll/ragdoll-replication.h"
#include "entities/luau-animation-authoring.h"
#include "entities/luau-rig-replication.h"
#include "motion/motion-policy.h"
#include "combat/death-system.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-runtime.h"
#include "combat/weapon-melee-config.h"
#include "network/network-weapons.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "audio/audio.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "debug/jitter-probe.h"
#include "terminal/terminal-state.h"
#include "network/movement-validation-types.h"
#include "physics/movement/movement-types.h"
#include "physics/movement/player-movement-state.h"
#include "gamemode/map-config.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "hot-reload/module-host.h"
#include "modules/api/network-policy-api.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <glm/glm.hpp>
#include <unordered_map>

// Shared online-mode context pointer (defined in main.cpp), used by the
// predicted kill-heal rollback inside clearPredictedDeath so the HP restore and
// the disagreement effect land on the exact same tick.

// Client render world (defined in main.cpp, set at map load). Used by the
// remote-body geometry safety clamp in updateRenderedReplica.

namespace MimitaNet {

bool gNetInterpDebug = false;

namespace {

uint64_t gInterpolationDebugFrame = 0;
double gInterpolationClockStepMs = 0.0;
uint32_t gInterpolationReanchorCount = 0;
double gInterpolationReanchorMagnitudeMs = 0.0;
std::string gInterpolationReanchorReason;

SnapshotTransform transformFromEntity(const SnapshotEntity& entity)
{
    SnapshotTransform transform;
    transform.position = {entity.px, entity.py, entity.pz};
    transform.velocity = {entity.vx, entity.vy, entity.vz};
    transform.yaw = entity.yaw;
    transform.health = entity.health;
    transform.percent = entity.meleePercent;
    transform.meleeShieldFraction = (float)entity.meleeShield / 255.0f;
    transform.onGround = entity.onGround != 0;
    transform.equippedSlot = entity.equippedSlot;
    transform.weaponState = entity.weaponState;
    transform.equippedWeaponDefNetworkId = entity.equippedWeaponDefNetworkId;
    transform.weaponActionIndex = entity.weaponActionIndex;
    transform.weaponActionStartTick = entity.weaponActionStartTick;
    transform.aimDirection = {entity.aimX, entity.aimY, entity.aimZ};
    transform.pingMs = entity.pingMs;
    transform.vipAppearance = MimitaVip::appearanceFromBytes(
        entity.vipTier, entity.vipStyleKind, entity.vipColorR,
        entity.vipColorG, entity.vipColorB, entity.vipFlags);
    transform.receivedMs = nowMs();
    transform.stateFlags = entity.stateFlags;
    transform.sizeScale = entity.sizeScale;
    transform.networkEntityId = entity.networkEntityId;
    transform.transformEpoch = entity.transformEpoch;
    transform.dashSerial = entity.dashSerial;
    transform.groundJumpSerial = entity.groundJumpSerial;
    transform.airJumpSerial = entity.airJumpSerial;
    transform.downDashSerial = entity.downDashSerial;
    transform.directionChangeSerial = entity.directionChangeSerial;
    transform.equipSerial = entity.equipSerial;
    transform.freezeSerial = entity.freezeSerial;
    transform.spawnGeneration = entity.spawnGeneration;
    transform.godballActive = (entity.stateFlags & NET_STATE_GODBALL_ACTIVE) != 0;
    transform.godballPosition = {entity.godballX, entity.godballY, entity.godballZ};
    transform.godballVelocity = {entity.godballVx, entity.godballVy, entity.godballVz};
    transform.ladderIdHash = entity.ladderIdHash;
    transform.ladderSerial = entity.ladderSerial;
    transform.ladderState = entity.ladderState;
    return transform;
}

// Resolve the replicated ladder hash against the client's authoritative authored
// map blocks. Returns nullptr when the ladder was removed or is unknown.
const AuthoredBlock* resolveReplicatedLadder(uint32_t idHash)
{
    if (idHash == 0)
        return nullptr;
    for (const AuthoredBlock& block : MapConfigRegistry::instance().blocks()) {
        if (block.shape == "ladder" && block.enabled &&
            movementLadderIdHash(block.id.c_str()) == idHash)
            return &block;
    }
    return nullptr;
}

const char* ladderDetachReasonName(uint8_t reason)
{
    switch (reason) {
    case 1: return "removed";
    case 2: return "top";
    case 3: return "bottom";
    case 4: return "jump";
    case 5: return "left_volume";
    default: return "none";
    }
}

// Shortest-path angular interpolation (yaw is in radians).
float lerpAngle(float a, float b, float t)
{
    float delta = std::fmod(b - a, 6.28318530718f);
    if (delta > 3.14159265359f) delta -= 6.28318530718f;
    if (delta < -3.14159265359f) delta += 6.28318530718f;
    return a + delta * t;
}

// Builds the render-time snapshot for a remote actor using a continuous
// wall-clock-anchored render clock: `globalRenderTick` is the estimated
// current server time (in 60Hz tick units) and the body is rendered at
// `globalRenderTick - delayTicks`. Because the render time is derived from a
// smooth clock instead of a per-entity accumulator clamped to a target, the
// interpolation alpha is ALWAYS fractional between the two buffered snapshots
// that bracket it — at any frame rate. Reordered bursts and lost-snapshot
// holes pass through the buffer as real time advances; there is no artificial
// "catch-up fast-forward" that made remote bodies freeze-then-jump.
void buildReceiveTimeRender(EntityInterpolationState& interpolation,
                            const RemotePlayerInterpolationConfig& interpCfg,
                            const double delaySeconds,
                            const double globalRenderTick,
                            bool allowExtrapolation,
                            uint32_t linearSnapGapTicks,
                            SnapshotTransform& out)
{
    const uint32_t oldestTick = interpolation.buffer.front().serverTick;
    const uint32_t newestTick = interpolation.buffer.back().serverTick;
    const double previousAlpha = interpolation.sampleAlpha;

    // `linearSnapGapTicks` is 0 for every non-linear mode and nonzero for
    // linear mode (the caller passes motion.linearSnapAfterGapTicks there).
    // linear_never_skip: linear must never render the newest directly — both
    // emergency snaps are bypassed and wide tick gaps freeze instead of bridge.
    const auto& motionCfg = NetworkingConfig::instance()
        .data().remoteMotionSmoothing;
    const bool linearMode = linearSnapGapTicks > 0;
    // ease is a linear-family mode but never hole-freezes (gaps bridge smoothly).
    const bool easeMode = linearMode && motionCfg.renderFilter == "ease";
    const bool linearNeverSkip = linearMode && !easeMode && motionCfg.linearNeverSkip;

    const double delayTicks = delaySeconds * (double)GAMEPLAY_SIMULATION_HZ;
    const double desiredRenderTick = globalRenderTick - delayTicks;
    // Never render ahead of the newest buffered authoritative data. If the
    // render clock runs past the newest snapshot (a clock that ticks slightly
    // faster than the server, or a delayed snapshot), clamp so the body is
    // pinned to the newest real position instead of extrapolating a guessed
    // "where the player is going" lead. A permanent lead is what made remote
    // bodies appear offset ahead of the player's actual position while moving.
    const double cappedRenderTick = std::min(
        desiredRenderTick, (double)newestTick);
    // Monotonic render time: never render earlier than the previous frame,
    // even when the (adaptive) delay deepens. Prevents any backward slide.
    const double prevRenderTick = interpolation.renderTick;
    const double renderTick = (prevRenderTick > cappedRenderTick)
        ? prevRenderTick : cappedRenderTick;
    interpolation.previousRenderTick = prevRenderTick;
    interpolation.renderTickDelta =
        prevRenderTick > 0.0 ? renderTick - prevRenderTick : 0.0;
    interpolation.holding = false;
    interpolation.snappedOrCorrected = false;
    interpolation.renderSampleJumped = false;
    interpolation.sampleOlderTick = oldestTick;
    interpolation.sampleNewerTick = newestTick;
    interpolation.previousSampleAlpha = previousAlpha;
    interpolation.sampleAlpha = 0.0;
    interpolation.sampleAlphaDelta = 0.0;
    interpolation.renderTick = renderTick;
    const double renderStepMs = interpolation.renderTickDelta /
        (double)GAMEPLAY_SIMULATION_HZ * 1000.0;
    const double maxJumpMs = motionCfg.maxRenderTimeJumpSeconds * 1000.0;
    if (prevRenderTick > 0.0 && maxJumpMs > 0.0 &&
        renderStepMs > gInterpolationClockStepMs + maxJumpMs)
    {
        interpolation.renderSampleJumped = true;
        ++interpolation.renderJumpCount;
    }

    // Buffer ran dry: renderTick is newer than everything buffered. Extrapolate
    // along the newest velocity. When extrapolation_keep_moving is set, keep
    // gliding past the time cap with exponentially decaying velocity instead of
    // freezing the body at a fixed spot (a hard hold read as "jitter in one
    // spot, then skip"). Otherwise stop at the cap.
    if (renderTick > (double)newestTick)
    {
        ++interpolation.bufferUnderrunCount;
        const SnapshotTransform& newest = interpolation.buffer.back();
        interpolation.sampleOlderTick = newestTick;
        interpolation.sampleNewerTick = newestTick;
        interpolation.sampleAlpha = 1.0;
        interpolation.sampleAlphaDelta = interpolation.sampleAlpha - previousAlpha;
        if (!allowExtrapolation)
        {
            interpolation.extrapolating = false;
            interpolation.holding = true;
            ++interpolation.holdCount;
            out = interpolation.hasRendered ? interpolation.lastRender : newest;
            return;
        }
        out = newest;
        interpolation.extrapolating = true;
        const double extraTicks = renderTick - (double)newestTick;
        const double extraMs =
            extraTicks / (double)GAMEPLAY_SIMULATION_HZ * 1000.0;
        const double capMs =
            interpCfg.maximumExtrapolationSeconds * 1000.0;
        double moveMs = extraMs;
        if (extraMs > capMs && interpCfg.extrapolationKeepMoving)
        {
            const double beyond = extraMs - capMs;
            const double decayMs = std::max(1.0, capMs * 4.0);
            moveMs = capMs + beyond * std::exp(-beyond / decayMs);
        }
        else if (extraMs > capMs)
        {
            moveMs = capMs;
        }
        glm::vec3 extrapPos = newest.position +
            newest.velocity * (float)(moveMs / 1000.0);
        // A grounded body must never be extrapolated below its last known floor
        // height (a resting player's broadcast vz is ~0 now, but this is the
        // hard guarantee against sinking into the ground during dry spells).
        if (newest.onGround)
            extrapPos.z = std::max(extrapPos.z, newest.position.z);
        out.position = extrapPos;
        if (gNetInterpDebug)
            Debug::log(Debug::Category::Networking,
                "[NETINTERP EXTRAP] id=%u over=%.1fms",
                interpolation.networkEntityId, moveMs);
        out.serverTick = (uint32_t)std::floor(renderTick);
        return;
    }
    interpolation.extrapolating = false;

    // Fresh spawn / very thin buffer: render time older than everything
    // buffered. Hold the oldest snapshot until enough history accumulates;
    // the clock is wall-clock anchored, so it recovers naturally as snapshots
    // arrive (no manual catch-up needed).
    if (renderTick < (double)oldestTick)
    {
        interpolation.holding = true;
        ++interpolation.holdCount;
        out = interpolation.buffer.front();
        out.serverTick = oldestTick;
        interpolation.sampleOlderTick = oldestTick;
        interpolation.sampleNewerTick = oldestTick;
        interpolation.sampleAlpha = 0.0;
        interpolation.sampleAlphaDelta = -previousAlpha;
        return;
    }

    const uint32_t renderFloor = (uint32_t)std::floor(renderTick);
    const SnapshotTransform* older = &interpolation.buffer.front();
    const SnapshotTransform* newer = &interpolation.buffer.back();
    for (size_t i = 0; i + 1 < interpolation.buffer.size(); ++i)
    {
        const SnapshotTransform& a = interpolation.buffer[i];
        const SnapshotTransform& b = interpolation.buffer[i + 1];
        if (a.serverTick <= renderFloor)
        {
            older = &a;
            if (b.serverTick > renderFloor)
            {
                newer = &b;
                break;
            }
        }
        else
        {
            older = &a;
            newer = &b;
            break;
        }
    }

    double alpha = 1.0;
    if (newer->serverTick > older->serverTick)
    {
        alpha = (renderTick - (double)older->serverTick) /
                (double)(newer->serverTick - older->serverTick);
        alpha = std::clamp(alpha, 0.0, 1.0);
    }
    interpolation.sampleOlderTick = older->serverTick;
    interpolation.sampleNewerTick = newer->serverTick;
    interpolation.sampleAlpha = alpha;
    interpolation.sampleAlphaDelta = alpha - previousAlpha;

    // Time-gap protection: a hole wider than the gap threshold (e.g. a long
    // blackout) is a discontinuity, not a velocity bridge. With teleport_gap_snap
    // snap to the newest snapshot rather than sliding a stale straight line
    // across seconds of missing motion; otherwise fall through so the motion
    // filter converges the body smoothly. Short loss gaps interpolate linearly.
    // linear mode may override the threshold via linear_snap_after_gap_ticks.
    // linear_never_skip disables this emergency snap entirely.
    const uint32_t gapTicks = linearSnapGapTicks > 0
        ? linearSnapGapTicks : interpCfg.teleportGapTicks;
    const uint32_t actualGapTicks = newer->serverTick - older->serverTick;
    const float gapDist = glm::length(newer->position - older->position);
    bool snapTicks = actualGapTicks > gapTicks;
    bool snapDistance = gapDist > interpCfg.teleportDistance;
    mimita_network_policy::InterpolationPolicyV1 interpPolicy{};
    interpPolicy.version = mimita_network_policy::ABI_VERSION;
    interpPolicy.structSize = sizeof(interpPolicy);
    interpPolicy.gapTicks = actualGapTicks;
    interpPolicy.teleportGapTicks = gapTicks;
    interpPolicy.gapDistance = gapDist;
    interpPolicy.teleportDistance = interpCfg.teleportDistance;
    interpPolicy.maximumExtrapolationSeconds =
        interpCfg.maximumExtrapolationSeconds;
    if (ModuleHost::instance().networkInterpolationPolicy(&interpPolicy)) {
        snapTicks = interpPolicy.outSnapTicks != 0;
        snapDistance = interpPolicy.outSnapDistance != 0;
    }
    if (!linearNeverSkip && snapTicks && interpCfg.teleportGapSnap)
    {
        interpolation.snappedOrCorrected = true;
        ++interpolation.hardSnapCount;
        out = *newer;
        out.serverTick = newer->serverTick;
        return;
    }

    // Corruption protection: an absurd per-segment distance without a
    // lifecycle change is treated as a teleport. Not a speed limit.
    // linear_never_skip disables this emergency snap entirely.
    if (!linearNeverSkip && snapDistance)
    {
        interpolation.snappedOrCorrected = true;
        ++interpolation.hardSnapCount;
        out = *newer;
        return;
    }

    // linear_never_skip hole freeze: a tick gap wider than
    // linear_hold_gap_ticks is a loss hole / blackout, not a velocity bridge.
    // Bridging it would lerp across the hole with a near-1 alpha in a single
    // frame (the "snap" linear was famous for). Freeze at the last rendered
    // position until the render clock reaches continuous data; the final glide
    // gate then handles the resume smoothly.
    if (linearNeverSkip && interpolation.hasRendered &&
        (uint32_t)(newer->serverTick - older->serverTick) >
            motionCfg.linearHoldGapTicks)
    {
        interpolation.holding = true;
        ++interpolation.holdCount;
        out = interpolation.lastRender;
        out.serverTick = renderFloor;
        return;
    }

    out = (alpha >= 1.0) ? *newer : *older;
    // position_mode: "linear" (default) lerps a straight line between samples.
    if (interpCfg.positionMode == "linear")
        out.position = older->position +
            (newer->position - older->position) * (float)alpha;
    else
        out.position = glm::mix(older->position, newer->position, (float)alpha);
    out.velocity = older->velocity +
        (newer->velocity - older->velocity) * (float)alpha;
    // rotation_mode: "slerp" (default) takes the shortest angular path.
    if (interpCfg.rotationMode == "slerp")
        out.yaw = lerpAngle(older->yaw, newer->yaw, (float)alpha);
    else
        out.yaw = older->yaw + (newer->yaw - older->yaw) * (float)alpha;
    {
        glm::vec3 aim = older->aimDirection * (1.0f - (float)alpha) +
                        newer->aimDirection * (float)alpha;
        if (glm::dot(aim, aim) > 0.000001f)
            out.aimDirection = glm::normalize(aim);
    }
    out.serverTick = renderFloor;
}

double adaptiveDelaySeconds(EntityInterpolationState& interpolation,
                            const NetworkingConfigData& cfg,
                            float dt)
{
    double desired = NetworkingConfig::instance()
        .effectiveRemoteInterpolationDelaySeconds();

    const AdaptiveSnapshotBufferConfig& adaptive =
        cfg.adaptiveSnapshotBuffer;
    if (adaptive.enabled)
    {
        const double minSnapshotDelay =
            cfg.remotePlayers.minimumSnapshotsBeforeRendering > 1
                ? ((double)cfg.remotePlayers.minimumSnapshotsBeforeRendering - 1.0) /
                    (double)GAMEPLAY_SIMULATION_HZ
                : 0.0;
        desired = std::max(desired, adaptive.minimumDelaySeconds);
        desired = std::max(desired, minSnapshotDelay);
        desired = std::max(
            desired,
            (interpolation.estimatedArrivalJitterMs *
             adaptive.jitterMultiplier) / 1000.0);
        // Loss-driven growth: when snapshots arrive gappy, deepen the buffer so
        // the render stays inside it and never falls into extrapolation.
        desired = std::max(
            desired,
            adaptive.minimumDelaySeconds +
            interpolation.recentLossFraction * adaptive.lossDelayBudgetSeconds);
        desired = std::min(desired, adaptive.maximumDelaySeconds);
    }

    if (interpolation.adaptiveDelaySeconds <= 0.0)
    {
        interpolation.adaptiveDelaySeconds = desired;
        return desired;
    }

    const double rateMs = desired > interpolation.adaptiveDelaySeconds
        ? adaptive.increaseRateMsPerSecond
        : adaptive.decreaseRateMsPerSecond;
    const double maxStep = (rateMs / 1000.0) * (double)dt;
    const double delta = desired - interpolation.adaptiveDelaySeconds;
    if (std::abs(delta) <= maxStep)
        interpolation.adaptiveDelaySeconds = desired;
    else
        interpolation.adaptiveDelaySeconds += delta > 0.0 ? maxStep : -maxStep;
    return interpolation.adaptiveDelaySeconds;
}

void clearPredictedDeath(Player& player, const glm::vec3& at,
                         uint32_t entityId, const char* reason,
                         bool showDisagreement)
{
    if (!player.netPredictedDead)
        return;

    // A predicted kill-heal must roll back in the exact same tick the server
    // disagreement effect appears, so the HP restore is never a silent desync.
    // Force the disagreement visual on whenever a pending predicted kill-heal
    // for this entity is being rolled back.
    if (mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active &&
        mimita::game::mpContextPtr()->predictedKillHealPending &&
        mimita::game::mpContextPtr()->predictedKillHealTargetEntityId == entityId)
    {
        showDisagreement = true;
        mpRollbackPredictedKillHeal(*mimita::game::mpContextPtr(), entityId);
    }

    player.dead = false;
    player.netPredictedDead = false;
    player.proceduralFrozen = false;
    player.respawnTimer = 0.0f;
    player.deathAnim = Player::DeathAnimState{};
    // This life never died: a predicted-death ghost must be removed and the
    // next real death must be allowed to present again.
    player.networkDeathPresented = false;
    RagdollModeSystem::instance().removeCorpsesForOwner(entityId);
    Debug::warn(Debug::Category::Networking,
        "[NET PREDICTED DEATH ROLLBACK] entityId=%u reason=%s pos=(%.2f,%.2f,%.2f)\n",
        entityId, reason ? reason : "unknown", at.x, at.y, at.z);

    if (showDisagreement &&
        NetworkingConfig::instance().data().disagreement.enabled)
    {
        DisagreementEvent ev;
        ev.timeMs = nowMs();
        ev.reason = DISAGREEMENT_INVALID_STATE;
        ev.position = at;
        ev.correction = glm::vec3(0.0f);
        ev.targetPlayerId = entityId;
        ev.description = reason ? reason : "PREDICTED DEATH ROLLBACK";
        spawnDisagreementEffect(ev);
        logDisagreement(ev);
    }
}

int applyPredictedHealthOverlay(Player& player,
                                EntityInterpolationState& interpolation,
                                int authoritativeHealth)
{
    const uint64_t now = nowMs();
    const double timeoutMs = NetworkingConfig::instance()
        .data().retries.attackRequestTimeoutMs;

    if (interpolation.predictedHealthCap >= 0 &&
        authoritativeHealth <= interpolation.predictedHealthCap)
    {
        interpolation.pendingPredictedDamage = 0;
        interpolation.predictedHealthCap = -1;
    }
    else if (interpolation.predictedHealthCap >= 0 &&
             interpolation.predictedHealthUpdatedMs != 0 &&
             now >= interpolation.predictedHealthUpdatedMs &&
             (double)(now - interpolation.predictedHealthUpdatedMs) > timeoutMs)
    {
        interpolation.pendingPredictedDamage = 0;
        interpolation.predictedHealthCap = -1;
        ++interpolation.predictedHealthRollbackCount;
        if (authoritativeHealth > 0)
            clearPredictedDeath(player, player.pos, interpolation.networkEntityId,
                                "PREDICTED HIT TIMEOUT", false);
    }

    if (interpolation.predictedHealthCap >= 0)
        return std::min(authoritativeHealth, interpolation.predictedHealthCap);
    return authoritativeHealth;
}

void logInterpolationState(EntityInterpolationState& interpolation,
                           uint32_t entityId,
                           const glm::vec3& rawPos,
                           const glm::vec3& finalPos)
{
    JitterProbe::sampleInterpolation(
        entityId, interpolation.sampleAlpha, interpolation.sampleAlphaDelta,
        interpolation.lastFinalRenderDelta,
        interpolation.lastFinalRenderVerticalDelta,
        interpolation.hardSnapCount, interpolation.bufferUnderrunCount,
        interpolation.holdCount, interpolation.holding,
        interpolation.extrapolating, interpolation.renderSampleJumped,
        interpolation.buffer.size());

    const NetworkingConfigData& cfg = NetworkingConfig::instance().data();
    if (!gNetInterpDebug && !cfg.debug.logInterpolationState)
        return;

    const uint64_t now = nowMs();
    const double rateHz = std::max(0.1, cfg.debug.interpolationLogRateHz);
    const uint64_t intervalMs = (uint64_t)std::max(1.0, 1000.0 / rateHz);
    const bool alphaJump =
        cfg.debug.detectInterpolationJitter &&
        std::abs(interpolation.sampleAlphaDelta) >
            cfg.debug.maxAllowedAlphaJump;
    const bool forced = interpolation.renderSampleJumped || alphaJump ||
        interpolation.snappedOrCorrected;
    if (!forced && interpolation.lastInterpolationDebugLogMs != 0 &&
        now - interpolation.lastInterpolationDebugLogMs < intervalMs)
        return;

    interpolation.lastInterpolationDebugLogMs = now;

    double spanMs = 0.0;
    if (interpolation.buffer.size() >= 2)
    {
        spanMs = (double)(interpolation.buffer.back().serverTick -
                          interpolation.buffer.front().serverTick) *
                 (1000.0 / (double)GAMEPLAY_SIMULATION_HZ);
    }
    const double renderDtMs = interpolation.renderTickDelta /
        (double)GAMEPLAY_SIMULATION_HZ * 1000.0;
    const double delayTicks = interpolation.adaptiveDelaySeconds *
        (double)GAMEPLAY_SIMULATION_HZ;

    Debug::warn(Debug::Category::Networking,
        "[NETINTERP STATE] frame=%llu nowMs=%llu id=%u latest=%u older=%u newer=%u "
        "buf=%zu spanMs=%.1f delayMs=%.1f delayTicks=%.2f renderTick=%.3f "
        "renderDtMs=%.2f jumped=%d alpha=%.3f alphaDt=%.3f extrap=%d hold=%d "
        "snap=%d reanchors=%u reanchorReason=%s reanchorMs=%.1f raw=(%.2f,%.2f,%.2f) "
        "final=(%.2f,%.2f,%.2f) dFinal=%.3f dz=%.3f vz=%.2f hardSnaps=%u "
        "underruns=%u predDmg=%d hpCap=%d\n",
        (unsigned long long)gInterpolationDebugFrame,
        (unsigned long long)now,
        entityId,
        interpolation.target.serverTick,
        interpolation.sampleOlderTick,
        interpolation.sampleNewerTick,
        interpolation.buffer.size(),
        spanMs,
        interpolation.adaptiveDelaySeconds * 1000.0,
        delayTicks,
        interpolation.renderTick,
        renderDtMs,
        (int)interpolation.renderSampleJumped,
        interpolation.sampleAlpha,
        interpolation.sampleAlphaDelta,
        (int)interpolation.extrapolating,
        (int)interpolation.holding,
        (int)interpolation.snappedOrCorrected,
        (unsigned)gInterpolationReanchorCount,
        gInterpolationReanchorReason.empty()
            ? "none" : gInterpolationReanchorReason.c_str(),
        gInterpolationReanchorMagnitudeMs,
        rawPos.x, rawPos.y, rawPos.z,
        finalPos.x, finalPos.y, finalPos.z,
        interpolation.lastFinalRenderDelta,
        interpolation.lastFinalRenderVerticalDelta,
        interpolation.lastFinalRenderVerticalVelocity,
        (unsigned)interpolation.hardSnapCount,
        (unsigned)interpolation.bufferUnderrunCount,
        interpolation.pendingPredictedDamage,
        interpolation.predictedHealthCap);
}

} // anonymous namespace

bool pushInterpolationTarget(
    EntityInterpolationState& interpolation,
    const SnapshotEntity& entity,
    uint32_t serverTick)
{
    if (interpolation.hasTarget)
    {
        // Lifecycle freshness always enforced: a sample from an older spawn
        // generation or transform epoch is a previous life and must never feed
        // this life's interpolation history.
        if (!movementSnapshotLifecycleFresh(
                entity.spawnGeneration, entity.transformEpoch,
                interpolation.lastSpawnGeneration,
                interpolation.lastSnapshotTransformEpoch))
        {
            ++interpolation.staleSnapshotCount;
            return false;
        }
        // Tick ordering: a sample older than the newest seen is normally
        // rejected. With allow_out_of_order_insertion it is still accepted if
        // it lands inside the buffered tick window (it fills a hole left by a
        // reordered/dropped packet) — safe because the render clock is
        // monotonic and the buffer stays ascending by serverTick.
        const bool allowOutOfOrder = NetworkingConfig::instance()
            .data().snapshotBuffer.allowOutOfOrderInsertion;
        const bool bufferHasFront = !interpolation.buffer.empty();
        const bool fillsHole = allowOutOfOrder && bufferHasFront &&
            serverTick >= interpolation.buffer.front().serverTick;
        if (serverTick < interpolation.lastServerTick && !fillsHole)
        {
            ++interpolation.outOfOrderSnapshotCount;
            return false;
        }
    }

    SnapshotTransform next = transformFromEntity(entity);
    next.serverTick = serverTick;
    if (interpolation.hasTarget)
    {
        if (serverTick < interpolation.lastServerTick)
            ++interpolation.outOfOrderSnapshotCount;
        else if (serverTick > interpolation.lastServerTick &&
                 interpolation.lastSnapshotArrivalMs != 0)
        {
            const double expectedMs =
                (double)(serverTick - interpolation.lastServerTick) *
                (1000.0 / (double)GAMEPLAY_SIMULATION_HZ);
            const double actualMs =
                next.receivedMs >= interpolation.lastSnapshotArrivalMs
                    ? (double)(next.receivedMs - interpolation.lastSnapshotArrivalMs)
                    : 0.0;
            const double sample = std::abs(actualMs - expectedMs);
            const double smoothing = NetworkingConfig::instance()
                .data().adaptiveSnapshotBuffer.arrivalJitterSmoothing;
            interpolation.estimatedArrivalJitterMs +=
                (sample - interpolation.estimatedArrivalJitterMs) * smoothing;

            // Loss-fraction EMA: gap > 1 tick (a dropped snapshot) raises it,
            // a normal 1-tick gap decays it. Drives loss-based buffer growth.
            const auto& lossCfg = NetworkingConfig::instance()
                .data().adaptiveSnapshotBuffer;
            const double tickGap =
                (double)(serverTick - interpolation.lastServerTick);
            const double lossSample = lossCfg.lossGapTicks > 0.0
                ? std::min(1.0, (tickGap - 1.0) / (double)lossCfg.lossGapTicks)
                : 1.0;
            interpolation.recentLossFraction +=
                (lossSample - interpolation.recentLossFraction) *
                lossCfg.lossSmoothing;
        }
    }
    interpolation.lastSnapshotArrivalMs = next.receivedMs;
    const bool newLifecycle = interpolation.hasTarget &&
        ((entity.spawnGeneration != 0 &&
          entity.spawnGeneration != interpolation.lastSpawnGeneration) ||
         (entity.transformEpoch != 0 &&
          entity.transformEpoch != interpolation.lastTransformEpoch));

    // `interpolation.target` is the newest authoritative sample (used for
    // respawn snaps, thin-buffer seeding, and shooter re-base). An out-of-order
    // older sample may fill the interpolation buffer below, but it must never
    // regress the target. `previous` stays the target from one tick ago.
    const bool advancesTarget =
        !interpolation.hasTarget ||
        serverTick >= interpolation.target.serverTick;
    if (advancesTarget)
    {
        if (interpolation.hasTarget && !newLifecycle) {
            interpolation.previous = interpolation.target;
            interpolation.hasPrevious = true;
        } else {
            interpolation.previous = next;
            interpolation.hasPrevious = true;
        }
        interpolation.target = next;
        interpolation.hasTarget = true;
        interpolation.networkEntityId = entity.networkEntityId;
        interpolation.displayName = entity.displayName;
        if (serverTick > interpolation.lastServerTick)
            interpolation.lastServerTick = serverTick;
        interpolation.lastSpawnGeneration = entity.spawnGeneration;
        if (entity.transformEpoch != 0)
            interpolation.lastSnapshotTransformEpoch = entity.transformEpoch;
    }

    // ── Tick-ordered snapshot buffer (time-based interpolation) ─────
    const auto& interpCfg = NetworkingConfig::instance().data().remotePlayers;
    const auto& motionCfg =
        NetworkingConfig::instance().data().remoteMotionSmoothing;

    // Auto-size the buffer so it always spans the configured render delay.
    // linear_max_delay_ticks can far exceed maximum_buffered_snapshots (the
    // old fixed 64), which made the render time fall below the buffer's oldest
    // sample and step instead of glide at high delays. The buffer now holds at
    // least max(maximum_buffered_snapshots, linear_max_delay_ticks + margin).
    const std::size_t bufferCap = std::max<std::size_t>(
        interpCfg.maximumBufferedSnapshots,
        (std::size_t)motionCfg.linearMaxDelayTicks + 16);

    // Lifecycle change (respawn/teleport) resets the buffer so the render
    // snaps to the new life instead of smearing across it.
    if (newLifecycle && interpCfg.snapOnRespawn)
        interpolation.buffer.clear();

    // Same-tick duplicate: replace in place (keep latest state).
    for (auto it = interpolation.buffer.begin(); it != interpolation.buffer.end(); ++it)
    {
        if (it->serverTick == serverTick)
        {
            *it = next;
            ++interpolation.duplicateSnapshotCount;
            return true;
        }
    }

    // Out-of-order insertion keeps the buffer ascending by serverTick.
    auto insertIt = interpolation.buffer.begin();
    while (insertIt != interpolation.buffer.end() && insertIt->serverTick < serverTick)
        ++insertIt;
    interpolation.buffer.insert(insertIt, next);

    while (interpolation.buffer.size() > bufferCap)
        interpolation.buffer.pop_front();

    return true;
}

bool mpApplyPredictedDamage(MultiplayerContext& ctx, uint32_t entityId,
                            int damage, bool npc)
{
    if (!NetworkingConfig::instance().data().prediction.predictDamage)
    {
        printf("[NET PREDICT DAMAGE SKIP] entityId=%u damage=%d npc=%d reason=predictDamage=false\n",
               entityId, damage, (int)npc);
        return false;
    }
    if (entityId == 0 || damage <= 0)
        return false;
    auto& replicas = npc ? ctx.remoteNpcs : ctx.remotePlayers;
    auto& states = npc ? ctx.remoteNpcInterpolation : ctx.remotePlayerInterpolation;
    auto playerIt = replicas.find(entityId);
    auto stateIt = states.find(entityId);
    if (playerIt == replicas.end() || stateIt == states.end())
        return false;

    EntityInterpolationState& interpolation = stateIt->second;
    Player& replica = playerIt->second;
    if (interpolation.hasTarget)
    {
        const bool staleLife = npc
            ? (interpolation.target.transformEpoch != 0 &&
               replica.networkTransformEpoch != 0 &&
               interpolation.target.transformEpoch != replica.networkTransformEpoch)
            : (interpolation.target.spawnGeneration != 0 &&
               replica.spawnGeneration != 0 &&
               interpolation.target.spawnGeneration != replica.spawnGeneration);
        if (staleLife)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "net.prediction.damage.skipped_stale_life", std::to_string(entityId),
                "skipped prediction because the authoritative target life already advanced",
                ctx.latestServerTick,
                nlohmann::json{{"entity", entityId}, {"npc", npc},
                               {"rendered_epoch", npc ? (uint32_t)replica.networkTransformEpoch
                                                      : replica.spawnGeneration},
                               {"target_epoch", npc ? (uint32_t)interpolation.target.transformEpoch
                                                    : interpolation.target.spawnGeneration}});
            return false;
        }
    }
    const int baseHealth = std::max(0, replica.currentHp);
    const int predictedHealth = std::max(0, baseHealth - damage);
    if (interpolation.predictedHealthCap < 0)
        interpolation.predictedHealthCap = predictedHealth;
    else
        interpolation.predictedHealthCap =
            std::min(interpolation.predictedHealthCap, predictedHealth);
    interpolation.pendingPredictedDamage =
        std::max(0, interpolation.pendingPredictedDamage + damage);
    interpolation.predictedHealthUpdatedMs = nowMs();
    replica.currentHp = interpolation.predictedHealthCap;

    Debug::log(Debug::Category::Networking,
        "[NET PREDICTED DAMAGE] entityId=%u npc=%d damage=%d displayHp=%d pending=%d",
        entityId, (int)npc, damage, replica.currentHp,
        interpolation.pendingPredictedDamage);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "net.prediction.damage.applied", std::to_string(entityId),
        "client applied predicted damage to a remote actor", ctx.latestServerTick,
        nlohmann::json{{"entity", entityId}, {"npc", npc},
                       {"damage", damage}, {"display_hp", replica.currentHp},
                       {"pending_predicted_damage", interpolation.pendingPredictedDamage}});
    return true;
}

void mpConfirmPredictedDamage(MultiplayerContext& ctx, uint32_t entityId,
                              int healthAfter, bool killed, bool npc)
{
    if (entityId == 0)
        return;
    auto& replicas = npc ? ctx.remoteNpcs : ctx.remotePlayers;
    auto& states = npc ? ctx.remoteNpcInterpolation : ctx.remotePlayerInterpolation;
    auto playerIt = replicas.find(entityId);
    auto stateIt = states.find(entityId);
    if (playerIt == replicas.end() || stateIt == states.end())
    {
        printf("[NET CONFIRM DAMAGE] entityId=%u npc=%d NOT FOUND in replicas\n",
               entityId, (int)npc);
        return;
    }

    EntityInterpolationState& interpolation = stateIt->second;
    Player& replica = playerIt->second;
    healthAfter = std::max(0, healthAfter);

    printf("[NET CONFIRM DAMAGE] entityId=%u npc=%d healthBefore=%d healthAfter=%d "
           "predictedCap=%d killed=%d\n",
           entityId, (int)npc, replica.currentHp, healthAfter,
           interpolation.predictedHealthCap, (int)killed);

    const bool predictedDeathRollback = !killed && replica.netPredictedDead;
    if (predictedDeathRollback)
    {
        clearPredictedDeath(replica, replica.pos, entityId,
                            "PREDICTED KILL SERVER SURVIVED", true);
    }

    interpolation.pendingPredictedDamage = 0;
    // A confirmed kill means the entity died and its server-respawned body
    // immediately returns to positive authoritative health (NPC respawn is
    // instant, so the client may never see a health-0 snapshot). Keeping the
    // cap at 0 would pin displayHealth at 0 until the attack-request timeout,
    // hiding the respawned body. Clear the overlay entirely so the
    // authoritative snapshot health drives the display directly.
    if (killed)
        interpolation.predictedHealthCap = -1;
    else
        interpolation.predictedHealthCap = healthAfter;

    interpolation.predictedHealthUpdatedMs = nowMs();
    ++interpolation.predictedHealthConfirmCount;
    const int healthBefore = replica.currentHp;
    replica.currentHp = killed ? 0 : healthAfter;

    Debug::log(Debug::Category::Networking,
        "[NET PREDICTED DAMAGE CONFIRM] entityId=%u npc=%d healthAfter=%d killed=%d cap=%d pending=%d",
        entityId, (int)npc, healthAfter, (int)killed,
        interpolation.predictedHealthCap,
        interpolation.pendingPredictedDamage);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "net.prediction.damage.confirmed", std::to_string(entityId),
        "server confirmed damage for a client prediction", ctx.latestServerTick,
        nlohmann::json{{"entity", entityId}, {"npc", npc},
                       {"health_before", healthBefore},
                       {"health_after", healthAfter}, {"killed", killed},
                       {"max_health", replica.maxHp},
                       {"predicted_cap", interpolation.predictedHealthCap},
                       {"confirm_count", interpolation.predictedHealthConfirmCount}});
}

void mpRollbackPredictedDamage(MultiplayerContext& ctx, uint32_t entityId,
                               bool npc, const char* reason)
{
    if (entityId == 0)
        return;
    auto& replicas = npc ? ctx.remoteNpcs : ctx.remotePlayers;
    auto& states = npc ? ctx.remoteNpcInterpolation : ctx.remotePlayerInterpolation;
    auto playerIt = replicas.find(entityId);
    auto stateIt = states.find(entityId);
    if (playerIt == replicas.end() || stateIt == states.end())
        return;

    EntityInterpolationState& interpolation = stateIt->second;
    Player& replica = playerIt->second;
    interpolation.pendingPredictedDamage = 0;
    interpolation.predictedHealthCap = -1;
    interpolation.predictedHealthUpdatedMs = 0;
    ++interpolation.predictedHealthRollbackCount;
    if (interpolation.hasTarget)
        replica.currentHp = interpolation.target.health;
    clearPredictedDeath(replica, replica.pos, entityId,
                        reason ? reason : "PREDICTED HIT ROLLBACK", false);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Errors,
        "net.prediction.damage.rollback", std::to_string(entityId),
        "client rolled back predicted damage after server disagreement",
        ctx.latestServerTick,
        nlohmann::json{{"entity", entityId}, {"npc", npc},
                       {"reason", reason ? reason : "predicted-hit-rollback"},
                       {"rollback_count", interpolation.predictedHealthRollbackCount}});
}

void mpApplyPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId, bool npc)
{
    // Only one pending predicted heal at a time; the first unresolved kill owns
    // it until it is confirmed or rolled back.
    if (!mimita::game::playerPtr() || entityId == 0 || ctx.predictedKillHealPending)
        return;
    ctx.predictedKillHealPending = true;
    ctx.predictedKillHealTargetEntityId = entityId;
    ctx.predictedKillHealTargetIsNpc = npc;
    ctx.predictedKillHealBeforeHp = mimita::game::playerPtr()->currentHp;
    DeathSystem::instance().healKillerToFull(*mimita::game::playerPtr(), mimita::game::playerPtr()->username);
    Debug::log(Debug::Category::Networking,
        "[NET PREDICTED KILL HEAL] target=%u npc=%d before=%d hp=%d\n",
        entityId, (int)npc, ctx.predictedKillHealBeforeHp, mimita::game::playerPtr()->currentHp);
}

void mpConfirmPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId)
{
    if (!ctx.predictedKillHealPending)
        return;
    if (entityId != ctx.predictedKillHealTargetEntityId)
        return;
    ctx.predictedKillHealPending = false;
    Debug::log(Debug::Category::Networking,
        "[NET PREDICTED KILL HEAL CONFIRMED] target=%u hp=%d\n",
        entityId, mimita::game::playerPtr() ? mimita::game::playerPtr()->currentHp : -1);
}

void mpRollbackPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId)
{
    if (!ctx.predictedKillHealPending)
        return;
    if (entityId != ctx.predictedKillHealTargetEntityId)
        return;
    ctx.predictedKillHealPending = false;
    if (mimita::game::playerPtr())
    {
        mimita::game::playerPtr()->currentHp = ctx.predictedKillHealBeforeHp;
        Debug::log(Debug::Category::Networking,
            "[NET PREDICTED KILL HEAL ROLLBACK] target=%u hp=%d\n",
            entityId, mimita::game::playerPtr()->currentHp);
    }
}

static void resetPresentationAfterRespawn(Player& player,
                                          const SnapshotTransform& target,
                                          uint32_t entityId)
{
    const bool presentedBefore = player.networkDeathPresented;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "client.death.presentation.reset", std::to_string(entityId),
        "client reset death presentation state for a new life", target.serverTick,
        { {"actor_id", entityId},
          {"health_before", player.currentHp},
          {"target_health", target.health},
          {"net_predicted_dead_before", player.netPredictedDead},
          {"network_death_presented_before", presentedBefore},
          {"position", {target.position.x, target.position.y, target.position.z}} },
        __FILE__, __LINE__, __FUNCTION__);

    player.proceduralFrozen = false;
    player.dead = false;
    player.netPredictedDead = false;
    player.networkDeathPresented = false;
    player.deathAnim = Player::DeathAnimState{};
    player.currentHp = target.health;
    player.maxHp = target.health;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "client.death.presentation.reset.complete", std::to_string(entityId),
        "client death presentation state reset complete", target.serverTick,
        { {"actor_id", entityId},
          {"target_health", target.health},
          {"net_predicted_dead_after", player.netPredictedDead},
          {"network_death_presented_after", player.networkDeathPresented},
          {"position", {target.position.x, target.position.y, target.position.z}} },
        __FILE__, __LINE__, __FUNCTION__);

    // Walking/idle animation state
    player.footstepTimer = 0.0f;
    player.animStateTime = 0.0f;
    player.currentAnimName = "idle";
    player.proceduralTime = 0.0f;
    player.previousProceduralVelocity = glm::vec3(0.0f);
    player.previousMove01 = 0.0f;

    // Dash pose state
    player.dashPoseTimer = -1.0f;
    player.forceDashPose = false;
    player.dash.didDash = false;
    player.dash.didDownDash = false;

    // Freeze pose state
    player.freezePoseTimer = -1.0f;
    player.freezePoseActive = false;
    player.freeze.freezeActive = false;
    player.freeze.didFreeze = false;

    // Body-part and physical-body poses
    for (PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
        part.pose = ProceduralPose{};
        part.perfectPose = ProceduralPose{};
        part.translationSpring = SpringState{};
        part.rotationSpring = SpringState{};
        part.damageHoleCount = 0;
        part.damageHoleThrough = false;
    }

    // Legacy layers and model world transforms
    player.syncLegacyStateToLayers();
    player.updateModelWorldTransforms();

    // Re-resolve equipped weapon from the replicated slot
    player.equippedWeaponId.clear();
    player.hasValidWeapon = false;
    if (target.equippedSlot >= 1) {
        auto reg = WeaponRegistry::instance().all();
        for (const auto& w : reg) {
            if (w.second.slot == target.equippedSlot) {
                player.equippedWeaponId = w.first;
                player.hasValidWeapon = true;
                break;
            }
        }
    }

    // Re-seed presentation serial baselines so the new life never replays
    // events that already occurred in the previous life.
    baselinePresentationSerials(player, target);

    printf("[NET PRESENTATION RESPAWN] entityId=%u epoch=%u pos=(%.2f,%.2f,%.2f)\n",
           target.networkEntityId, (unsigned)target.transformEpoch,
           target.position.x, target.position.y, target.position.z);
}

// Post-filter geometry safety clamp for rendered remote bodies. After all
// interpolation + motion filters have produced the final render position, push
// the body's capsule out of any world triangle it penetrates. Reuses the same
// capsule-vs-triangle solver the local player's collision uses, so local and
// remote bodies follow the same "never inside geometry" rule. Runs on the
// client only; the server already simulates NPCs against its own collision
// world, so authoritative targets are valid — this corrects the render side.
void resolveRemoteBodyAgainstGeometry(
    Player& player, EntityInterpolationState& interpolation, const World& world)
{
    if (world.collision().collisionMesh.empty())
        return;
    const auto& motion = NetworkingConfig::instance().data().remoteMotionSmoothing;
    if (!motion.geometrySafeEnabled)
        return;

    const Capsule cap = player.getCapsule();
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world,
        makeSweptCapsuleAABB(cap, glm::vec3(0.0f)),
        0.25f, candidates, "remote-geometry-safety");
    if (candidates.empty())
        return;

    std::vector<RecoveryContact> contacts =
        collectCapsuleRecoveryContacts(world, cap, candidates, "remote-geometry-safety");
    if (contacts.empty())
        return;

    glm::vec3 correction = solveBatchedCorrection(
        contacts, (float)motion.geometrySafeSlopUnits, nullptr, nullptr,
        glm::vec3(0.0f), player.pos);
    if (!std::isfinite(correction.x) || !std::isfinite(correction.y) ||
        !std::isfinite(correction.z) ||
        glm::dot(correction, correction) < 1e-10f)
        return;

    player.pos += correction;
    // Keep filter state coherent so the spring/ease/linear state cannot re-pull
    // the body into geometry on the next frame.
    interpolation.renderSpring.value += correction;
    interpolation.lastRender.position += correction;

    Debug::logThrottled(Debug::Category::Networking,
        "remote-geometry-safety", 0.25f,
        "[REMOTE GEOMETRY SAFETY] id=%u corr=%.3f pos=(%.2f,%.2f,%.2f)\n",
        interpolation.networkEntityId, glm::length(correction),
        player.pos.x, player.pos.y, player.pos.z);
}

void updateRenderedReplica(
    Player& player,
    EntityInterpolationState& interpolation,
    double renderTick,
    float dt,
    bool spawnDeathEffects,
    bool luauPoseOwned)
{
    player.remotePresentationReplica = true;
    if (!interpolation.hasTarget)
        return;

    player.dash.didDash = false;

    const auto& interpCfg = NetworkingConfig::instance().data().remotePlayers;
    const auto& motion = NetworkingConfig::instance().data().remoteMotionSmoothing;

    const uint32_t entityId = interpolation.networkEntityId;
    const uint16_t targetEpoch = interpolation.target.transformEpoch;
    const uint32_t targetSpawnGen = interpolation.target.spawnGeneration;
    player.networkTransformEpoch = targetEpoch;

    // ── Detect respawn via lifecycle change ──────────────────────────
    // A new life is signalled by EITHER a transformEpoch change OR a
    // spawnGeneration change (the server bumps both on respawn). Detect on
    // both so a missed epoch (e.g. a dropped snapshot) still snaps the body to
    // the new spawn instead of leaving it frozen/invisible. Hard-snap
    // interpolation position and run the presentation reset. The very first
    // render of a brand-new entity (both baselines still 0) is not a respawn.
    bool respawned = false;
    const bool epochChanged =
        targetEpoch != 0 && targetEpoch != interpolation.lastTransformEpoch;
    const bool spawnGenChanged =
        targetSpawnGen != 0 && interpolation.lastSpawnGeneration != 0 &&
        targetSpawnGen != interpolation.lastSpawnGeneration;
    if (epochChanged || spawnGenChanged)
    {
        if (interpolation.lastTransformEpoch != 0 ||
            interpolation.lastSpawnGeneration != 0)
        {
            // Lifecycle changed while entity was alive → respawn
            const bool wasDead = interpolation.previous.health <= 0;
            const bool nowAlive = interpolation.target.health > 0;
            if (wasDead || nowAlive ||
                interpolation.lastTransformEpoch != 0 ||
                interpolation.lastSpawnGeneration != 0)
            {
                // Hard-snap position: no lerp from corpse to spawn
                resetPresentationAfterRespawn(player, interpolation.target, entityId);
                respawned = true;
                printf("[NET EPOCH RESPAWN] entityId=%u oldEpoch=%u newEpoch=%u "
                       "oldGen=%u newGen=%u wasDead=%d nowAlive=%d pos=(%.2f,%.2f,%.2f)\n",
                       entityId, (unsigned)interpolation.lastTransformEpoch,
                       (unsigned)targetEpoch,
                       (unsigned)interpolation.lastSpawnGeneration,
                       (unsigned)targetSpawnGen, (int)wasDead, (int)nowAlive,
                       interpolation.target.position.x,
                       interpolation.target.position.y,
                       interpolation.target.position.z);
            }
        }
        interpolation.lastTransformEpoch = targetEpoch;
        interpolation.lastSpawnGeneration = targetSpawnGen;
    }

    // ── Render state at one consistent view time ─────────────────────
    // One rule: position, velocity, yaw, aim, animation state, and weapon all
    // come from the SAME render-time snapshot, so the body can never desync
    // from its own animation or shots. The render snapshot is produced at
    // `estimatedServerNow - delay` on a continuous wall-clock clock, so the
    // interpolation alpha is always fractional (smooth at any frame rate; no
    // freeze/jump from a clamped catch-up clock).
    const NetworkingConfigData& netCfg = NetworkingConfig::instance().data();
    // "ease" is a linear-family mode (same lerp, delay, deadzone, glide gates)
    // but always extrapolates and never hole-freezes; it also runs a persistent
    // tight-inertia filter (see the ease branch below) instead of raw output.
    const bool isRawLinear = (motion.renderFilter == "linear");
    const bool isEase = (motion.renderFilter == "ease");
    const bool linearMode = isRawLinear || isEase;
    // linear mode uses an adaptive loss buffer whose depth grows smoothly with
    // jitter and loss (driven by the arrival-jitter / loss-fraction EMA from
    // pushInterpolationTarget), clamped to [linear_min_delay_ticks,
    // linear_max_delay_ticks] in ticks. A good connection stays at the base
    // linear_delay_ticks; a lossy/jittery one deepens so the render never runs
    // out of packets (no extrapolation/hold pops). Because the render time is
    // monotonic (see buildReceiveTimeRender), delay changes never slide the
    // body backward. linear_max_delay_ticks == 0 → fixed at linear_delay_ticks.
    const double delaySeconds = [&]() -> double {
        if (!linearMode)
            return adaptiveDelaySeconds(interpolation, netCfg, dt);
        double delayTicks = (double)motion.linearDelayTicks;
        if (motion.linearMaxDelayTicks > 0)
        {
            const double minT = (double)(motion.linearMinDelayTicks > 0
                ? motion.linearMinDelayTicks : motion.linearDelayTicks);
            const double maxT = (double)motion.linearMaxDelayTicks;
            const double jitterTicks =
                interpolation.estimatedArrivalJitterMs *
                (double)motion.linearDelayJitterMultiplier *
                netCfg.adaptiveSnapshotBuffer.jitterMultiplier / 1000.0 *
                (double)GAMEPLAY_SIMULATION_HZ;
            const double lossFrac = interpolation.recentLossFraction *
                (double)motion.linearDelayLossWeight;
            const double lossTicks = lossFrac * (maxT - minT);
            const double desiredTicks = (double)motion.linearDelayTicks +
                jitterTicks + lossTicks;
            delayTicks = std::clamp(desiredTicks, minT, maxT);
        }
        const double delay = delayTicks / (double)GAMEPLAY_SIMULATION_HZ;
        // Feed the effective delay back so the shot-rewind tick
        // (mpFireRenderTick) validates against the exact pose linear rendered.
        interpolation.adaptiveDelaySeconds = delay;
        return delay;
    }();

    SnapshotTransform render = interpolation.target;

    if (!interpCfg.directRender && interpCfg.enabled)
    {
        if (interpolation.buffer.size() >= 2)
        {
            // `renderTick` is the estimated current server tick (ticks). The
            // render time is that minus the delay; the interpolation alpha is
            // always fractional, so the body moves smoothly at any frame rate.
            // linear mode never extrapolates when holding on dry; other modes
            // honor interpCfg.allowExtrapolation. ease ALWAYS extrapolates so it
            // never freezes on a dry buffer.
            const bool allowExtrap = linearMode
                ? (isEase || (motion.linearAllowExtrapolation && !motion.linearHoldOnDry))
                : interpCfg.allowExtrapolation;
            buildReceiveTimeRender(
                interpolation, interpCfg, delaySeconds, renderTick,
                allowExtrap,
                linearMode ? motion.linearSnapAfterGapTicks : 0u,
                render);
        }
        else if (linearMode && interpolation.hasRendered)
        {
            // linear mode: too few snapshots for a segment — HOLD the last
            // rendered position (never snap to the newest packet directly).
            render = interpolation.lastRender;
        }
        else
        {
            // First render / fresh spawn (or a non-linear mode's thin buffer):
            // seed from the newest authoritative state. No freeze-hold of a
            // stale render: the wall-clock render clock recovers on its own as
            // snapshots accumulate.
            render = interpolation.target;
        }
    }

    glm::vec3 renderPos = render.position;
    const float renderYaw = render.yaw;
    const glm::vec3 renderAim = render.aimDirection;
    interpolation.lastRawInterpolatedPosition = render.position;

    // ── Post-interpolation motion filter ─────────────────────────────
    // "direct":  set the position directly (no smoothing).
    // "bounded": move toward the interpolated target at a capped speed so a
    //            discontinuity (loss hole, extrapolation resume, blackout)
    //            converges over a few frames instead of snapping. Normal smooth
    //            motion and dashes pass through (target tracks the body).
    // "spring":  always-on critically-damped spring — literally cannot snap;
    //            adds a few ms of follow-lag on fast turns.
    // "ease":    persistent tight-inertia integrator (see the ease branch):
    //            direct-feeling velocity-following with a gentle capped pull to
    //            the exact target, so it never freezes and never snaps.
    if (interpolation.hasRendered && !respawned && !interpCfg.directRender &&
        !isRawLinear)
    {
        const float safeDt = std::min(dt, 0.05f);

        // Seed the persistent filter state on the first filtered frame (fresh
        // entity or after a respawn reset) so spring/hybrid/ease start from the
        // first real rendered position instead of the world origin.
        if (!interpolation.renderFilterSeeded)
        {
            interpolation.renderSpring.value = renderPos;
            interpolation.renderSpring.velocity = render.velocity;
            interpolation.renderSpringTargetVel = render.velocity;
            interpolation.renderFilterSeeded = true;
        }

        if (motion.renderFilter == "spring")
        {
            // Spring mode is fully tunable:
            //  - spring_frequency_hz > 0  -> k=(2πf)², c=2ω·damping_ratio
            //    (spring_frequency_hz == 0 -> legacy spring_stiffness/damping)
            //  - spring_feed_forward      -> velocity matches the interpolated
            //    velocity (1 = crisp linear-look, 0 = classic laggy spring)
            //  - spring_linear_deadzone   -> render exactly at the linear target
            //    once the spring has converged, so it LOOKS like linear mode
            //    while real discontinuities are still glided (no snap).
            // The velocity update is implicit (unconditionally stable, no ring).
            const float zMult =
                std::max(0.5f, (float)motion.springFrequencyZMultiplier);
            float k, c;
            if (motion.springFrequencyHz > 0.0f)
            {
                const float omega = 2.0f * 3.14159265f * (float)motion.springFrequencyHz;
                k = omega * omega;
                c = 2.0f * omega * (float)motion.springDampingRatio;
            }
            else
            {
                k = (float)motion.springStiffness;
                c = (float)motion.springDamping;
            }
            const float kZ = k * zMult * zMult;
            const float cZ = c * zMult;
            const float denom = 1.0f + c * safeDt;
            const float denomZ = 1.0f + cZ * safeDt;

            const glm::vec3 targetPos = renderPos;

            // Low-pass the feed-forward velocity (anti-jitter).
            const float ffSmooth = std::clamp(
                (float)motion.springFeedForwardSmoothing, 0.0f, 1.0f);
            const glm::vec3 rawTargetVel = render.velocity;
            if (ffSmooth > 0.0f)
                interpolation.renderSpringTargetVel +=
                    (rawTargetVel - interpolation.renderSpringTargetVel) * ffSmooth;
            else
                interpolation.renderSpringTargetVel = rawTargetVel;
            const glm::vec3 targetVel =
                interpolation.renderSpringTargetVel * (float)motion.springFeedForward;

            glm::vec3 vel = interpolation.renderSpring.velocity;
            const glm::vec3 err = targetPos - interpolation.renderSpring.value;
            vel.x = (vel.x + (err.x * k + targetVel.x * c) * safeDt) / denom;
            vel.y = (vel.y + (err.y * k + targetVel.y * c) * safeDt) / denom;
            vel.z = (vel.z + (err.z * kZ + targetVel.z * cZ) * safeDt) / denomZ;
            if (motion.springMaxSpeedUnitsPerSecond > 0.0f)
            {
                const float maxSpd = (float)motion.springMaxSpeedUnitsPerSecond;
                const float velLen = glm::length(vel);
                if (velLen > maxSpd)
                    vel = vel * (maxSpd / velLen);
            }
            interpolation.renderSpring.velocity = vel;
            interpolation.renderSpring.value += vel * safeDt;

            // Deadzone: once the spring has converged to within the deadzone of
            // the linear target, render exactly the linear target (pixel-identical
            // to linear mode). Past the deadzone, render the spring value so a real
            // discontinuity is glided instead of snapped.
            const float springErr = glm::length(
                targetPos - interpolation.renderSpring.value);
            if (motion.springLinearDeadzoneUnits > 0.0f)
            {
                const float deadzone = (float)motion.springLinearDeadzoneUnits;
                const float blend = std::clamp(
                    1.0f - springErr / deadzone, 0.0f, 1.0f);
                renderPos = glm::mix(
                    interpolation.renderSpring.value, targetPos, blend);
            }
            else
            {
                renderPos = interpolation.renderSpring.value;
            }
        }
        else if (motion.renderFilter == "hybrid")
        {
            // Velocity-feed-forward spring with an implicit integrator. Feeding
            // the interpolated velocity forward cancels the spring's steady-state
            // follow-lag (lag = V·damping/stiffness), so fast / up-down motion
            // tracks crisply while discontinuities converge with zero snap. The
            // implicit velocity update removes discrete-time ringing.
            const float omega = 2.0f * 3.14159265f * (float)motion.hybridFrequencyHz;
            const float k = omega * omega;
            const float c = 2.0f * omega * (float)motion.hybridDampingRatio;
            const float zMult = std::max(0.5f, (float)motion.hybridFrequencyZMultiplier);
            const float omegaZ = omega * zMult;
            const float kZ = omegaZ * omegaZ;
            const float cZ = 2.0f * omegaZ * (float)motion.hybridDampingRatio;
            const float denom = 1.0f + c * safeDt;
            const float denomZ = 1.0f + cZ * safeDt;

            // Low-pass the feed-forward velocity so snapshot-boundary slope
            // changes are not amplified into jitter by the stiff spring.
            const float ffSmooth = std::clamp(
                (float)motion.hybridFeedForwardSmoothing, 0.0f, 1.0f);
            const glm::vec3 rawTargetVel = render.velocity;
            if (ffSmooth > 0.0f)
                interpolation.renderSpringTargetVel +=
                    (rawTargetVel - interpolation.renderSpringTargetVel) * ffSmooth;
            else
                interpolation.renderSpringTargetVel = rawTargetVel;
            const glm::vec3 targetVel =
                interpolation.renderSpringTargetVel *
                (float)motion.hybridFeedForward;

            glm::vec3 vel = interpolation.renderSpring.velocity;
            const glm::vec3 err = renderPos - interpolation.renderSpring.value;
            vel.x = (vel.x + (err.x * k + targetVel.x * c) * safeDt) / denom;
            vel.y = (vel.y + (err.y * k + targetVel.y * c) * safeDt) / denom;
            vel.z = (vel.z + (err.z * kZ + targetVel.z * cZ) * safeDt) / denomZ;
            if (motion.hybridMaxSpeedUnitsPerSecond > 0.0f)
            {
                const float maxSpd = (float)motion.hybridMaxSpeedUnitsPerSecond;
                const float velLen = glm::length(vel);
                if (velLen > maxSpd)
                    vel = vel * (maxSpd / velLen);
            }
            interpolation.renderSpring.velocity = vel;
            interpolation.renderSpring.value += vel * safeDt;
            renderPos = interpolation.renderSpring.value;
        }
        else if (motion.renderFilter == "ease")
        {
            // Tight-inertia integrator: a persistent, low-passed velocity state
            // (inertia) drives position, and a gentle capped pull pins it to the
            // exact interpolated target. Because the velocity state persists and
            // the pull is capped, the body can never stop abruptly or snap, while
            // the velocity feed-forward keeps it reading direct (not floaty).
            const glm::vec3 targetPos = renderPos;
            const glm::vec3 targetVel = render.velocity;
            const float smooth = std::clamp(
                (float)motion.easeVelocitySmoothing, 0.0f, 1.0f);
            interpolation.renderSpringTargetVel +=
                (targetVel - interpolation.renderSpringTargetVel) * smooth;
            interpolation.renderSpring.value +=
                interpolation.renderSpringTargetVel * safeDt;
            const glm::vec3 err = targetPos - interpolation.renderSpring.value;
            const float rate = std::min(1.0f, (float)motion.easeCorrectionRate * safeDt);
            interpolation.renderSpring.value += err * rate;
            renderPos = interpolation.renderSpring.value;
        }
        else if (motion.renderFilter == "bounded")
        {
            const float maxStep = (float)(
                motion.correctionMaxStepUnitsPerSecond * (double)dt);
            const glm::vec3 delta = renderPos - player.pos;
            const float len = glm::length(delta);
            if (len > (float)motion.correctionMinDeltaUnits && len > maxStep)
                renderPos = player.pos + delta * (maxStep / len);
        }

        // Universal Z floor guard: never render below the interpolated
        // authoritative body, so filter overshoot after a fast landing cannot
        // push the body through the floor. Does not block legitimate falls.
        if (motion.filterClampZBelowTarget)
            renderPos.z = std::max(renderPos.z, render.position.z);

        // Universal final hard cap: the absolute "never teleport" guarantee.
        if (motion.filterMaxStepUnitsPerSecond > 0.0f)
        {
            const float maxStep = (float)(
                motion.filterMaxStepUnitsPerSecond * (double)dt);
            const glm::vec3 delta = renderPos - player.pos;
            const float len = glm::length(delta);
            if (len > maxStep)
                renderPos = player.pos + delta * (maxStep / len);
        }
    }
    interpolation.wasExtrapolating = interpolation.extrapolating;

    if (respawned)
    {
        player.pos = interpolation.target.position;
        // A respawn must not interpolate from the old corpse pose. Refresh the
        // world transforms and collapse previous onto current for this frame.
        player.updateModelWorldTransforms();
        for (PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
            part.previousWorldTransform = part.worldTransform;
            part.hasPreviousWorldTransform = true;
        }
        for (PhysicalBodyPart& part : player.geometry().physicalBody.extraParts) {
            part.previousWorldTransform = part.worldTransform;
            part.hasPreviousWorldTransform = true;
        }
        // Hard-snap the remembered render state too, so a thin buffer on the
        // next frame holds the respawn position rather than the old corpse.
        interpolation.lastRender = interpolation.target;
        // The new life must not inherit the old corpse's spring velocity.
        interpolation.renderSpring = SpringState{};
        interpolation.renderSpringTargetVel = glm::vec3(0.0f);
        interpolation.renderFilterSeeded = false;
        interpolation.pendingPredictedDamage = 0;
        interpolation.predictedHealthCap = -1;
        interpolation.predictedHealthUpdatedMs = 0;
        interpolation.authoritativeHealthTick = interpolation.target.serverTick;
        interpolation.authoritativeHealth = interpolation.target.health;
    }
    else
    {
        // linear mode deadzone: sub-threshold rendered deltas snap to the exact
        // previous rendered position so standing-still bodies never micro-jitter
        // from tiny broadcast noise. Real movement above the threshold passes.
        if ((motion.renderFilter == "linear" || isEase) &&
            motion.linearDeadzoneUnits > 0.0)
        {
            const float delta = glm::length(renderPos - player.pos);
            if (delta < (float)motion.linearDeadzoneUnits)
                renderPos = player.pos;
        }
        // linear/ease anti-snap glide gate: the rendered body may only move
        // toward the interpolated target at linear_glide_max_units_per_second
        // (units = meters). This is the single write point for every non-respawn
        // remote position, so NO code path (hole bridge, blackout resume, first
        // seed, unforeseen future path) can ever teleport the body — it always
        // glides from the last known position to the newest confirmed position.
        // Normal motion (walk ~20, dash ~100, terminal fall ~400 u/s) is below
        // the cap and passes untouched. Skipped on the first render (hasRendered
        // false) so a new entity seeds directly at its authoritative position.
        if ((motion.renderFilter == "linear" || isEase) &&
            interpolation.hasRendered &&
            motion.linearGlideMaxUnitsPerSecond > 0.0f)
        {
            const float maxStep = (float)(
                motion.linearGlideMaxUnitsPerSecond * (double)dt);
            const glm::vec3 delta = renderPos - player.pos;
            const float len = glm::length(delta);
            if (len > maxStep && len > 0.0f)
            {
                renderPos = player.pos + delta * (maxStep / len);
                ++interpolation.glideSnapCount;
            }
        }
        player.pos = renderPos;
    }

    // Final render-safety clamp: the rendered remote body may never intersect
    // world geometry, regardless of filter mode, loss pattern, or extrapolation
    // drift. Runs after every path that writes player.pos above.
    if (mimita::game::worldPtr())
        resolveRemoteBodyAgainstGeometry(player, interpolation, *mimita::game::worldPtr());

    player.vel = render.velocity;
    int authoritativeRenderHealth = render.health;
    if (interpolation.authoritativeHealthTick > render.serverTick &&
        interpolation.authoritativeHealth >= 0)
        authoritativeRenderHealth = interpolation.authoritativeHealth;
    else if (render.serverTick >= interpolation.authoritativeHealthTick)
    {
        interpolation.authoritativeHealthTick = render.serverTick;
        interpolation.authoritativeHealth = render.health;
    }
    const int displayHealth =
        applyPredictedHealthOverlay(player, interpolation, authoritativeRenderHealth);

    // Log health changes for NPCs
    if (player.currentHp != displayHealth && displayHealth < 1000)
    {
        Debug::logThrottled(Debug::Category::Networking, "health-display", 0.5f,
            "[HEALTH DISPLAY] entityId=%u healthBefore=%d displayHealth=%d "
            "authHealth=%d predictedCap=%d snapshotHealth=%d tick=%u\n",
            interpolation.networkEntityId, player.currentHp, displayHealth,
            authoritativeRenderHealth, interpolation.predictedHealthCap,
            render.health, render.serverTick);
    }

    player.currentHp = displayHealth;
    // Melee percent meter for the nameplate (0 outside Melee).
    player.percent = render.percent;
    player.meleeShieldFraction =
        std::clamp(render.meleeShieldFraction, 0.0f, 1.0f);
    player.meleeShieldActive =
        (render.stateFlags & NET_STATE_SHIELDING) != 0;
    player.crouching = (render.stateFlags & NET_STATE_CROUCHING) != 0;
    // Server max HP (healthall override) isn't transmitted; derive it from the
    // highest server health seen so nameplates/NPC bars show 999/999 not 999/100.
    if (displayHealth > player.maxHp)
        player.maxHp = displayHealth;
    player.dead = displayHealth <= 0 || player.netPredictedDead;
    const bool remotePresentationAlive = !player.dead;

    // Diagnostic only: a dead replica must not keep producing live movement
    // presentation.  Do not suppress anything here yet; record the exact
    // snapshot inputs so the next runtime trace identifies the first owner.
    if (player.dead &&
        (render.stateFlags != 0 || render.dashSerial != 0 ||
         render.groundJumpSerial != 0 || render.airJumpSerial != 0 ||
         render.downDashSerial != 0 || render.directionChangeSerial != 0 ||
         render.freezeSerial != 0))
    {
        static uint64_t lastDeadPresentationDiagnosticMs = 0;
        const uint64_t nowMsValue = nowMs();
        if (nowMsValue - lastDeadPresentationDiagnosticMs >= 1000)
        {
            lastDeadPresentationDiagnosticMs = nowMsValue;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "client.dead.presentation.state", std::to_string(entityId),
                "dead replica still carries live presentation state",
                render.serverTick,
                { {"actor_id", entityId}, {"health", displayHealth},
                  {"state_flags", render.stateFlags},
                  {"dash_serial", render.dashSerial},
                  {"ground_jump_serial", render.groundJumpSerial},
                  {"air_jump_serial", render.airJumpSerial},
                  {"down_dash_serial", render.downDashSerial},
                  {"direction_change_serial", render.directionChangeSerial},
                  {"freeze_serial", render.freezeSerial},
                  {"spawn_generation", player.spawnGeneration} },
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // ── Remote death lifecycle (players + NPCs) ───────────────────────
    // Respawn (dead → alive): fully recover the body into its new life.
    // The epoch-change snap above is the primary respawn path; this is the
    // belt-and-suspenders fallback for when the render health transitions
    // 0 → positive (the epoch snap was missed, or a delayed kill confirmation
    // for the previous life landed after the respawn). Without clearing EVERY
    // piece of death state here, a respawned body stays `player.dead == true`
    // — invisible but still hittable at its spawn point — until the
    // predicted-health timeout clears. No deathAnim requirement: the body may
    // have already finished its fall-over before the respawn rendered.
    if (interpolation.hasRendered &&
        interpolation.lastRender.health <= 0 && render.health > 0)
    {
        const bool presentedBefore = player.networkDeathPresented;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "client.death.presentation.health_reset", std::to_string(entityId),
            "client cleared death presentation state after health reset", render.serverTick,
            { {"actor_id", entityId},
              {"health_before", interpolation.lastRender.health},
              {"health_after", render.health},
              {"net_predicted_dead_before", player.netPredictedDead},
              {"network_death_presented_before", presentedBefore},
              {"position", {render.position.x, render.position.y, render.position.z}} },
            __FILE__, __LINE__, __FUNCTION__);
        player.deathAnim = Player::DeathAnimState{};
        player.netPredictedDead = false;
        player.networkDeathPresented = false;
        player.dead = false;
        player.currentHp = render.health;
        interpolation.pendingPredictedDamage = 0;
        interpolation.predictedHealthCap = -1;
        interpolation.authoritativeHealthTick = render.serverTick;
        interpolation.authoritativeHealth = render.health;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "client.death.presentation.health_reset.complete", std::to_string(entityId),
            "client death presentation state cleared after health reset", render.serverTick,
            { {"actor_id", entityId},
              {"health_after", render.health},
              {"net_predicted_dead_after", player.netPredictedDead},
              {"network_death_presented_after", player.networkDeathPresented},
              {"position", {render.position.x, render.position.y, render.position.z}} },
            __FILE__, __LINE__, __FUNCTION__);
        Debug::warn(Debug::Category::Networking,
            "[NET REMOTE RESPAWN RECOVER] entityId=%u lastHp=%d renderHp=%d "
            "netPredictedDead=%d — full death state cleared\n",
            entityId, interpolation.lastRender.health, render.health,
            (int)player.netPredictedDead);
    }

    // ── Death effect (snapshot-driven, loss-proof) ───────────────────
    // Detect the >0 → <=0 health transition in the render stream and spawn a
    // SEPARATE fall-over ghost so the remote body itself is never pinned or
    // frozen. If a reliable kill event already presented this death
    // (networkDeathPresented), skip so there is never a second death.
    // `!respawned` guards the respawn-frame stale-render mismatch (the buffer
    // was just cleared, so render still shows the old corpse while lastRender
    // already holds the new life) — that mismatch would otherwise fire a false
    // death at the new life's position.
    const bool remoteDeathTransition =
        interpolation.hasRendered && !respawned &&
        interpolation.lastRender.health > 0 && render.health <= 0;

    if (remoteDeathTransition)
    {
        const bool remoteEffectEnabled =
            NetworkingConfig::instance().data().deathEffects.remotePlayerDeathEffect;
        const bool spawnEligible = spawnDeathEffects && remoteEffectEnabled &&
            !player.networkDeathPresented;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "client.death.applied", "net_" + std::to_string(entityId),
            "client remote snapshot transitioned alive to dead",
            (uint32_t)render.serverTick,
            { {"target_actor_id", entityId},
              {"health_before", interpolation.lastRender.health},
              {"health_after", render.health},
              {"current_health", player.currentHp},
              {"position", {player.pos.x, player.pos.y, player.pos.z}},
              {"server_tick", render.serverTick},
              {"spawn_death_effects", spawnDeathEffects},
              {"remote_death_effect_enabled", remoteEffectEnabled},
              {"network_death_presented", player.networkDeathPresented},
              {"spawn_eligible", spawnEligible},
              {"target_spawn_generation", player.spawnGeneration} },
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (spawnDeathEffects && interpolation.hasRendered && !respawned &&
        NetworkingConfig::instance().data().deathEffects.remotePlayerDeathEffect &&
        !player.networkDeathPresented)
    {
        const bool wasAlive = interpolation.lastRender.health > 0;
        const bool nowDead = render.health <= 0;
        if (wasAlive && nowDead)
        {
            // This snapshot transition presented the death — a later reliable
            // kill event must not play a second one.
            player.networkDeathPresented = true;
            // Elongate toward the pre-death planar velocity (the death frame
            // itself carries zero velocity because dead players stop).
            const glm::vec3& deathVel = interpolation.lastRender.velocity;
            const glm::vec3 deathDir =
                glm::length(deathVel) > 0.001f
                    ? glm::normalize(glm::vec3(deathVel.x, deathVel.y, 0.0f))
                    : glm::vec3(0.0f, 0.0f, 1.0f);
            RagdollModeSystem::instance().spawnCorpse(
                player, deathDir * 10.0f,
                "net_" + std::to_string(entityId), entityId);
            Debug::log(Debug::Category::Networking,
                "[NET REMOTE DEATH FX] entityId=%u pos=(%.1f,%.1f,%.1f)",
                entityId, player.pos.x, player.pos.y, player.pos.z);
        }
    }

    // Remember what was actually rendered so a thin buffer holds it exactly.
    if (!respawned)
        interpolation.lastRender = render;
    interpolation.hasRendered = true;
    interpolation.lastRenderedServerTick = render.serverTick;
    if (interpolation.hasFinalRenderPosition)
    {
        const glm::vec3 delta = player.pos - interpolation.lastFinalRenderPosition;
        interpolation.lastFinalRenderDelta = glm::length(delta);
        interpolation.lastFinalRenderVerticalDelta = delta.z;
        interpolation.lastFinalRenderVerticalVelocity =
            dt > 0.0f ? delta.z / dt : 0.0f;
    }
    else
    {
        interpolation.lastFinalRenderDelta = 0.0f;
        interpolation.lastFinalRenderVerticalDelta = 0.0f;
        interpolation.lastFinalRenderVerticalVelocity = 0.0f;
        interpolation.hasFinalRenderPosition = true;
    }
    interpolation.lastFinalRenderPosition = player.pos;
    logInterpolationState(interpolation, entityId,
                          interpolation.lastRawInterpolatedPosition,
                          player.pos);

    // Body-facing yaw and aim use the interpolated render values.
    {
        player.yaw = renderYaw;
        if (std::isfinite(renderAim.x) && std::isfinite(renderAim.y) && std::isfinite(renderAim.z) &&
            glm::dot(renderAim, renderAim) > 0.000001f)
        {
            player.aimDirection = glm::normalize(renderAim);
            player.hasAimData = true;
        }
        else
        {
            player.hasAimData = false;
        }
    }

    player.ground.onGround = render.onGround;
    player.ground.stableOnGround = player.ground.onGround;
    player.equippedSlot = render.equippedSlot;
    player.godballActive = render.godballActive;
    player.godballPosition = render.godballPosition;
    player.godballVelocity = render.godballVelocity;

    // R-LADDER-01: apply the replicated authored-ladder attachment state so a
    // late-joining client presents the remote actor as attached mid-climb.
    {
        const bool ladderAttached = render.ladderAttached();
        const uint8_t ladderDetachReason = render.ladderDetachReason();
        MovementLadderState& ladder = player.movementState().ladder;
        const bool firstObservation = !interpolation.ladderStateObserved;
        const bool wasAttached =
            interpolation.ladderStateObserved && interpolation.lastLadderAttached;
        const bool serialChanged = !interpolation.ladderStateObserved ||
            render.ladderSerial != interpolation.lastLadderSerial ||
            render.ladderIdHash != interpolation.lastLadderIdHash;
        const AuthoredBlock* ladderBlock =
            render.ladderIdHash != 0 ? resolveReplicatedLadder(render.ladderIdHash) : nullptr;
        ladder.attached = ladderAttached;
        ladder.ladderSerial = render.ladderIdHash;
        ladder.attachSerial = render.ladderSerial;
        ladder.detachReason = ladderDetachReason;
        ladder.climbVelocityZ = ladderAttached ? render.velocity.z : 0.0f;
        ladder.climbSpeed = 4.0f;
        ladder.ladderId.fill('\0');
        if (ladderBlock) {
            const size_t count = std::min(
                ladderBlock->id.size(), ladder.ladderId.size() - 1);
            std::copy_n(ladderBlock->id.begin(), count,
                        ladder.ladderId.begin());
            const float yaw = glm::radians(ladderBlock->rotationEuler.z);
            const float c = std::cos(yaw);
            const float s = std::sin(yaw);
            const glm::vec2 delta(player.pos.x - ladderBlock->position.x,
                                  player.pos.y - ladderBlock->position.y);
            const float localX = delta.x * c + delta.y * s;
            const float localY = -delta.x * s + delta.y * c;
            ladder.center = ladderBlock->position;
            ladder.yawDegrees = ladderBlock->rotationEuler.z;
            ladder.width = std::max(0.1f, ladderBlock->size.x);
            ladder.thickness = std::max(0.05f, ladderBlock->size.y);
            ladder.bottomZ = ladderBlock->position.z -
                std::max(0.1f, ladderBlock->size.z) * 0.5f;
            ladder.topZ = ladderBlock->position.z +
                std::max(0.1f, ladderBlock->size.z) * 0.5f;
            ladder.localX = std::clamp(
                localX, -ladder.width * 0.5f, ladder.width * 0.5f);
            ladder.sideSign = localY >= 0.0f ? 1.0f : -1.0f;
            if (std::fabs(localY) < 0.05f) ladder.sideSign = -1.0f;
            const glm::vec2 outLocal(0.0f, ladder.sideSign);
            ladder.outward = glm::vec3(
                outLocal.x * c - outLocal.y * s,
                outLocal.x * s + outLocal.y * c, 0.0f);
        }
        if (ladderAttached) {
            player.ground.onGround = false;
            player.ground.stableOnGround = false;
            player.ground.wasOnGround = false;
            player.ground.hasWorldContact = false;
            player.ground.realWorldContactThisFrame = false;
        }
        if (ladderAttached && (!wasAttached || serialChanged)) {
            const std::string ladderName = ladderBlock
                ? ladderBlock->id : std::string("<unknown>");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "ladder.client.attach", std::to_string(entityId),
                "client presented replicated ladder attachment", render.serverTick,
                {{"actor_id", entityId}, {"ladder", ladderName},
                 {"ladder_id_hash", render.ladderIdHash},
                 {"attach_serial", render.ladderSerial},
                 {"tick", render.serverTick},
                 {"climb_velocity_z", render.velocity.z},
                 {"joined_mid_climb", firstObservation},
                 {"source", firstObservation ? "late_join_snapshot" : "snapshot"},
                 {"position", {player.pos.x, player.pos.y, player.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        } else if (!ladderAttached && wasAttached) {
            const std::string ladderName = ladderBlock
                ? ladderBlock->id : std::string("<unknown>");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "ladder.client.detach", std::to_string(entityId),
                "client presented replicated ladder detach", render.serverTick,
                {{"actor_id", entityId}, {"ladder", ladderName},
                 {"ladder_id_hash", render.ladderIdHash},
                 {"attach_serial", render.ladderSerial},
                 {"tick", render.serverTick},
                 {"reason", ladderDetachReasonName(ladderDetachReason)},
                 {"position", {player.pos.x, player.pos.y, player.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        interpolation.ladderStateObserved = true;
        interpolation.lastLadderAttached = ladderAttached;
        interpolation.lastLadderIdHash = render.ladderIdHash;
        interpolation.lastLadderSerial = render.ladderSerial;
        interpolation.lastLadderDetachReason = ladderDetachReason;
    }
    {
        const std::string* desiredId = nullptr;
        if (player.equippedSlot >= 1) {
            static uint64_t cachedRegistryRevision = ~0ull;
            static std::unordered_map<int, const std::string*> slotToId;
            const WeaponRegistry& registry = WeaponRegistry::instance();
            if (cachedRegistryRevision != registry.revision()) {
                cachedRegistryRevision = registry.revision();
                slotToId.clear();
                for (const auto& w : registry.all())
                    slotToId.emplace(w.second.slot, &w.first);
            }
            const auto bySlot = slotToId.find(player.equippedSlot);
            if (bySlot != slotToId.end())
                desiredId = bySlot->second;
        }
        if (!desiredId) {
            if (player.hasValidWeapon || !player.equippedWeaponId.empty()) {
                player.equippedWeaponId.clear();
                player.hasValidWeapon = false;
            }
        } else if (player.equippedWeaponId != *desiredId) {
            player.equippedWeaponId = *desiredId;
            player.hasValidWeapon = true;
        } else {
            player.hasValidWeapon = true;
        }
    }

    // ── Ensure remote player has a WeaponRuntime for animation ──────
    if (player.hasValidWeapon && !player.equippedWeaponId.empty()) {
        auto rtIt = player.weaponRuntimeState().runtimes.find(player.equippedWeaponId);
        if (rtIt == player.weaponRuntimeState().runtimes.end()) {
            const WeaponDefinition* wdef = WeaponRegistry::instance().get(player.equippedWeaponId);
            if (wdef) {
                WeaponRuntime& rt = player.weaponRuntimeState().runtimes[player.equippedWeaponId];
                rt = WeaponRuntime{};
                WeaponRuntimeHelper::initRuntime(rt, *wdef);
            }
        }
    }

    player.networkShootEffectTimer =
        std::max(0.0f, player.networkShootEffectTimer - dt);
    player.networkWeaponState = remotePresentationAlive ? render.weaponState : 0;
    if (remotePresentationAlive && player.networkShootEffectTimer > 0.0f)
        player.networkWeaponState |= 1u;
    player.sizeScale = render.sizeScale;
    player.spawnGeneration = render.spawnGeneration;
    if (player.username != interpolation.displayName)
        player.username = interpolation.displayName;
    player.vipAppearance() = render.vipAppearance;
    player.networkStateFlags = render.stateFlags;
    player.ground.onGround = render.onGround;
    player.ground.stableOnGround = player.ground.onGround;

    if (const std::string* id = weaponIdForDefNetworkId(render.equippedWeaponDefNetworkId)) {
        if (player.equippedWeaponId != *id)
            player.equippedWeaponId = *id;
        player.hasValidWeapon = true;
    }
    if (const auto* set = WeaponData::MeleeMoveSetRegistry::instance().get(player.equippedWeaponId)) {
        if (remotePresentationAlive && render.weaponActionIndex < set->actions.size()) {
            const auto& action = set->actions[render.weaponActionIndex];
            const int elapsed = render.serverTick >= render.weaponActionStartTick
                ? (int)(render.serverTick - render.weaponActionStartTick) : 0;
            if (player.equippedWeaponId == "swordsword" ||
                player.equippedWeaponId == "chainsaw") {
                player.weaponPoseActionState = action.id;
            } else if (player.equippedWeaponId == "mace") {
                const int clampedElapsed = std::max(0, std::min(elapsed, action.totalTicks() - 1));
                const int recoveryEnd = action.windup.ticks + action.active.ticks +
                    action.recovery.ticks;
                const char* posePhase = (action.returnTicks > 0 &&
                    clampedElapsed >= recoveryEnd)
                    ? "return"
                    : clampedElapsed >= action.windup.ticks + action.active.ticks
                    ? "recovery"
                    : clampedElapsed >= action.windup.ticks ? "active" : "windup";
                player.weaponPoseActionState = action.id + "_" + posePhase;
            } else if (set->animationOnly) {
                // Presentation-only actions (e.g. authored monster melee) expose
                // their current phase so the renderer can flash the attacking
                // limb during the active window and settle the attachment during
                // the presentation-only return segment.
                const int clampedElapsed = std::max(0, std::min(elapsed, action.totalTicks() - 1));
                const int recoveryEnd = action.windup.ticks + action.active.ticks +
                    action.recovery.ticks;
                const char* posePhase = (action.returnTicks > 0 &&
                    clampedElapsed >= recoveryEnd)
                    ? "return"
                    : clampedElapsed >= action.windup.ticks + action.active.ticks
                    ? "recovery"
                    : clampedElapsed >= action.windup.ticks ? "active" : "windup";
                const std::string nextPoseState = action.id + "_" + posePhase;
                if (player.weaponPoseActionState != nextPoseState) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons,
                        StructuredLevel::Important,
                        "action.phase.resolved", player.username,
                        "authored action phase resolved for presentation", 0,
                        {{"actor", player.username},
                         {"actor_id", interpolation.networkEntityId},
                         {"action", action.id},
                         {"phase", posePhase},
                         {"elapsed_tick", clampedElapsed}});
                }
                player.weaponPoseActionState = nextPoseState;
            } else {
                player.weaponPoseActionState.clear();
            }
            const bool newAction = !player.networkMeleeAudioInitialized ||
                player.networkMeleeAudioStartTick != render.weaponActionStartTick ||
                player.networkMeleeAudioActionIndex != render.weaponActionIndex;
            if (newAction) {
                player.networkMeleeAudioInitialized = true;
                player.networkMeleeAudioStartTick = render.weaponActionStartTick;
                player.networkMeleeAudioActionIndex = render.weaponActionIndex;
                player.networkMeleeAudioDefinitionId = player.equippedWeaponId;
                player.networkMeleeAudioLastElapsed = 0xffffffffu;
                if (!action.onStartSound.empty())
                    playWorldSound(action.onStartSound, player.pos + action.onStartOffset,
                        action.onStartVolume, action.onStartPitch, 36.0f);
            }
            const int previousElapsed = player.networkMeleeAudioLastElapsed == 0xffffffffu
                ? -1 : (int)player.networkMeleeAudioLastElapsed;
            for (const auto& sound : action.audioEvents) {
                const int eventTick = sound.phase == "windup" ? sound.tick
                    : sound.phase == "recovery"
                        ? action.windup.ticks + action.active.ticks + sound.tick
                        : action.windup.ticks + sound.tick;
                if (eventTick > previousElapsed && eventTick <= elapsed && !sound.soundId.empty())
                    playWorldSound(sound.soundId, player.pos + sound.offset,
                        sound.volume, sound.pitch, 36.0f);
            }
            player.networkMeleeAudioLastElapsed = (uint32_t)std::max(0, elapsed);
            if (player.equippedWeaponId == "chainsaw") {
                const WeaponDefinition* chainsawDef =
                    WeaponRegistry::instance().get("chainsaw");
                const float decayTicks = chainsawDef && chainsawDef->customParams.count("revDecayTicks")
                    ? std::max(1.0f, chainsawDef->customParams.at("revDecayTicks")) : 60.0f;
                const float maxRev = chainsawDef && chainsawDef->customParams.count("revDamageMultiplier")
                    ? std::max(1.0f, chainsawDef->customParams.at("revDamageMultiplier")) : 2.0f;
                const float t = glm::clamp((float)elapsed / decayTicks, 0.0f, 1.0f);
                const float rev = 1.0f + (maxRev - 1.0f) * (1.0f - t);
                auto& rt = player.weaponRuntimeState().runtimes["chainsaw"];
                rt.customFloats["chainsawRevMultiplier"] = rev;
            }
            if (!action.animationClipId.empty()) {
                player.playOneShotAtTick(action.animationClipId,
                    std::min(elapsed, std::max(0, action.totalTicks() - 1)));
                player.proceduralMeleePoseActive = false;
            } else {
                const int windup = action.windup.ticks;
                const int active = action.active.ticks;
                const int total = action.totalTicks();
                const int clampedElapsed = std::max(0, std::min(elapsed, total - 1));
                const char* phase = "windup";
                int phaseTick = clampedElapsed;
                int phaseTicks = windup;
                if (clampedElapsed >= windup + active) {
                    phase = "recovery";
                    phaseTick = clampedElapsed - windup - active;
                    phaseTicks = action.recovery.ticks;
                } else if (clampedElapsed >= windup) {
                    phase = "active";
                    phaseTick = clampedElapsed - windup;
                    phaseTicks = active;
                }
                WeaponData::MeleeProceduralPose pose;
                if (WeaponData::resolveMeleeProceduralPose(action, phase,
                        phaseTick, phaseTicks, pose)) {
                    player.proceduralMeleeRightArmRotation = pose.rightArmRotation;
                    player.proceduralMeleeRightArmTranslation = pose.rightArmTranslation;
                    player.proceduralMeleeTorsoRotation = pose.torsoRotation;
                    player.proceduralMeleePoseActive = true;
                } else {
                    player.proceduralMeleePoseActive = false;
                }
            }
        } else if (remotePresentationAlive) {
            bool lockedMeleeClip = false;
            if (!player.lockedClip.empty()) {
                for (const auto& action : set->actions) {
                    if (player.lockedClip == action.animationClipId ||
                        player.lockedClip == action.windup.clipId ||
                        player.lockedClip == action.active.clipId ||
                        player.lockedClip == action.recovery.clipId) {
                        lockedMeleeClip = true;
                        break;
                    }
                }
            }
            player.weaponPoseActionState.clear();
            if (set->animationOnly || lockedMeleeClip)
                player.clearOneShot();
            player.proceduralMeleePoseActive = false;
        }
    } else {
        player.weaponPoseActionState.clear();
    }

    if (remotePresentationAlive && player.equippedWeaponId == "chainsaw" &&
        player.networkMeleeAudioInitialized &&
        player.networkMeleeAudioDefinitionId == "chainsaw") {
        const WeaponDefinition* chainsawDef = WeaponRegistry::instance().get("chainsaw");
        const float decayTicks = chainsawDef && chainsawDef->customParams.count("revDecayTicks")
            ? std::max(1.0f, chainsawDef->customParams.at("revDecayTicks")) : 60.0f;
        const float maxRev = chainsawDef && chainsawDef->customParams.count("revDamageMultiplier")
            ? std::max(1.0f, chainsawDef->customParams.at("revDamageMultiplier")) : 2.0f;
        const uint32_t elapsed = render.serverTick >= player.networkMeleeAudioStartTick
            ? render.serverTick - player.networkMeleeAudioStartTick : 0;
        const float t = glm::clamp((float)elapsed / decayTicks, 0.0f, 1.0f);
        player.weaponRuntimeState().runtimes["chainsaw"].customFloats["chainsawRevMultiplier"] =
            1.0f + (maxRev - 1.0f) * (1.0f - t);
    }

    // ── Freeze state ─────────────────────────────────────────────────
    // Set freezeActive for the freeze pose state machine in
    // updateProceduralAnimation. Do NOT set proceduralFrozen — that
    // field causes updateProceduralAnimation to return early and skip
    // the freeze pose code entirely. proceduralFrozen is reserved for
    // pause/replay/cinematic use.
    player.freeze.freezeActive = remotePresentationAlive &&
        (render.stateFlags & NET_STATE_FREEZING) != 0;

    // ── Event serial changes → one-shot VFX ─────────────────────────
    // entityId is already defined above from interpolation.networkEntityId

    // Dash
    bool dashTriggered = false;
    if (remotePresentationAlive && render.dashSerial != 0 &&
        render.dashSerial != player.networkLastDashSerial)
    {
        player.networkLastDashSerial = render.dashSerial;
        player.dash.didDash = true;
        dashTriggered = true;
        glm::vec3 dashDir = glm::length(player.vel) > 0.001f
            ? glm::normalize(player.vel)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        HitEffects::spawnMovementDashBurst(player.pos, dashDir, glm::length(player.vel));
        playWorldSound("entity/player/dash", player.pos, 1.0f, 1.0f, 36.0f);
        printf("[NET PRESENTATION RX] entityId=%u event=dash serial=%u triggered=1\n",
               entityId, (unsigned)render.dashSerial);
    }

    // Ground jump
    if (remotePresentationAlive && render.groundJumpSerial != 0 &&
        render.groundJumpSerial != player.networkLastGroundJumpSerial)
    {
        player.networkLastGroundJumpSerial = render.groundJumpSerial;
        glm::vec3 jumpDir = glm::vec3(0.0f);
        glm::vec3 jumpPos = player.pos;
        jumpPos.z -= 0.5f;
        HitEffects::spawnGroundJumpBurst(jumpPos, jumpDir);
        playWorldSound("entity/player/jump", player.pos, 1.0f, 1.0f, 28.0f);
        printf("[NET PRESENTATION RX] entityId=%u event=groundJump serial=%u triggered=1\n",
               entityId, (unsigned)render.groundJumpSerial);
    }

    // Air jump
    if (remotePresentationAlive && render.airJumpSerial != 0 &&
        render.airJumpSerial != player.networkLastAirJumpSerial)
    {
        player.networkLastAirJumpSerial = render.airJumpSerial;
        glm::vec3 jumpDir = glm::vec3(0.0f);
        glm::vec3 jumpPos = player.pos;
        jumpPos.z -= 1.0f;
        HitEffects::spawnAirJumpBurst(jumpPos, jumpDir);
        playWorldSound("entity/player/jump", player.pos, 1.0f, 1.0f, 28.0f);
        printf("[NET PRESENTATION RX] entityId=%u event=airJump serial=%u triggered=1\n",
               entityId, (unsigned)render.airJumpSerial);
    }

    // Down dash
    if (remotePresentationAlive && render.downDashSerial != 0 &&
        render.downDashSerial != player.networkLastDownDashSerial)
    {
        player.networkLastDownDashSerial = render.downDashSerial;
        glm::vec3 downDashPos = player.pos;
        downDashPos.z -= 0.3f;
        EffectPartSystem::instance().spawnDownDash(downDashPos);
        printf("[NET PRESENTATION RX] entityId=%u event=downDash serial=%u triggered=1\n",
               entityId, (unsigned)render.downDashSerial);
    }

    // Freeze one-shot (didFreeze)
    if (remotePresentationAlive && render.freezeSerial != 0 &&
        render.freezeSerial != player.networkLastFreezeSerial)
    {
        player.networkLastFreezeSerial = render.freezeSerial;
        glm::vec3 freezePos = player.pos;
        freezePos.z -= 0.3f;
        EffectPartSystem::instance().spawnFreeze(freezePos, 2.0f);
        playWorldSound("entity/player/freezebegin", player.pos, 1.0f, 1.0f, 30.0f);
        printf("[NET PRESENTATION RX] entityId=%u event=freeze serial=%u triggered=1\n",
               entityId, (unsigned)render.freezeSerial);
    }

    // Freeze trail (sustained while freezeActive)
    if (remotePresentationAlive && player.freeze.freezeActive)
    {
        EffectPartSystem::instance().spawnFreezeTrail(player.pos);
    }

    // Direction change one-shot directional walk burst
    if (remotePresentationAlive && render.directionChangeSerial != 0 &&
        render.directionChangeSerial != player.networkLastDirectionChangeSerial)
    {
        player.networkLastDirectionChangeSerial = render.directionChangeSerial;
        glm::vec3 dirWalkVel = glm::length(player.vel) > 0.001f
            ? glm::normalize(glm::vec3(player.vel.x, player.vel.y, 0.0f))
            : glm::vec3(0.0f, 0.0f, 0.0f);
        float speed = glm::length(glm::vec2(player.vel.x, player.vel.y));
        HitEffects::spawnWalkBurst(player.pos, -dirWalkVel, speed);
        printf("[NET PRESENTATION RX] entityId=%u event=directionChange serial=%u triggered=1\n",
               entityId, (unsigned)render.directionChangeSerial);
    }

    // ── Walking VFX (sustained) ─────────────────────────────────────
    // Walking animation driven by client stateFlags, not server grounded state,
    // so it works immediately after respawn and during brief airtime.
    const bool remoteWalking = remotePresentationAlive &&
        (render.stateFlags & NET_STATE_WALKING) != 0;
    if (remoteWalking)
    {
        glm::vec2 planarVel(player.vel.x, player.vel.y);
        float speed = glm::length(planarVel);
        if (speed > 0.5f)
        {
            player.footstepTimer -= dt;
            if (player.footstepTimer <= 0.0f)
            {
                glm::vec3 walkDir = glm::length(player.vel) > 0.001f
                    ? glm::normalize(glm::vec3(player.vel.x, player.vel.y, 0.0f))
                    : glm::vec3(0.0f, 0.0f, 0.0f);
                // Reconstruct same footstep VFX as local Player::updateAudio()
                Capsule cap = player.getCapsule();
                glm::vec3 footPos = cap.a;
                footPos.z -= cap.r;
                EffectPartSystem::instance().spawnFootstep(footPos, player.sizeScale);
                HitEffects::spawnWalkBurst(player.pos, -walkDir, speed);
                const uint32_t actorId = static_cast<uint32_t>(
                    std::hash<std::string>{}(player.username) & 0xffffffffu);
                playSurfaceFootstep(
                    actorId,
                    player.isNpcActor ? "npc_remote" : "remote_player",
                    footPos, player.sizeScale, player.collision.supportEntityId);
                player.footstepTimer = 0.35f;
            }
        }
        else
        {
            player.footstepTimer = 0.0f;
        }
    }
    else
    {
        player.footstepTimer = 0.0f;
    }

    // ── Procedural animation ───────────────────────────────────────
    // Animation is authored on the fixed 60 Hz server tick. Updating every
    // render frame multiplies the skeleton/pose cost at high FPS without adding
    // authored information, so advance it once per new render tick.
    // Presentation LOD (docs/specs/performance/culling-and-work-avoidance.md
    // cadence table): near actors keep 60 Hz, mid animate at 30 Hz, far at
    // 15 Hz, and beyond 150 m the pose is frozen (the draw is culled too).
    const float animLodDistanceM = glm::length(player.pos - THE_CAMERA.pos);
    // Creator-authored procedural foot IK needs the root and leg pose solved
    // together every render tick, otherwise a planted foot drifts by the root
    // displacement between strided pose updates.
    const uint32_t animationStrideTicks =
        LuauMotionPolicy::proceduralActive() ? 1u
        : (animLodDistanceM < 25.0f ? 1u : (animLodDistanceM < 75.0f ? 2u : 4u));
    const uint32_t animTickDelta =
        render.serverTick - interpolation.lastAnimationServerTick;
    const bool animTickForward =
        animTickDelta != 0u && animTickDelta < 0x80000000u;
    const bool animationTickChanged = animLodDistanceM > 150.0f
        ? false
        : (animTickForward ? animTickDelta >= animationStrideTicks
                           : animTickDelta != 0u);

    // Animation tick-pair diagnostics (issue-7c963343e9bf,
    // task animation-pose-diagnostics). The actor root is receive-time
    // interpolated on the render tick; the limbs advance on the last pose tick.
    // `lag_ticks` is the pair distance measured before this frame's pose update,
    // so `same_pair` means "within the declared presentation stride". A lag
    // beyond the declared stride is a real mismatch, not the documented LOD
    // tradeoff. Measurement only.
    if (remotePresentationAlive)
    {
        struct RemotePairDiagState {
            std::uint64_t lastSampleMs = 0;
            std::uint64_t lastMismatchMs = 0;
            std::uint32_t mismatchCount = 0;
        };
        static std::unordered_map<std::uint32_t, RemotePairDiagState> sRemotePairs;
        if (sRemotePairs.size() > 512)
            sRemotePairs.clear();
        RemotePairDiagState& pairDiag = sRemotePairs[interpolation.networkEntityId];
        const std::uint64_t nowPairMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        const std::uint32_t lagTicks = animTickForward ? animTickDelta : 0u;
        const bool frozenByLod = animLodDistanceM > 150.0f;
        // The lag is measured before this frame's pose update, so an updated
        // frame presents the new pose and a non-updated frame presents the
        // previous one. Report the presented lag, and give a freeze resume its
        // own class instead of calling it a per-frame mismatch.
        const std::uint32_t presentedLagTicks = animationTickChanged ? 0u : lagTicks;
        const bool resumedFromFreeze = !frozenByLod && lagTicks > 600u;
        const bool withinStride = frozenByLod || resumedFromFreeze ||
            presentedLagTicks <= animationStrideTicks;
        const char* actorClass = player.isNpcActor ? "npc_remote"
                                                   : "remote_human";
        const char* pairClass = frozenByLod ? "frozen_by_lod"
            : resumedFromFreeze ? "resumed_from_freeze" : "live";
        if (nowPairMs - pairDiag.lastSampleMs >= 1000) {
            pairDiag.lastSampleMs = nowPairMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.tick_pair", player.username,
                "remote root render tick and limb pose tick",
                render.serverTick,
                {{"actor", player.username},
                 {"actor_class", actorClass},
                 {"pair_class", pairClass},
                 {"root_tick", render.serverTick},
                 {"pose_tick", interpolation.lastAnimationServerTick},
                 {"lag_ticks", lagTicks},
                 {"presented_lag_ticks", presentedLagTicks},
                 {"declared_stride_ticks", animationStrideTicks},
                 {"lod_distance_m", animLodDistanceM},
                 {"same_pair", withinStride},
                 {"animation_tick_changed", animationTickChanged}});
        }
        if (!withinStride && nowPairMs - pairDiag.lastMismatchMs >= 1000) {
            pairDiag.lastMismatchMs = nowPairMs;
            ++pairDiag.mismatchCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.tick_pair_mismatch", player.username,
                "limb pose tick lags the interpolated root beyond the declared stride",
                render.serverTick,
                {{"actor", player.username},
                 {"actor_class", actorClass},
                 {"root_tick", render.serverTick},
                 {"pose_tick", interpolation.lastAnimationServerTick},
                 {"lag_ticks", lagTicks},
                 {"presented_lag_ticks", presentedLagTicks},
                 {"declared_stride_ticks", animationStrideTicks},
                 {"lod_distance_m", animLodDistanceM},
                 {"mismatch_count", pairDiag.mismatchCount},
                 {"reason", "pose_tick_behind_root"}});
        }
    }
    if (remotePresentationAlive && animationTickChanged)
    {
        // The pose tick IS the authoritative server tick for a replica. Without
        // this, movementSimulationTick stays 0 forever, so
        // Player::updateModelWorldTransforms never re-captures
        // previousWorldTransform and every limb is presented against a frozen
        // (spawn) pose. Measured on generation 1216: anim.pose.previous_stale
        // fired ~342 times with ~1190 m steps for replicated NPCs.
        player.movementSimulationTick = render.serverTick;
        const bool tickLockedNpc = player.isNpcActor && player.animationSet &&
                                   player.animationSet->npcTickLocked;
        const AnimationRuntimeSettings& animSettings = animationRuntimeSettings();
        float advanceDt = dt;
        if (animSettings.animationAdvanceMode == 2) {
            // Advance by the number of authoritative ticks since the previous
            // animation update, not by render frames. Clamp catch-up so a
            // snapshot gap cannot fast-forward the whole clip.
            const uint32_t tickDelta =
                render.serverTick > interpolation.lastAnimationServerTick
                    ? render.serverTick - interpolation.lastAnimationServerTick
                    : 1u;
            advanceDt = GAMEPLAY_FIXED_DT *
                static_cast<float>(std::clamp<uint32_t>(tickDelta, 1u, 6u));
        } else if (tickLockedNpc) {
            // A strided update advances the clip by every authoritative tick it
            // skipped; advancing one tick per call would play the clip at
            // stride^-1 speed. Clamp catch-up like the mode-2 path.
            const uint32_t tickDelta = animTickForward
                ? std::clamp(animTickDelta, 1u, 6u) : 1u;
            advanceDt = GAMEPLAY_FIXED_DT * static_cast<float>(tickDelta);
        }
        // R-TDM-LUAU-RIG-01: a received full Luau pose owns the
        // skeleton. The presentation pass below applies its interpolated
        // pose. Avoid evaluating legacy clips or remote aim in between.
        if (!luauPoseOwned)
            player.updateProceduralAnimation(
                advanceDt,
                player.aimDirection,
                player.pos,
                remoteWalking
            );
        if (!luauPoseOwned && player.isNpcActor && LuauMotionPolicy::proceduralRagdollActive() &&
            mimita::game::worldPtr()) {
            glm::vec3 aimForward = player.aimDirection;
            if (glm::length(aimForward) < 1e-4f)
                aimForward = glm::vec3(
                    std::cos(glm::radians(player.yaw)),
                    std::sin(glm::radians(player.yaw)), 0.0f);
            aimForward = glm::normalize(aimForward);
            RagdollModeSystem::instance().updateRemoteAim(
                advanceDt, *mimita::game::worldPtr(), player, aimForward,
                player.pos + aimForward * 100.0f);
        }
        interpolation.lastAnimationServerTick = render.serverTick;
    }
    else if (!remotePresentationAlive)
    {
        if (player.isNpcActor)
            RagdollModeSystem::instance().clearRemoteAim(&player);
        // Advance serial cursors without presenting stale one-shot events if
        // an old snapshot crosses the network after the actor died.
        player.networkLastDashSerial = render.dashSerial;
        player.networkLastGroundJumpSerial = render.groundJumpSerial;
        player.networkLastAirJumpSerial = render.airJumpSerial;
        player.networkLastDownDashSerial = render.downDashSerial;
        player.networkLastDirectionChangeSerial = render.directionChangeSerial;
        player.networkLastFreezeSerial = render.freezeSerial;
        player.dash.didDash = false;
        player.jump.didGroundJump = false;
        player.jump.didAirJump = false;
        player.footstepTimer = 0.0f;
    }
}

// Initial snapshot creation calls the original entry point before a
// replicated Luau pose is available for this new replica.
void updateRenderedReplica(Player& player, EntityInterpolationState& interpolation,
                           double renderTick, float dt, bool spawnDeathEffects)
{
    updateRenderedReplica(player, interpolation, renderTick, dt,
                          spawnDeathEffects, false);
}

glm::vec3 mpRemoteShooterRenderDelta(const MultiplayerContext& ctx, uint32_t shooterId)
{
    if (shooterId == 0 || shooterId == ctx.localPlayerId)
        return glm::vec3(0.0f);

    // Rendered replica body vs. newest authoritative snapshot position.
    // Re-basing muzzle/tracer visuals by this delta puts the shot exactly on
    // the body the client sees instead of the lagged/ghost authoritative spot.
    auto findDelta = [](const Player& replica,
                        const EntityInterpolationState* interp) -> glm::vec3 {
        if (!interp || !interp->hasTarget)
            return glm::vec3(0.0f);
        return replica.pos - interp->target.position;
    };

    auto playerIt = ctx.remotePlayers.find(shooterId);
    if (playerIt != ctx.remotePlayers.end())
    {
        auto interpIt = ctx.remotePlayerInterpolation.find(shooterId);
        return findDelta(playerIt->second,
                         interpIt != ctx.remotePlayerInterpolation.end()
                             ? &interpIt->second : nullptr);
    }

    auto npcIt = ctx.remoteNpcs.find(shooterId);
    if (npcIt != ctx.remoteNpcs.end())
    {
        auto interpIt = ctx.remoteNpcInterpolation.find(shooterId);
        return findDelta(npcIt->second,
                         interpIt != ctx.remoteNpcInterpolation.end()
                             ? &interpIt->second : nullptr);
    }

    return glm::vec3(0.0f);
}

glm::vec3 mpRemoteShooterMuzzle(const MultiplayerContext& ctx, uint32_t shooterId,
                                const glm::vec3& fallbackMuzzle)
{
    if (shooterId == 0 || shooterId == ctx.localPlayerId)
        return fallbackMuzzle;
    const Player* replica = nullptr;
    {
        auto it = ctx.remotePlayers.find(shooterId);
        if (it != ctx.remotePlayers.end())
            replica = &it->second;
    }
    if (!replica)
    {
        auto it = ctx.remoteNpcs.find(shooterId);
        if (it != ctx.remoteNpcs.end())
            replica = &it->second;
    }
    if (!replica)
        return fallbackMuzzle;
    // Weapon muzzle from the rendered body: forward along the rendered aim
    // (fallback to yaw), slightly up — the gun on the body the viewer sees.
    glm::vec3 fwd = glm::length(replica->aimDirection) > 0.001f
        ? glm::normalize(replica->aimDirection)
        : glm::vec3(std::cos(replica->yaw), std::sin(replica->yaw), 0.0f);
    return replica->pos + fwd * 0.9f + glm::vec3(0.0f, 0.0f, 1.15f);
}

void mpUpdateRemoteEntities(MultiplayerContext& ctx, float dt)
{
    // Free-running render clock in server-tick units, advanced by real frame
    // time. Interpolation runs on a smooth monotonic time base so the alpha is
    // always fractional at any frame rate (no packet-arrival accumulator, no
    // freeze/jump, no backward slides).
    // MONOTONIC + FREE-RUNNING: the clock only ever moves forward, and it
    // advances every frame regardless of when snapshots arrive. A late arrival
    // cannot freeze it (a frozen clock made the render time hold-then-lurch,
    // which showed up as vertical jitter on every filter) and cannot step it
    // backward (the original bug that made alpha oscillate = "double set").
    // It is re-anchored upward only if the newest data ever overtakes it.
    const auto& motionClock =
        NetworkingConfig::instance().data().remoteMotionSmoothing;
    const bool linearClock = (motionClock.renderFilter == "linear");
    const double linearCatchupTps =
        motionClock.linearCatchupRateTicksPerSecond;
    ++ctx.interpolationFrameNumber;

    // If the server regressed its tick domain (map change / server restart),
    // the old clock is invalid — reset it so monotonicity can't pin it high.
    if (ctx.lastClockAnchorServerTick != 0 &&
        ctx.latestServerTick < ctx.lastClockAnchorServerTick)
    {
        ctx.interpolationRenderTick = 0.0;
        ctx.interpolationClockStarted = false;
        ctx.interpolationClockLastUpdateMs = 0;
        ctx.lastInterpolationReanchorReason = "server-tick-regressed";
    }
    ctx.lastClockAnchorServerTick = ctx.latestServerTick;

    if (ctx.latestServerTick != 0 && ctx.lastSnapshotReceivedMs != 0)
    {
        const uint64_t nowClock = nowMs();
        if (!ctx.interpolationClockStarted)
        {
            ctx.interpolationRenderTick = (double)ctx.latestServerTick;
            ctx.interpolationClockStarted = true;
            ctx.interpolationClockLastUpdateMs = nowClock;
            ctx.lastInterpolationClockStepMs = 0.0;
        }
        else
        {
            // Advance the render clock by REAL wall-clock elapsed time for EVERY
            // render filter (not just linear). The render clock is the client's
            // estimate of the current server tick — it MUST track the server's
            // real 60 Hz tick, independent of frame rate / frame-dt semantics.
            // Advancing it by the frame `dt` let it run slower than the server
            // at low FPS (2 clients on one machine), so the fire tick drifted
            // hundreds of ticks into the past and every hit rewind missed.
            double elapsedMs = 0.0;
            elapsedMs = ctx.interpolationClockLastUpdateMs != 0 &&
                        nowClock >= ctx.interpolationClockLastUpdateMs
                ? (double)(nowClock - ctx.interpolationClockLastUpdateMs)
                : 0.0;
            ctx.interpolationClockLastUpdateMs = nowClock;
            const double dtTicks =
                elapsedMs / 1000.0 * (double)GAMEPLAY_SIMULATION_HZ;
            double clockStepTicks = dtTicks;
            if (linearClock && linearCatchupTps > 0.0)
                clockStepTicks += linearCatchupTps * (elapsedMs / 1000.0);
            ctx.interpolationRenderTick += clockStepTicks;
            ctx.lastInterpolationClockStepMs =
                clockStepTicks / (double)GAMEPLAY_SIMULATION_HZ * 1000.0;

            // The render clock can NEVER be behind the newest received server
            // tick (the client has that data). If it fell behind (drift), pull
            // it up so the fire tick stays in the server's tick domain and the
            // rewind lands on the pose the shooter actually saw.
            if (ctx.latestServerTick != 0 &&
                ctx.interpolationRenderTick < (double)ctx.latestServerTick)
            {
                const double before = ctx.interpolationRenderTick;
                ctx.interpolationRenderTick = (double)ctx.latestServerTick;
                ++ctx.interpolationReanchorCount;
                ctx.lastInterpolationReanchorMagnitudeMs =
                    (ctx.interpolationRenderTick - before) /
                    (double)GAMEPLAY_SIMULATION_HZ * 1000.0;
                ctx.lastInterpolationReanchorReason = "clock-fell-behind-newest";
                Debug::warn(Debug::Category::Networking,
                    "[NETINTERP CLOCK LIFT] latest=%u before=%.2f after=%.2f "
                    "magnitudeMs=%.1f\n",
                    ctx.latestServerTick, before, ctx.interpolationRenderTick,
                    ctx.lastInterpolationReanchorMagnitudeMs);
            }

            // Rare safety re-anchor only. Snapshot bursts must fill the buffer;
            // they must not drag the render clock forward every time the newest
            // received server tick jumps.
            const double errorTicks =
                (double)ctx.latestServerTick - ctx.interpolationRenderTick;
            const double reanchorTicks =
                motionClock.linearReanchorOnlyIfErrorSeconds *
                (double)GAMEPLAY_SIMULATION_HZ;
            if (motionClock.linearReanchorEnabled &&
                errorTicks > reanchorTicks)
            {
                const double before = ctx.interpolationRenderTick;
                ctx.interpolationRenderTick = (double)ctx.latestServerTick;
                ++ctx.interpolationReanchorCount;
                ctx.lastInterpolationReanchorMagnitudeMs =
                    (ctx.interpolationRenderTick - before) /
                    (double)GAMEPLAY_SIMULATION_HZ * 1000.0;
                ctx.lastInterpolationReanchorReason = "clock-lag-exceeded";
                Debug::warn(Debug::Category::Networking,
                    "[NETINTERP REANCHOR] reason=%s latest=%u before=%.2f after=%.2f "
                    "magnitudeMs=%.1f thresholdMs=%.1f\n",
                    ctx.lastInterpolationReanchorReason.c_str(),
                    ctx.latestServerTick, before, ctx.interpolationRenderTick,
                    ctx.lastInterpolationReanchorMagnitudeMs,
                    motionClock.linearReanchorOnlyIfErrorSeconds * 1000.0);
            }
        }
    }

    gInterpolationDebugFrame = ctx.interpolationFrameNumber;
    gInterpolationClockStepMs = ctx.lastInterpolationClockStepMs;
    gInterpolationReanchorCount = ctx.interpolationReanchorCount;
    gInterpolationReanchorMagnitudeMs =
        ctx.lastInterpolationReanchorMagnitudeMs;
    gInterpolationReanchorReason = ctx.lastInterpolationReanchorReason;

    const auto hasLuauPose = [&ctx](uint32_t id) {
        const auto it = ctx.remoteRagdoll.find(id);
        if (it == ctx.remoteRagdoll.end() || !it->second.hasData ||
            !it->second.active || it->second.target.mode != RAGDOLL_NET_LUAU)
            return false;
        const RagdollReplicationPose& pose = it->second.target;
        if (pose.count == 0) return false;
        const std::uint32_t mask = pose.ownedMask != 0
            ? pose.ownedMask : ((pose.count >= kRagdollLimbCount)
                ? 0x3fu : ((1u << pose.count) - 1u));
        int bits = 0;
        for (std::uint32_t m = mask; m; m &= (m - 1)) ++bits;
        return bits >= static_cast<int>(pose.count);
    };
    for (auto& kv : ctx.remotePlayers)
    {
        auto interpolation = ctx.remotePlayerInterpolation.find(kv.first);
        if (interpolation != ctx.remotePlayerInterpolation.end())
            updateRenderedReplica(kv.second, interpolation->second,
                                  ctx.interpolationRenderTick, dt, true,
                                  hasLuauPose(kv.first));
    }
    for (auto& kv : ctx.remoteNpcs)
    {
        auto interpolation = ctx.remoteNpcInterpolation.find(kv.first);
        if (interpolation != ctx.remoteNpcInterpolation.end())
            updateRenderedReplica(kv.second, interpolation->second,
                                  ctx.interpolationRenderTick, dt, true,
                                  hasLuauPose(kv.first));
    }

    // ── Replicated limb / ragdoll poses for remote players and NPCs ─────
    // Applied after procedural animation so the wire pose owns the replica
    // skeleton (and therefore the client hitboxes). Sampled behind real time so
    // it sits between the two most recent low-rate frames. Server-authored
    // Luau poses use the same six-limb wire path for both actor kinds.
    {
        static constexpr double kRagdollPresentationDelaySeconds = 0.10;
        const double nowRecvMs = (double)nowMs();
        for (auto& kv : ctx.remoteRagdoll)
        {
            Player* target = nullptr;
            auto playerIt = ctx.remotePlayers.find(kv.first);
            if (playerIt != ctx.remotePlayers.end())
                target = &playerIt->second;
            else
            {
                auto npcIt = ctx.remoteNpcs.find(kv.first);
                if (npcIt != ctx.remoteNpcs.end())
                    target = &npcIt->second;
            }
            if (!target && kv.first == ctx.localPlayerId &&
                mimita::game::playerPtr())
                target = mimita::game::playerPtr();
            if (!target)
            {
                RagdollModeSystem::instance().clearReplicatedBody(kv.first);
                continue;
            }

            RagdollReplicationPose pose;
            bool sampled = false;
            if (kv.second.target.mode == RAGDOLL_NET_LUAU)
            {
                // R-ENTITY-POSE-08: Luau pose and actor root share the server
                // tick render clock. Interpolate on stamped server ticks, not
                // packet arrival intervals; hold the last sample on loss.
                const RagdollReplicationState& rs = kv.second;
                if (rs.hasData && rs.active) {
                    sampled = rs.sampleAtServerTick(ctx.interpolationRenderTick, pose);
                }
            }
            else
            {
                sampled = kv.second.sample(
                    nowRecvMs, kRagdollPresentationDelaySeconds, pose);
            }
            if (sampled)
            {
                if (pose.mode == RAGDOLL_NET_LUAU) {
                    LuauAnim::applyReplicatedLocalPose(*target, pose);
                    LuauRigPose fullPose;
                    if (LuauRigReplication::sample(
                            kv.first, ctx.interpolationRenderTick,
                            fullPose) &&
                        fullPose.active &&
                        fullPose.count > kRagdollLimbCount)
                        LuauAnim::applyReplicatedRigPose(*target, fullPose);
                } else {
                    RagdollModeSystem::instance().applyReplicatedPose(
                        *target, kv.first, pose);
                }
            }
            else
            {
                RagdollModeSystem::instance().clearReplicatedBody(kv.first);
            }
        }
    }

    // ── Remote-NPC position alignment diagnostic (once per second, aggregate) ─
    // Proves body / hitbox / muzzle alignment after the direct-render fix:
    // authoritative pos, rendered body pos, hitbox, muzzle, distances, velocity,
    // snapshot age, and interpolation mode.
    {
        static uint64_t lastNpcAlignLog = 0;
        const uint64_t nowDiag = nowMs();
        if (nowDiag - lastNpcAlignLog >= 1000 && !ctx.remoteNpcs.empty())
        {
            lastNpcAlignLog = nowDiag;
            std::string summary;
            for (const auto& kv : ctx.remoteNpcs)
            {
                const auto it = ctx.remoteNpcInterpolation.find(kv.first);
                const SnapshotTransform* target =
                    (it != ctx.remoteNpcInterpolation.end() && it->second.hasTarget)
                        ? &it->second.target : nullptr;
                const glm::vec3 auth = target ? target->position : kv.second.pos;
                const glm::vec3 render = kv.second.pos;
                const Capsule cap = kv.second.getCapsule();
                const glm::vec3 hitbox = (cap.a + cap.b) * 0.5f;
                const glm::vec3 muzzle = render + glm::vec3(0.0f, 0.0f, 0.8f);
                const uint64_t ageMs = target
                    ? (nowDiag > target->receivedMs ? nowDiag - target->receivedMs : 0)
                    : 0;
                char buf[256];
                snprintf(buf, sizeof(buf),
                    "npc=%u auth=(%.1f,%.1f,%.1f) render=(%.1f,%.1f,%.1f) "
                    "hitbox=(%.1f,%.1f,%.1f) muzzle=(%.1f,%.1f,%.1f) "
                    "dAuthRender=%.2f dRenderMuzzle=%.2f vel=(%.1f,%.1f,%.1f) "
                    "ageMs=%llu interp=%s; ",
                    kv.first,
                    auth.x, auth.y, auth.z,
                    render.x, render.y, render.z,
                    hitbox.x, hitbox.y, hitbox.z,
                    muzzle.x, muzzle.y, muzzle.z,
                    glm::length(auth - render), glm::length(render - muzzle),
                    kv.second.vel.x, kv.second.vel.y, kv.second.vel.z,
                    (unsigned long long)ageMs,
                    NetworkingConfig::instance().data().remotePlayers.directRender
                        ? "direct" : "interp");
                summary += buf;
            }
            Debug::warn(Debug::Category::NpcCombat,
                "[CLIENT NPC ALIGN] %s\n", summary.c_str());
        }
    }

    // ── Per-second client/server divergence report ───────────────────
    // Always-on (configurable via debuglogger.json "network" level, default
    // verbose). Writes the exact client-side numbers / true-false states into
    // logs/<date>/Network_log_<runid>.txt so a test can compare what THIS
    // client sees (local predicted pos/hp, rendered remote positions, shot
    // verdicts) against what the server thinks.
    {
        static uint64_t lastNetDivergenceLog = 0;
        const uint64_t nowDiv = nowMs();
        if (nowDiv - lastNetDivergenceLog >= 1000 &&
            ::StructuredLogger::instance().shouldLog(
                ::StructuredCategory::Network, ::StructuredLevel::Verbose))
        {
            lastNetDivergenceLog = nowDiv;
            std::string msg;

            char buf[512];
            snprintf(buf, sizeof(buf),
                "clock tick=%.2f stepMs=%.1f reanchor=%u reason=%s mode=%s",
                ctx.interpolationRenderTick, ctx.lastInterpolationClockStepMs,
                (unsigned)ctx.interpolationReanchorCount,
                ctx.lastInterpolationReanchorReason.empty()
                    ? "none" : ctx.lastInterpolationReanchorReason.c_str(),
                NetworkingConfig::instance().data().remoteMotionSmoothing.renderFilter.c_str());
            msg += buf;

            if (mimita::game::playerPtr() && ctx.hasLocalServerPosition)
            {
                const glm::vec3 corr = ctx.localServerPosition - mimita::game::playerPtr()->pos;
                const float err = glm::length(corr);
                const MovementValidationConfig mvCfg;
                snprintf(buf, sizeof(buf),
                    " | local me=(%.2f,%.2f,%.2f) srv=(%.2f,%.2f,%.2f) "
                    "d=%.3fm class=%s hpMe=%d hpSrv=%d hpDelta=%d "
                    "hasSrv=%d reconciled=%d teleportAck=%d resync=%d",
                    mimita::game::playerPtr()->pos.x, mimita::game::playerPtr()->pos.y, mimita::game::playerPtr()->pos.z,
                    ctx.localServerPosition.x, ctx.localServerPosition.y,
                    ctx.localServerPosition.z, err,
                    movementCorrectionClassName(
                        classifyMovementCorrection(err, mvCfg)),
                    mimita::game::playerPtr()->currentHp, ctx.localServerHealth,
                    mimita::game::playerPtr()->currentHp - ctx.localServerHealth,
                    (int)ctx.hasLocalServerPosition,
                    (int)ctx.localPlayerReconciled,
                    (int)ctx.awaitingTeleportAck,
                    (int)ctx.teleportResync);
                msg += buf;
            }

            uint64_t totHold = 0, totUnderrun = 0, totGlide = 0, totJump = 0,
                     totHardSnap = 0;
            auto accumulate = [&](const auto& map)
            {
                for (const auto& kv : map)
                {
                    totHold += kv.second.holdCount;
                    totUnderrun += kv.second.bufferUnderrunCount;
                    totGlide += kv.second.glideSnapCount;
                    totJump += kv.second.renderJumpCount;
                    totHardSnap += kv.second.hardSnapCount;
                }
            };
            accumulate(ctx.remotePlayerInterpolation);
            accumulate(ctx.remoteNpcInterpolation);

            snprintf(buf, sizeof(buf),
                " | remotes players=%zu npcs=%zu "
                "holds=%llu underruns=%llu glides=%llu jumps=%llu snaps=%llu",
                ctx.remotePlayers.size(), ctx.remoteNpcs.size(),
                (unsigned long long)totHold,
                (unsigned long long)totUnderrun,
                (unsigned long long)totGlide,
                (unsigned long long)totJump,
                (unsigned long long)totHardSnap);
            msg += buf;

            snprintf(buf, sizeof(buf),
                " | hits pred=%llu conf=%llu rej=%llu",
                (unsigned long long)ctx.predictedHits,
                (unsigned long long)ctx.confirmedHits,
                (unsigned long long)ctx.rejectedHits);
            msg += buf;

            // Per-remote-entity one-liner: server target vs client rendered.
            char entBuf[256];
            for (const auto& kv : ctx.remoteNpcInterpolation)
            {
                const auto& s = kv.second;
                if (!s.hasTarget) continue;
                auto repIt = ctx.remoteNpcs.find(kv.first);
                const glm::vec3 render =
                    repIt != ctx.remoteNpcs.end() ? repIt->second.pos : s.target.position;
                snprintf(entBuf, sizeof(entBuf),
                    " | npc%u srv=(%.1f,%.1f,%.1f) ren=(%.1f,%.1f,%.1f) "
                    "d=%.2f hold=%u glide=%u under=%u jump=%u",
                    kv.first, s.target.position.x, s.target.position.y,
                    s.target.position.z, render.x, render.y, render.z,
                    glm::length(s.target.position - render),
                    (unsigned)s.holdCount, (unsigned)s.glideSnapCount,
                    (unsigned)s.bufferUnderrunCount, (unsigned)s.renderJumpCount);
                msg += entBuf;
            }
            for (const auto& kv : ctx.remotePlayerInterpolation)
            {
                const auto& s = kv.second;
                if (!s.hasTarget) continue;
                auto repIt = ctx.remotePlayers.find(kv.first);
                const glm::vec3 render =
                    repIt != ctx.remotePlayers.end() ? repIt->second.pos : s.target.position;
                snprintf(entBuf, sizeof(entBuf),
                    " | p%u srv=(%.1f,%.1f,%.1f) ren=(%.1f,%.1f,%.1f) "
                    "d=%.2f hold=%u glide=%u under=%u jump=%u",
                    kv.first, s.target.position.x, s.target.position.y,
                    s.target.position.z, render.x, render.y, render.z,
                    glm::length(s.target.position - render),
                    (unsigned)s.holdCount, (unsigned)s.glideSnapCount,
                    (unsigned)s.bufferUnderrunCount, (unsigned)s.renderJumpCount);
                msg += entBuf;
            }

            ::StructuredLogger::Entry e;
            e.category = ::StructuredCategory::Network;
            e.level = ::StructuredLevel::Verbose;
            e.eventId = "client-divergence";
            e.reason = "client vs server state summary";
            e.sourceFile = __FILE__;
            e.sourceLine = __LINE__;
            e.functionName = __FUNCTION__;
            if (msg.size() > 3000) msg.resize(3000);
            e.message = msg;
            ::StructuredLogger::instance().write(e);
        }
    }
}

} // namespace MimitaNet

// build timing touch 2026-08-08T20:21:46.5042606-04:00
