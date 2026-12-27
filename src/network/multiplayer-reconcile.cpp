// 07 21 2026, 17 10
/* purpose
* Owns client local-player reconciliation against authoritative server snapshots.
* Applies lifecycle snaps for spawn, respawn, teleport, reconnect, death, and catastrophic divergence.
* Reports correction severity using the same movement validation thresholds as the server.
* Eases ordinary drift/actor corrections toward authority (config-gated) so the
* locally predicted body does not hard-snap in normal play.
* Does NOT parse network packets, send input packets, or own server validation policy.
* Does NOT replace local physics prediction or remote entity interpolation.
* Does NOT smooth over authoritative lifecycle changes.
*/

#include "network/movement-validation-types.h"
#include "entities/actor-body.h"
#include "physics/movement/player-movement-state.h"
#include "entities/avatar-rig.h"
#include "network/multiplayer-context.h"
#include "network/server.h"
#include "vehicles/vehicle-system.h"
#include "network/disagreement-visuals.h"
#include "network/pending-victim-damage.h"
#include "combat/weapon-runtime.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "config/networking-config.h"
#include "debug/structured-log.h"
#include "debug/debug-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/network-policy-api.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <glm/glm.hpp>

namespace MimitaNet {

void mpReconcileLocalPlayer(MultiplayerContext& ctx, Player& player, float dt)
{
    if (!ctx.connected || !ctx.hasLocalServerPosition)
        return;

    // A seated actor is owned by the vehicle seat, not by the on-foot
    // movement snapshot (which is a capsule position). Reconciling it here
    // re-inserts the capsule offset and makes the actor snap between the seat
    // and the snapshot every tick.
    if (player.seatedVehicleId != 0 ||
        VehicleSystem::instance().hasLocalDriver())
        return;

    // ── Local prediction/reconciliation telemetry ─────────────────────
    // Emits a once-per-second window so a pinned client journal can prove the
    // locally predicted body moves smoothly: max per-frame delta, snap-frame
    // count (delta above a visible threshold), and correction counts by mode.
    static glm::vec3 sLastLocalPos{0.0f};
    static bool sHasLastLocalPos = false;
    static uint64_t sTelemetryWindowStartMs = 0;
    static float sWindowMaxFrameDelta = 0.0f;
    static uint32_t sWindowSnapFrames = 0;
    static uint32_t sWindowCorrections = 0;
    static uint32_t sWindowHardCorrections = 0;
    static uint32_t sWindowSmoothCorrections = 0;
    static float sWindowMaxCorrectionError = 0.0f;
    const uint64_t telemetryNowMs = nowMs();
    if (sTelemetryWindowStartMs == 0)
        sTelemetryWindowStartMs = telemetryNowMs;
    if (sHasLastLocalPos)
    {
        const float frameDelta = glm::length(player.pos - sLastLocalPos);
        sWindowMaxFrameDelta = std::max(sWindowMaxFrameDelta, frameDelta);
        constexpr float LOCAL_SNAP_FRAME_DELTA_M = 0.5f;
        if (frameDelta > LOCAL_SNAP_FRAME_DELTA_M)
            ++sWindowSnapFrames;
    }
    sLastLocalPos = player.pos;
    sHasLastLocalPos = true;
    if (telemetryNowMs - sTelemetryWindowStartMs >= 1000)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "local.reconcile", std::to_string(ctx.localPlayerId),
            "client local prediction and reconciliation window",
            ctx.latestLocalSnapshotTick,
            nlohmann::json{
                {"window_ms", telemetryNowMs - sTelemetryWindowStartMs},
                {"max_frame_delta_m", sWindowMaxFrameDelta},
                {"snap_frames", sWindowSnapFrames},
                {"corrections", sWindowCorrections},
                {"hard_corrections", sWindowHardCorrections},
                {"smooth_corrections", sWindowSmoothCorrections},
                {"max_correction_error_m", sWindowMaxCorrectionError},
                {"movement_mode", player.avatarRig().movement.mode},
                {"position", {player.pos.x, player.pos.y, player.pos.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        sTelemetryWindowStartMs = telemetryNowMs;
        sWindowMaxFrameDelta = 0.0f;
        sWindowSnapFrames = 0;
        sWindowCorrections = 0;
        sWindowHardCorrections = 0;
        sWindowSmoothCorrections = 0;
        sWindowMaxCorrectionError = 0.0f;
    }

    // ── Epoch changed: apply authoritative transform immediately ──────
    // When the server increments its epoch, the client must hard-snap
    // to the server position before any local movement or input is built.
    // This handles spawn, respawn, teleport, and reconnect.
    if (ctx.localServerEpoch != 0 &&
        ctx.lastAppliedEpoch != ctx.localServerEpoch)
    {
        printf("[CLIENT AUTHORITATIVE SNAPSHOT] playerId=%u "
               "snapshotEpoch=%u previousServerEpoch=%u lastAppliedEpoch=%u "
               "position=(%.2f,%.2f,%.2f) needsApply=1\n",
               ctx.localPlayerId,
               (uint32_t)ctx.localServerEpoch,
               (uint32_t)ctx.localServerEpoch,
               (uint32_t)ctx.lastAppliedEpoch,
               ctx.localServerPosition.x,
               ctx.localServerPosition.y,
               ctx.localServerPosition.z);

        mpApplyAuthoritativeTransform(ctx, player);
        ctx.lastAppliedEpoch = ctx.localServerEpoch;
        ctx.localPlayerReconciled = true;

        if (ctx.proceduralTeleportPending &&
            ctx.localServerEpoch != ctx.proceduralTeleportStartEpoch)
        {
            printf("[CLIENT PROCEDURAL TELEPORT COMPLETE] playerId=%u "
                   "epoch=%u position=(%.2f,%.2f,%.2f)\n",
                   ctx.localPlayerId,
                   (unsigned)ctx.localServerEpoch,
                   ctx.localServerPosition.x,
                   ctx.localServerPosition.y,
                   ctx.localServerPosition.z);
            ctx.proceduralTeleportPending = false;
            ctx.teleportResync = true;
        }
    }

    // Client-authoritative roll avatars: the local prediction owns the
    // transform, so skip drift correction (the epoch hard-snap above still
    // applies for spawn/respawn/teleport).
    if (player.avatarRig().movement.mode == "roll")
        return;

    const glm::vec3 clientPosition = player.pos;
    const glm::vec3 correction = ctx.localServerPosition - player.pos;
    const float error = glm::length(correction);
    // Wire the tunable hard-snap distance from config so
    // config/networkingconfig.json local_player_reconciliation.hard_snap_distance
    // actually controls when the client hard-snaps to the server position.
    MovementValidationConfig correctionConfig;
    correctionConfig.majorCorrectionDistance =
        NetworkingConfig::instance().data().localReconciliation.hardSnapDistance;
    const MovementCorrectionClass correctionClass =
        classifyMovementCorrection(error, correctionConfig);
    constexpr float CORRECTION_LOG_DISTANCE = 0.5f;
    mimita_network_policy::ReconcilePolicyV1 reconcilePolicy{};
    reconcilePolicy.version = mimita_network_policy::ABI_VERSION;
    reconcilePolicy.structSize = sizeof(reconcilePolicy);
    reconcilePolicy.positionError = error;
    reconcilePolicy.hardSnapDistance =
        correctionConfig.majorCorrectionDistance;
    reconcilePolicy.correctionLogDistance = CORRECTION_LOG_DISTANCE;
    bool moduleLogCorrection = error >= CORRECTION_LOG_DISTANCE;
    if (ModuleHost::instance().networkReconcilePolicy(&reconcilePolicy))
        moduleLogCorrection = reconcilePolicy.outLogCorrection != 0;
    constexpr uint64_t TELEPORT_ACK_TIMEOUT_MS = 1500;
    const uint64_t currentMs = nowMs();
    if (ctx.awaitingTeleportAck &&
        currentMs - ctx.pendingTeleportSentMs > TELEPORT_ACK_TIMEOUT_MS)
    {
        ctx.awaitingTeleportAck = false;
        ctx.teleportResync = true;
    }
    const bool initialSpawn = !ctx.localPlayerReconciled;

    // ── Authoritative lifecycle detection ─────────────────────────────
    // A new life is detected when the server epoch advances past our
    // pending respawn start epoch AND the server reports health > 0.
    const uint32_t previousLocalSpawnGeneration = player.spawnGeneration;
    const bool spawnGenerationAdvanced = ctx.lastKnownSpawnGeneration != 0 &&
        ctx.lastKnownSpawnGeneration > previousLocalSpawnGeneration;
    const uint32_t prevEpoch = (uint32_t)ctx.lastAppliedEpoch;
    const uint32_t newEpoch = (uint32_t)ctx.localServerEpoch;
    const bool epochAdvanced = newEpoch != 0 && newEpoch > prevEpoch;
    const bool authoritativeNewLife = ctx.localServerHealth > 0 &&
        (spawnGenerationAdvanced ||
         (ctx.pendingRespawnSerial != 0 && epochAdvanced &&
          (ctx.pendingRespawnStartEpoch == 0 ||
           newEpoch > (uint32_t)ctx.pendingRespawnStartEpoch) &&
          ctx.lastAppliedEpoch == ctx.localServerEpoch));

    const bool serverKilledPlayer = ctx.localServerHealth <= 0 && !player.dead;
    // Legacy health-transition based detection (still useful for non-respawn deaths)
    const bool serverRespawnedPlayer =
        !authoritativeNewLife &&
        ctx.localServerHealth > 0 &&
        ctx.lastSeenServerHealth <= 0 &&
        ctx.localPlayerReconciled;

    // Catastrophic divergence: only apply after the current authoritative
    // epoch has been applied locally.  This prevents a stale server position
    // from snapping the player while initial spawn/respawn/teleport
    // acknowledgement is still in flight.
    const bool authoritativeEpochReady =
        ctx.localServerEpoch != 0 &&
        ctx.transformEpoch == ctx.localServerEpoch &&
        ctx.lastAppliedEpoch == ctx.localServerEpoch;
    const bool catastrophicDivergence =
        authoritativeEpochReady &&
        ctx.localPlayerReconciled &&
        correctionClass == MovementCorrectionClass::Major &&
        !ctx.awaitingTeleportAck &&
        !player.dead;

    // Post-blackout resync: after a snapshot gap (blackout/reconnect) the local
    // prediction may have drifted Medium-far from the server's authoritative
    // position. Snap it back so it self-corrects instead of sticking until the
    // next death. Only fires when the divergence is real (> 1.5 units) and the
    // authoritative epoch has been applied.
    constexpr float POST_GAP_MIN_ERROR = 1.5f;
    const bool postGapResyncActive =
        ctx.postGapResync &&
        currentMs < ctx.postGapResyncDeadlineMs &&
        ctx.localPlayerReconciled &&
        authoritativeEpochReady &&
        !ctx.awaitingTeleportAck &&
        !player.dead &&
        error > POST_GAP_MIN_ERROR;

    const bool teleportCompletionResync =
        ctx.teleportResync && !ctx.awaitingTeleportAck;
    const bool epochChanged =
        ctx.localPlayerReconciled &&
        ctx.localServerEpoch != ctx.lastAppliedEpoch &&
        ctx.localServerEpoch != 0;
    const bool serverActorCollision =
        authoritativeEpochReady &&
        ctx.localPlayerReconciled &&
        !ctx.awaitingTeleportAck &&
        !player.dead &&
        (ctx.localServerStateFlags & NET_STATE_ACTOR_COLLISION) != 0 &&
        error > 0.02f;
    const bool serverPositionCorrection =
        ((ctx.hasPendingServerPositionCorrection && ctx.localPlayerReconciled) ||
         (authoritativeEpochReady && ctx.localPlayerReconciled &&
          (ctx.localServerStateFlags & NET_STATE_POSITION_CORRECTED) != 0)) &&
        !ctx.awaitingTeleportAck &&
        !player.dead &&
        (ctx.hasPendingServerPositionCorrection || error > 0.001f);
    const bool applyPosition =
        initialSpawn || serverRespawnedPlayer || catastrophicDivergence ||
        postGapResyncActive || teleportCompletionResync || epochChanged ||
        serverActorCollision || serverPositionCorrection;

    const bool isLifecycleHardApply =
        initialSpawn || serverRespawnedPlayer || catastrophicDivergence ||
        postGapResyncActive || teleportCompletionResync || epochChanged;
    const auto& localReconcileConfig =
        NetworkingConfig::instance().data().localReconciliation;
    const bool smoothCorrections =
        localReconcileConfig.enabled &&
        (localReconcileConfig.correctionMode == "smooth" ||
         localReconcileConfig.correctionMode == "bounded");

    if (applyPosition)
    {
        ctx.teleportResync = false;
        ctx.postGapResync = false;
    }

    if (applyPosition)
    {
        const glm::vec3 predictedPosition = player.pos;
        const bool applyEventCorrection =
            serverPositionCorrection && ctx.hasPendingServerPositionCorrection;
        const glm::vec3 correctionTarget = applyEventCorrection
            ? ctx.pendingServerPositionCorrection
            : ctx.localServerPosition;
        // Lifecycle snaps (spawn, respawn, teleport, reconnect, catastrophic
        // divergence) stay immediate. Ordinary drift and actor-collision
        // corrections may be eased so the predicted body never hard-snaps. An
        // error beyond hard_snap_distance still takes the immediate path.
        const bool smoothableCorrection =
            (serverActorCollision || serverPositionCorrection) &&
            !isLifecycleHardApply;
        const bool hardApply =
            !smoothCorrections || !smoothableCorrection ||
            !(error <= correctionConfig.majorCorrectionDistance);

        if (hardApply)
        {
            if (applyEventCorrection)
            {
                player.pos = correctionTarget;
                player.lastValidWorldCollisionPosition = player.pos;
                player.hasLastValidWorldCollisionPosition = true;
                player.updateModelWorldTransforms();
                ctx.hasPendingServerPositionCorrection = false;
            }
            else
                mpApplyAuthoritativeTransform(ctx, player);
        }
        else
        {
            // Smooth correction: ease the predicted transform toward the
            // authoritative target instead of teleporting in one frame.
            // Velocity and yaw stay locally predicted, so the body and pose
            // converge without a visible snap.
            const double durationSeconds =
                std::max(0.001, localReconcileConfig.correctionDurationSeconds);
            const float frameDt = std::clamp(dt, 0.0f, 0.05f);
            const float alpha = frameDt > 0.0f
                ? 1.0f - std::exp(-frameDt / (float)durationSeconds)
                : 1.0f;
            player.pos += (correctionTarget - player.pos) * alpha;
            if (glm::length(correctionTarget - player.pos) < 0.005f)
                player.pos = correctionTarget;
            player.lastValidWorldCollisionPosition = player.pos;
            player.hasLastValidWorldCollisionPosition = true;
            player.updateModelWorldTransforms();
            if (applyEventCorrection)
                ctx.hasPendingServerPositionCorrection = false;
        }
        if (serverActorCollision || serverPositionCorrection)
        {
            ++sWindowCorrections;
            if (hardApply)
                ++sWindowHardCorrections;
            else
                ++sWindowSmoothCorrections;
            sWindowMaxCorrectionError =
                std::max(sWindowMaxCorrectionError, error);
        }
        if (authoritativeEpochReady)
            ctx.lastAppliedEpoch = ctx.localServerEpoch;

        // Local-only correction indicator for the corrected player.
        // Catastrophic divergence is the one applyPosition case that is a real
        // client/server disagreement (not spawn, respawn, or a requested teleport).
        if (catastrophicDivergence)
        {
            DisagreementEvent event;
            event.timeMs = currentMs;
            event.reason = DISAGREEMENT_POSITION_CORRECTION;
            event.position = predictedPosition;
            event.correction = ctx.localServerPosition - predictedPosition;
            event.description = "catastrophic divergence";
            spawnLocalDisagreementIndicator(event);
        }
        if (serverActorCollision)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "actor.collision.reconcile", "local_player",
                "applied_authoritative_actor_collision",
                ctx.latestLocalSnapshotTick,
                nlohmann::json{
                    {"source", "client"},
                    {"error_m", error},
                    {"predicted", {predictedPosition.x, predictedPosition.y,
                                   predictedPosition.z}},
                    {"authoritative", {correctionTarget.x, correctionTarget.y,
                                       correctionTarget.z}},
                    {"applied", {player.pos.x, player.pos.y, player.pos.z}},
                    {"reconcile_mode", hardApply ? "hard" : "smooth"},
                    {"server_tick", ctx.latestLocalSnapshotTick},
                    {"transform_epoch", (uint32_t)ctx.localServerEpoch}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (serverPositionCorrection)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "movement.position-correction.applied", "local_player",
                "applied server collision or movement correction independent of drift threshold",
                ctx.latestLocalSnapshotTick,
                nlohmann::json{
                    {"error_m", error},
                    {"predicted", {predictedPosition.x, predictedPosition.y,
                                   predictedPosition.z}},
                    {"authoritative", {correctionTarget.x, correctionTarget.y,
                                       correctionTarget.z}},
                    {"applied", {player.pos.x, player.pos.y, player.pos.z}},
                    {"reconcile_mode", hardApply ? "hard" : "smooth"},
                    {"server_tick", ctx.latestLocalSnapshotTick},
                    {"transform_epoch", (uint32_t)ctx.localServerEpoch},
                    {"geometry_revision", ctx.appliedGeometryRevision},
                    {"geometry_transition",
                     ctx.geometryTransitionStartMs != 0 &&
                         nowMs() - ctx.geometryTransitionStartMs < 5000}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // ── Lifecycle-aware health reconciliation ─────────────────────────
    const int localHealthBefore = player.currentHp;
    const int localMaxHealthBefore = player.maxHp;
    if (authoritativeNewLife || serverRespawnedPlayer)
    {
        const bool wasDead = player.dead;
        ctx.pendingVictimHealth.clear();
    player.currentHp = ctx.localServerHealth;
    player.maxHp = ctx.localServerHealth;
    for (int part = 0; part < 6; ++part)
        player.body->partHealth[(size_t)part] = ctx.localServerPartHealth[part];
        player.dead = false;
        player.netPredictedDead = false;
        player.networkDeathPresented = false;
        player.proceduralFrozen = false;
        player.movementState().sprint = MovementSprintState{};
        player.deathAnim = Player::DeathAnimState{};
        player.respawnTimer = 0.0f;
        player.killedBy.clear();
        player.spawnGeneration = ctx.lastKnownSpawnGeneration;
        resetAllWeaponRuntimesForSpawn(player, "multiplayer-reconcile spawn");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "client.local.spawn_reconciled", std::to_string(ctx.localPlayerId),
            spawnGenerationAdvanced
                ? "authoritative spawn generation cleared the local dead render gate"
                : "authoritative health transition cleared the local dead render gate",
            ctx.latestLocalSnapshotTick,
            nlohmann::json{{"actor_id", ctx.localPlayerId},
                           {"respawn_detection", spawnGenerationAdvanced
                                ? "spawn_generation" : "health_transition_or_request"},
                           {"spawn_generation_before", previousLocalSpawnGeneration},
                           {"spawn_generation_after", player.spawnGeneration},
                           {"pending_respawn_serial", ctx.pendingRespawnSerial},
                           {"transform_epoch", (uint32_t)ctx.localServerEpoch},
                           {"health", player.currentHp},
                           {"dead_before", wasDead},
                           {"dead_after", player.dead},
                           {"snapshot_tick", ctx.latestLocalSnapshotTick},
                           {"position", {player.pos.x, player.pos.y, player.pos.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        printf("[CLIENT RESPAWN CONFIRMED] playerId=%u requestSerial=%u "
               "epoch=%u snapshotTick=%u position=(%.2f,%.2f,%.2f) "
               "health=%d pendingMs=%llu\n",
               ctx.localPlayerId, ctx.pendingRespawnSerial,
               newEpoch, ctx.latestLocalSnapshotTick,
               ctx.localServerPosition.x, ctx.localServerPosition.y,
               ctx.localServerPosition.z,
               ctx.localServerHealth,
               (unsigned long long)(nowMs() - ctx.pendingRespawnStartedMs));
        ctx.pendingRespawnSerial = 0;
        ctx.pendingRespawnStartEpoch = 0;

        // The authoritative spawn can arrive through the snapshot path before
        // the respawn packet, or after the reliable event was deduped. Arm the
        // SpawnAck here too so the server cannot stay in AwaitingSpawnAck and
        // gate out auto-seat. The mpTick retry loop sends it.
        if (ctx.connected && ctx.localPlayerId &&
            ctx.pendingSpawnAckGeneration != player.spawnGeneration)
        {
            ctx.pendingSpawnAckGeneration = player.spawnGeneration;
            ctx.pendingSpawnAckEpoch =
                static_cast<uint32_t>(ctx.localServerEpoch);
            ctx.pendingSpawnAckLastSendMs = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "client.actor.spawn_ack.armed",
                std::to_string(ctx.localPlayerId),
                "armed SpawnAck from the snapshot new-life path",
                ctx.latestLocalSnapshotTick,
                nlohmann::json{
                    {"actor_id", ctx.localPlayerId},
                    {"spawn_generation", ctx.pendingSpawnAckGeneration},
                    {"transform_epoch", ctx.pendingSpawnAckEpoch},
                    {"source", "snapshot_reconcile"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    else if (serverKilledPlayer && ctx.pendingVictimHealth.empty())
    {
        // Death timed to the shot visual: when a server-confirmed damage event
        // for this life is still held (pendingVictimHealth), the death applies
        // when the pending is drained — not the frame the snapshot shows 0.
        player.currentHp = 0;

        // Server-confirmed local death: spawn the death ellipsoid so the victim
        // sees it even though the death was not locally predicted.
        if (NetworkingConfig::instance().data().deathEffects.localPlayerDeathEffect)
        {
            const auto& deCfg = HitEffects::config().deathEllipsoid;
            if (deCfg.enabled)
            {
                EffectPartSystem::instance().spawnDeathEllipsoid(
                    player.pos, glm::vec3(0.0f, 0.0f, 1.0f),
                    deCfg.length, deCfg.radius, deCfg.lifetime,
                    player.sizeScale);
            }
            Debug::log(Debug::Category::Networking,
                "[NET LOCAL DEATH FX] playerId=%u pos=(%.1f,%.1f,%.1f)",
                ctx.localPlayerId, player.pos.x, player.pos.y, player.pos.z);
        }
    }
    else if (ctx.localPlayerReconciled)
    {
        // Within same life the local player's HP is event-driven and timed to
        // the shot visual (see pendingVictimHealth / mpDrainPendingVictimHealth).
        // Snapshots only feed server health RISES (kill-heal flows up so the
        // 100% heal-back always sticks); they never drop HP here.
        if (ctx.lastAppliedEpoch == ctx.localServerEpoch &&
            ctx.localServerHealth > player.currentHp)
            player.currentHp = ctx.localServerHealth;
        // The server's max HP (healthall override) can exceed the local max.
        // Track the highest server health seen this life so the bar shows the
        // real denominator (999/999, not 999/100).
        if (ctx.localServerHealth > player.maxHp)
            player.maxHp = ctx.localServerHealth;
    }
    else
    {
        // First reconciliation of this epoch — apply server health directly
        player.currentHp = ctx.localServerHealth;
        if (ctx.localServerHealth > player.maxHp)
            player.maxHp = ctx.localServerHealth;
    }
    if (player.currentHp != localHealthBefore || player.maxHp != localMaxHealthBefore)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.local-player.health-state", std::to_string(ctx.localPlayerId),
            "client reconciled local health from authoritative server state",
            ctx.latestLocalSnapshotTick,
            nlohmann::json{{"actor_id", ctx.localPlayerId},
                           {"current_hp_before", localHealthBefore},
                           {"current_hp", player.currentHp},
                           {"max_health_before", localMaxHealthBefore},
                           {"max_health", player.maxHp},
                           {"server_health", ctx.localServerHealth},
                           {"server_epoch", ctx.localServerEpoch},
                           {"spawn_generation", player.spawnGeneration},
                           {"dead", player.dead}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    ctx.lastSeenServerHealth = ctx.localServerHealth;

    // Local body-part layers follow the authoritative snapshot every time, not
    // only on respawn, so skin/meat/bone and destroyed limbs stay visible.
    for (int part = 0; part < kActorBodyPartCount; ++part) {
        const ActorBodyPart bodyPart = (ActorBodyPart)part;
        const uint8_t beforeHealth = player.body->partHealth[(size_t)part];
        const uint8_t afterHealth = ctx.localServerPartHealth[part];
        if (beforeHealth == afterHealth)
            continue;
        const ActorBodyLayer beforeLayer = player.body->layer(bodyPart);
        player.body->partHealth[(size_t)part] = afterHealth;
        const ActorBodyLayer afterLayer = player.body->layer(bodyPart);
        if (beforeLayer != afterLayer) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "bloodtest.body-layer.changed", std::to_string(ctx.localPlayerId),
                "local authoritative body-part layer changed", ctx.latestLocalSnapshotTick,
                nlohmann::json{
                    {"actor_id", ctx.localPlayerId},
                    {"part_id", actorBodyPartName(bodyPart)},
                    {"health_before", beforeHealth},
                    {"health_after", afterHealth},
                    {"layer_before", (int)beforeLayer},
                    {"layer_after", (int)afterLayer},
                    {"tick", ctx.latestLocalSnapshotTick}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Melee meters are absolute values from the local actor's snapshot. They
    // never accumulate here, so a repeated snapshot cannot add percent twice.
    player.percent = ctx.localServerMeleePercent;
    player.meleeShieldFraction = std::clamp(ctx.localServerMeleeShield, 0.0f, 1.0f);
    player.meleeShieldActive =
        (ctx.localServerStateFlags & NET_STATE_SHIELDING) != 0;

    // Actor-pair prediction and push live in the shared fixed-tick solver
    // (src/physics/movement/actor-pair-collision.cpp). This reconciler only
    // applies the authoritative result selected by the server collision flag.

    const bool logCorrection =
        initialSpawn || applyPosition || moduleLogCorrection;
    if (logCorrection &&
        (applyPosition || currentMs - ctx.lastLocalCorrectionLogMs >= 500))
    {
        printf("[LOCAL CORRECTION] distance=%.3f class=%s "
               "serverPos=(%.2f,%.2f,%.2f) clientPos=(%.2f,%.2f,%.2f) "
               "applied=%d reason=%s localEpoch=%u serverEpoch=%u lastAppliedEpoch=%u\n",
               error,
               movementCorrectionClassName(correctionClass),
               ctx.localServerPosition.x,
               ctx.localServerPosition.y,
               ctx.localServerPosition.z,
               clientPosition.x,
               clientPosition.y,
               clientPosition.z,
               (int)applyPosition,
                initialSpawn ? "initial-spawn" :
                serverRespawnedPlayer ? "server-respawn" :
                catastrophicDivergence ? "catastrophic-divergence" :
                epochChanged ? "epoch-changed" :
                serverPositionCorrection ? "server-position-correction" :
                serverActorCollision ? "actor-collision" :
                serverKilledPlayer ? "server-death" : "within-tolerance",
               ctx.transformEpoch,
               (uint32_t)ctx.localServerEpoch,
               (uint32_t)ctx.lastAppliedEpoch);
        ctx.lastLocalCorrectionLogMs = currentMs;
    }
    ctx.localPlayerReconciled = true;
}

// Bounded backlog: more than this many queued hits, or a hit held longer than
// this, is applied in one explicit step instead of waiting for the shot visual.
// 120 ms is shorter than the 250 ms max-hold, so a slow frame surfaces the
// disagreement instead of letting health drop silently after the hold. The
// flush is once per draining pass, so it cannot repeat for the same entries.
constexpr std::size_t kDamageQueueFlushDepth = 3;
constexpr uint64_t kDamageQueueFlushAgeMs = 120;

// Apply server-confirmed victim health changes in step with the shot visual.
// DamageConfirmedEvent packets queue a pending change with a short render-delay
// hold; once the hold elapses the HP drops exactly when the corresponding shot
// visual plays (both are delayed by the same render delay).
void mpDrainPendingVictimHealth(MultiplayerContext& ctx, Player& player)
{
    const uint64_t now = nowMs();
    const double maxHoldMs = NetworkingConfig::instance().data()
        .eventTimeline.remoteEffectMaximumHoldMs;
    uint64_t oldestReceived = 0;
    for (const auto& pending : ctx.pendingVictimHealth)
    {
        if (pending.receivedMs != 0 &&
            (oldestReceived == 0 || pending.receivedMs < oldestReceived))
            oldestReceived = pending.receivedMs;
    }
    const uint64_t oldestAgeMs =
        oldestReceived != 0 && now > oldestReceived ? now - oldestReceived : 0;
    // A slow frame or a stalled attacker timeline must not accumulate damage:
    // flush the whole queue in one authoritative step and surface it, instead
    // of dropping health in a burst later without a matching shot. The flush is
    // global: if any victim (local player, remote player, or NPC) hits the
    // bound, every queue is applied in one step so nothing keeps waiting.
    const bool localBacklog =
        ctx.pendingVictimHealth.size() >= kDamageQueueFlushDepth ||
        oldestAgeMs >= kDamageQueueFlushAgeMs;
    const bool remoteBacklog = mpRemoteDamageQueueBacklog(ctx);
    const bool backlogFlush = localBacklog || remoteBacklog;
    const uint64_t remoteOldestAgeMs = mpRemoteDamageQueueOldestAgeMs();
    const int healthBeforeFlush = player.currentHp;
    bool killedByFlush = false;
    int flushed = 0;
    for (auto it = ctx.pendingVictimHealth.begin();
         it != ctx.pendingVictimHealth.end(); )
    {
        // A delayed damage event belongs to the life that produced it. Once
        // the server has published a newer spawn generation, applying that
        // lethal hit would re-kill the freshly spawned player.
        if (it->spawnGeneration != 0 &&
            ctx.lastKnownSpawnGeneration != 0 &&
            it->spawnGeneration != ctx.lastKnownSpawnGeneration)
        {
            Debug::log(Debug::Category::Networking,
                "[NET VICTIM HEALTH DROP] stale life gen=%u current=%u killed=%d\n",
                it->spawnGeneration, ctx.lastKnownSpawnGeneration, (int)it->killed);
            it = ctx.pendingVictimHealth.erase(it);
            continue;
        }
        // Apply in the same frame the shot visual plays: the attacker's body
        // must have rendered past the shot's server tick (or the max-hold
        // wall-clock fallback must have elapsed) so the HP drop is never out
        // of order relative to the bullet/attacker. NPC damage (shooterId==0)
        // has no visual-timeline gate, so it applies immediately.
        const bool npcDamage = (it->shooterId == 0);
        const bool timelineReady =
            npcDamage ||
            (it->shooterId != 0 &&
             mpVisualTimelineReady(ctx, it->shooterId, it->eventServerTick,
                                   it->receivedMs));
        const bool maxHoldElapsed = now >= it->applyAtMs;
        if (!backlogFlush && !timelineReady && !maxHoldElapsed)
        {
            ++it;
            continue;
        }
        const int healthBefore = player.currentHp;
        if (it->killed)
            player.currentHp = 0;
        else
            player.currentHp = std::max(0, it->healthAfter);
        // Knockback applies in the exact same frame as the HP drop (both are
        // tied to the bullet visual via the same timeline gate).
        if (glm::length(it->knockback) > 0.001f)
            player.externalImpulse += it->knockback;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcCombat, StructuredLevel::Important,
            "npc.damage", "local_player", "victim_hp_apply",
            0u,
            nlohmann::json{
                {"victim", "local_player"},
                {"health_before", healthBefore},
                {"victim_hp", player.currentHp},
                {"health_after", it->healthAfter},
                {"max_health", player.maxHp},
                {"killed", it->killed},
                {"knockback", {it->knockback.x, it->knockback.y, it->knockback.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        Debug::log(Debug::Category::Networking,
            "[NET VICTIM HEALTH APPLY] hp=%d killed=%d timelineReady=%d\n",
            player.currentHp, (int)it->killed, (int)timelineReady);
        ++flushed;
        if (it->killed)
            killedByFlush = true;
        it = ctx.pendingVictimHealth.erase(it);
    }

    // Drain the non-local victim queues on the same pass. During a backlog
    // flush they are applied in full, so no NPC or remote player is left with
    // a pending health value after the signal.
    const int remoteApplied = mpDrainRemoteVictimHealth(ctx, backlogFlush);

    // The flush is the explicit "server disagreement" signal: queued damage was
    // applied in one step instead of one hit per shot visual. Surface it once
    // per draining pass so it cannot repeat for the same queued entries.
    if (backlogFlush && (flushed + remoteApplied) > 0)
    {
        const uint64_t effectiveAgeMs = std::max(oldestAgeMs, remoteOldestAgeMs);
        MimitaNet::spawnDamageQueueFlushEffect(
            player.pos, flushed + remoteApplied,
            static_cast<float>(effectiveAgeMs));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "client.damage.queue-flush", "local_player",
            "queued damage applied in one step", 0u,
            nlohmann::json{
                {"queued", flushed + remoteApplied},
                {"local_applied", flushed},
                {"remote_applied", remoteApplied},
                {"local_backlog", localBacklog},
                {"remote_backlog", remoteBacklog},
                {"oldest_age_ms", effectiveAgeMs},
                {"max_hold_ms", maxHoldMs},
                {"health_before", healthBeforeFlush},
                {"health_after", player.currentHp},
                {"killed", killedByFlush},
                {"tick", ctx.tick},
                {"position", {player.pos.x, player.pos.y, player.pos.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

} // namespace MimitaNet
