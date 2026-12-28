// 07 21 2026, 16 45
/* purpose
* Implements Stage 3A client-trusting movement report validation.
* Applies shared movement vocabulary to server ownership, lifecycle, sequence, and bounds checks.
* Provides bounded diagnostic counters and reset bridges for authoritative server movement state.
* Does NOT send packets, poll sockets, render, play audio, or own transport decisions.
* Does NOT simulate full server-derived movement, rewind prediction, or input acknowledgements.
* Does NOT validate or trust damage, health, ammo, projectile hits, or weapon outcomes.
*/

#include "physics/collision-primitives.h"
#include "network/server-player.h"
#include "network/server-headless-world.h"
#include "physics/movement/movement-config-types.h"
#include "network/movement-validation.h"

#include "network/server.h"
#include "entities/player-avatar-animations.h"
#include "hot-reload/module-host.h"
#include "modules/api/network-policy-api.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace MimitaNet {
namespace {

constexpr float kTickSeconds = 1.0f / 60.0f;
constexpr float kFiniteVelocityLimit = 5000.0f;
constexpr float kMaximumFlightSpeed = 9999.0f;

bool hasFlag(uint32_t flags, MovementReportFlags flag)
{
    return (flags & static_cast<uint32_t>(flag)) != 0;
}

float horizontalLength(glm::vec3 v)
{
    return glm::length(glm::vec2(v.x, v.y));
}

bool componentMagnitudeAllowed(glm::vec3 v, float maxAbs)
{
    return std::abs(v.x) <= maxAbs &&
           std::abs(v.y) <= maxAbs &&
           std::abs(v.z) <= maxAbs;
}

float safeSizeScale(float sizeScale)
{
    if (!std::isfinite(sizeScale) || sizeScale <= 0.0f)
        return 1.0f;
    return std::clamp(sizeScale, 0.1f, 10.0f);
}

float clientElapsedSeconds(const ServerPlayer& player,
                           const ClientMovementReport& report,
                           const MovementValidationContext& context)
{
    if (player.movementValidation.lastAcceptedClientTick != 0 &&
        report.clientSimulationTick > player.movementValidation.lastAcceptedClientTick)
    {
        const uint64_t deltaTicks =
            report.clientSimulationTick -
            player.movementValidation.lastAcceptedClientTick;
        return std::clamp(static_cast<float>(deltaTicks) * kTickSeconds,
                          kTickSeconds,
                          0.5f);
    }

    if (player.lastAcceptedClientTransformMs != 0 && context.nowMs != 0 &&
        context.nowMs >= player.lastAcceptedClientTransformMs)
    {
        return std::clamp(
            static_cast<float>(context.nowMs - player.lastAcceptedClientTransformMs) /
                1000.0f,
            1.0f / 240.0f,
            0.5f);
    }

    return kTickSeconds;
}

bool tickTooOld(const ServerPlayer& player,
                const ClientMovementReport& report,
                const MovementValidationContext& context,
                const MovementValidationConfig& config)
{
    if (context.serverTick == 0 || report.clientSimulationTick == 0)
        return false;

    const uint64_t serverTick = context.serverTick;
    const uint64_t clientTick = report.clientSimulationTick;
    return serverTick > clientTick &&
           serverTick - clientTick > config.maximumReportAgeTicks;
}

bool tickTooFuture(const ClientMovementReport& report,
                   const MovementValidationContext& context,
                   const MovementValidationConfig& config)
{
    if (context.serverTick == 0 || report.clientSimulationTick == 0)
        return false;
    return report.clientSimulationTick > context.serverTick &&
           report.clientSimulationTick - context.serverTick >
               config.maximumFutureTickLead;
}

bool withinSanityLimit(glm::vec3 position, const MovementValidationConfig& config)
{
    const float limit = std::max(1.0f, config.sanityPositionLimit);
    return componentMagnitudeAllowed(position, limit);
}

} // namespace

// Exposed (declared in movement-validation.h) so the authoritative server can
// apply the same swept blocking-geometry rule to client-authoritative roots
// (ragdoll) that it already applies to movement reports.
bool rayTriangle(const glm::vec3& origin,
                 const glm::vec3& direction,
                 const CollisionTriangle& tri,
                 float maxDistance,
                 float& outDistance)
{
    glm::vec3 e1 = tri.b - tri.a;
    glm::vec3 e2 = tri.c - tri.a;
    glm::vec3 p = glm::cross(direction, e2);
    float det = glm::dot(e1, p);
    if (std::abs(det) < 0.000001f)
        return false;

    float inv = 1.0f / det;
    glm::vec3 t = origin - tri.a;
    float u = glm::dot(t, p) * inv;
    if (u < 0.0f || u > 1.0f)
        return false;
    glm::vec3 q = glm::cross(t, e1);
    float v = glm::dot(direction, q) * inv;
    if (v < 0.0f || u + v > 1.0f)
        return false;
    outDistance = glm::dot(e2, q) * inv;
    return outDistance >= 0.0f && outDistance <= maxDistance;
}

bool crossesBlockingGeometry(const HeadlessWorld* world,
                             glm::vec3 from,
                             glm::vec3 to,
                             float tolerance,
                             glm::vec3* outBlockingNormal,
                             float* outHitDistance,
                             bool includeHorizontalSurfaces)
{
    if (!world || world->triangles.empty())
        return false;

    const glm::vec3 delta = to - from;
    const float distance = glm::length(delta);
    if (distance <= 0.0001f)
        return false;

    const glm::vec3 direction = delta / distance;
    const float maxDistance = distance + tolerance;
    AABB queryBounds;
    queryBounds.min = glm::min(from, to);
    queryBounds.max = glm::max(from, to);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    const bool broadphaseWouldTruncate =
        world->collisionChunkSize > 0.001f &&
        (queryBounds.max.x - queryBounds.min.x > world->collisionChunkSize * 98.0f ||
         queryBounds.max.y - queryBounds.min.y > world->collisionChunkSize * 98.0f ||
         queryBounds.max.z - queryBounds.min.z > world->collisionChunkSize * 98.0f);
    if (broadphaseWouldTruncate)
    {
        // The chunk gatherer intentionally caps each axis at 100 cells. A
        // server validation sweep can be longer than that during high speed
        // movement, so fall back to a complete linear scan rather than silently
        // omitting geometry beyond the cap.
        candidates.reserve(world->triangles.size());
        for (int i = 0; i < static_cast<int>(world->triangles.size()); ++i)
            candidates.push_back(i);
    }
    else
        gatherHeadlessTrianglesForAABB(*world, queryBounds, tolerance, candidates);

    float nearestHit = maxDistance;
    glm::vec3 nearestNormal(0.0f);
    for (int triangleIndex : candidates)
    {
        if (triangleIndex < 0 || triangleIndex >= static_cast<int>(world->triangles.size()))
            continue;
        const CollisionTriangle& tri = world->triangles[triangleIndex];
        if (!includeHorizontalSurfaces && std::abs(tri.normal.z) > 0.85f)
            continue;
        float hitDistance = 0.0f;
        if (!rayTriangle(from, direction, tri, maxDistance, hitDistance) ||
            hitDistance >= nearestHit)
            continue;

        nearestHit = hitDistance;
        nearestNormal = glm::length(tri.normal) > 1e-5f
            ? glm::normalize(tri.normal) : -direction;
        if (glm::dot(nearestNormal, direction) > 0.0f)
            nearestNormal = -nearestNormal;
    }
    if (nearestHit >= maxDistance)
        return false;
    if (outBlockingNormal)
        *outBlockingNormal = nearestNormal;
    if (outHitDistance)
        *outHitDistance = nearestHit;
    return true;
}

namespace {

MovementValidationResult reject(MovementValidationReason reason)
{
    MovementValidationResult result;
    result.decision = MovementValidationDecision::Reject;
    result.reason = reason;
    return result;
}

MovementState stateFromAcceptedReport(const ServerPlayer& player,
                                      const ClientMovementReport& report,
                                      const MovementValidationConfig& config)
{
    MovementState state = player.movement;
    state.lifecycle = report.lifecycle;
    state.movementEnabled = true;
    state.position = report.position;
    state.baseVelocity = report.baseVelocity;
    state.externalImpulse = report.externalImpulse;
    state.lastInputMoveAxes = movementClampUnitOrZero(report.moveAxes);
    state.yaw = report.yaw;
    state.sizeScale = safeSizeScale(report.sizeScale);

    state.ground.onGround = hasFlag(report.movementFlags, MOVEMENT_REPORT_ON_GROUND);
    state.ground.stableOnGround =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_STABLE_ON_GROUND);
    state.ground.hasWorldContact =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_HAS_WORLD_CONTACT);
    state.ground.realWorldContactThisFrame =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_REAL_WORLD_CONTACT);
    if (state.ground.onGround || state.ground.stableOnGround)
        state.ground.groundNormal = glm::vec3(0.0f, 0.0f, 1.0f);

    state.jump.airJumpArmed =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_AIR_JUMP_ARMED);
    state.jump.airJumpLocked =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_AIR_JUMP_LOCKED);
    if (state.jump.airJumpArmed && !state.jump.airJumpLocked)
        state.jump.airJumpsLeft = config.maximumAirJumps;
    else if (!state.jump.airJumpArmed)
        state.jump.airJumpsLeft = 0;
    state.jump.jumpHeldPreviously =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_JUMP_HELD);

    state.dash.dashAvailable =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_DASH_AVAILABLE);
    state.dash.didDash = report.dashSerial != 0 &&
        report.dashSerial != player.lastPresentationDashSerial;
    state.dashMomentumProtection.active =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_DASH_PROTECTED);
    state.dashMomentumProtection.protectedMoveAxes =
        movementClampUnitOrZero(report.moveAxes);

    state.downDash.available =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_DOWN_DASH_AVAILABLE);
    state.downDash.didDownDash = report.downDashSerial != 0 &&
        report.downDashSerial != player.lastPresentationDownDashSerial;

    state.freeze.active =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_FREEZE_ACTIVE);
    state.freeze.available =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_FREEZE_AVAILABLE);
    state.freeze.heldPreviously =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_FREEZE_HELD);
    state.freeze.didFreeze = report.freezeSerial != 0 &&
        report.freezeSerial != player.lastPresentationFreezeSerial;

    state.groundReturn.available =
        hasFlag(report.movementFlags, MOVEMENT_REPORT_GROUND_RETURN_AVAILABLE);

    return state;
}

bool hasContactResetEvidence(const ClientMovementReport& report)
{
    return hasFlag(report.movementFlags, MOVEMENT_REPORT_ON_GROUND) ||
           hasFlag(report.movementFlags, MOVEMENT_REPORT_STABLE_ON_GROUND) ||
           hasFlag(report.movementFlags, MOVEMENT_REPORT_HAS_WORLD_CONTACT) ||
           hasFlag(report.movementFlags, MOVEMENT_REPORT_REAL_WORLD_CONTACT);
}

bool invalidAbilityTransition(const ServerPlayer& player,
                              const ClientMovementReport& report)
{
    const MovementState& previous = player.movement;
    const bool contactReset = hasContactResetEvidence(report);

    const bool freshDash = report.dashSerial != 0 &&
        report.dashSerial != player.lastPresentationDashSerial;
    if (freshDash && !previous.dash.dashAvailable && !contactReset)
        return true;

    const bool freshDownDash = report.downDashSerial != 0 &&
        report.downDashSerial != player.lastPresentationDownDashSerial;
    if (freshDownDash && !previous.downDash.available && !contactReset)
        return true;

    const bool freshFreeze = report.freezeSerial != 0 &&
        report.freezeSerial != player.lastPresentationFreezeSerial;
    if (freshFreeze && !previous.freeze.available && !contactReset)
        return true;

    if (hasFlag(report.movementFlags, MOVEMENT_REPORT_DASH_AVAILABLE) &&
        !previous.dash.dashAvailable &&
        !contactReset)
        return true;
    if (hasFlag(report.movementFlags, MOVEMENT_REPORT_DOWN_DASH_AVAILABLE) &&
        !previous.downDash.available &&
        !contactReset)
        return true;
    if (hasFlag(report.movementFlags, MOVEMENT_REPORT_FREEZE_AVAILABLE) &&
        !previous.freeze.available &&
        !contactReset)
        return true;
    if (hasFlag(report.movementFlags, MOVEMENT_REPORT_AIR_JUMP_ARMED) &&
        !previous.jump.airJumpArmed &&
        !contactReset)
        return true;

    return false;
}

} // namespace

MovementValidationConfig makeMovementValidationConfig(
    const MovementConfig& movementConfig)
{
    MovementValidationConfig config;
    config.maximumBaseHorizontalSpeed =
        std::max(180.0f, movementConfig.groundSpeed +
                            movementConfig.groundDashImpulse +
                            movementConfig.maximumExternalImpulseSpeed +
                            movementConfig.bunnyHopSpeedCap);
    config.maximumBaseUpwardSpeed =
        std::max(180.0f, movementConfig.jumpVerticalSpeed + 120.0f);
    config.maximumBaseDownwardSpeed =
        std::max(450.0f, movementConfig.maximumFallSpeed + 50.0f);
    config.maximumExternalHorizontalImpulse =
        std::max(260.0f, movementConfig.maximumExternalImpulseSpeed + 140.0f);
    config.maximumExternalVerticalImpulse =
        std::max(260.0f, movementConfig.maximumExternalImpulseSpeed + 140.0f);
    config.dashDisplacementAllowance =
        std::max(12.0f, movementConfig.groundDashImpulse * 0.12f);
    config.downDashDisplacementAllowance =
        std::max(18.0f, std::abs(movementConfig.downDashVerticalSpeed) * 0.18f);
    config.maximumAirJumps = movementConfig.maximumAirJumps;
    return config;
}

bool movementReportSequenceIsNewer(uint32_t incoming, uint32_t previous)
{
    if (incoming == previous)
        return false;
    return static_cast<int32_t>(incoming - previous) > 0;
}

MovementCorrectionClass classifyMovementCorrection(
    float errorDistance,
    const MovementValidationConfig& config)
{
    if (!std::isfinite(errorDistance) || errorDistance <= 0.0f)
        return MovementCorrectionClass::None;

    mimita_network_policy::MovementCorrectionPolicyV1 request{};
    request.version = mimita_network_policy::ABI_VERSION;
    request.structSize = sizeof(request);
    request.errorDistance = errorDistance;
    request.smallCorrectionDistance = config.smallCorrectionDistance;
    request.mediumCorrectionDistance = config.mediumCorrectionDistance;
    request.majorCorrectionDistance = config.majorCorrectionDistance;
    if (ModuleHost::instance().networkMovementCorrection(&request)) {
        switch (request.outClass) {
            case 1: return MovementCorrectionClass::Small;
            case 2: return MovementCorrectionClass::Medium;
            case 3: return MovementCorrectionClass::Major;
            default: return MovementCorrectionClass::None;
        }
    }

    // No active network-policy generation: keep the last validated thresholds
    // host-side rather than changing correction behavior during a failed load.
    if (errorDistance <= config.smallCorrectionDistance)
        return MovementCorrectionClass::Small;
    if (errorDistance < config.majorCorrectionDistance)
        return MovementCorrectionClass::Medium;
    return MovementCorrectionClass::Major;
}

const char* movementValidationDecisionName(MovementValidationDecision decision)
{
    switch (decision)
    {
    case MovementValidationDecision::Accept: return "accept";
    case MovementValidationDecision::Correct: return "correct";
    case MovementValidationDecision::Reject: return "reject";
    default: return "unknown";
    }
}

const char* movementValidationReasonName(MovementValidationReason reason)
{
    switch (reason)
    {
    case MovementValidationReason::None: return "none";
    case MovementValidationReason::UnknownPlayer: return "unknown-player";
    case MovementValidationReason::WrongOwner: return "wrong-owner";
    case MovementValidationReason::InactiveConnection: return "inactive-connection";
    case MovementValidationReason::NotSpawned: return "not-spawned";
    case MovementValidationReason::NotActive: return "not-active";
    case MovementValidationReason::Dead: return "dead";
    case MovementValidationReason::MovementDisabled: return "movement-disabled";
    case MovementValidationReason::SpawnGenerationMismatch: return "spawn-generation";
    case MovementValidationReason::TransformEpochMismatch: return "transform-epoch";
    case MovementValidationReason::DuplicateSequence: return "duplicate-sequence";
    case MovementValidationReason::OldSequence: return "old-sequence";
    case MovementValidationReason::StaleClientTick: return "stale-client-tick";
    case MovementValidationReason::FutureClientTick: return "future-client-tick";
    case MovementValidationReason::NonFinite: return "non-finite";
    case MovementValidationReason::MalformedState: return "malformed-state";
    case MovementValidationReason::ImpossibleDisplacement: return "impossible-displacement";
    case MovementValidationReason::ImpossibleVelocity: return "impossible-velocity";
    case MovementValidationReason::SanityLimit: return "sanity-limit";
    case MovementValidationReason::BlockingGeometry: return "blocking-geometry";
    case MovementValidationReason::AbilityTransition: return "ability-transition";
    case MovementValidationReason::AwaitingAuthoritativeTransformAck:
        return "awaiting-authoritative-transform-ack";
    case MovementValidationReason::TooFarFromAuthoritative:
        return "too-far-from-authoritative";
    default: return "unknown";
    }
}

const char* movementCorrectionClassName(MovementCorrectionClass correctionClass)
{
    switch (correctionClass)
    {
    case MovementCorrectionClass::None: return "none";
    case MovementCorrectionClass::Small: return "small";
    case MovementCorrectionClass::Medium: return "medium";
    case MovementCorrectionClass::Major: return "major";
    default: return "unknown";
    }
}

bool movementSnapshotLifecycleFresh(uint32_t incomingSpawnGeneration,
                                    uint32_t incomingTransformEpoch,
                                    uint32_t lastSpawnGeneration,
                                    uint32_t lastTransformEpoch)
{
    if (incomingSpawnGeneration != 0 && lastSpawnGeneration != 0)
    {
        if (incomingSpawnGeneration < lastSpawnGeneration)
            return false;
        if (incomingSpawnGeneration > lastSpawnGeneration)
            return true;
    }

    if (incomingTransformEpoch != 0 && lastTransformEpoch != 0)
    {
        if (incomingTransformEpoch < lastTransformEpoch)
            return false;
        if (incomingTransformEpoch > lastTransformEpoch)
            return true;
    }

    return true;
}

bool movementSnapshotIsFresh(uint32_t incomingServerTick,
                             uint32_t incomingSpawnGeneration,
                             uint32_t incomingTransformEpoch,
                             uint32_t lastServerTick,
                             uint32_t lastSpawnGeneration,
                             uint32_t lastTransformEpoch)
{
    if (!movementSnapshotLifecycleFresh(incomingSpawnGeneration,
                                        incomingTransformEpoch,
                                        lastSpawnGeneration,
                                        lastTransformEpoch))
        return false;

    if (incomingServerTick <= lastServerTick)
        return false;
    return true;
}

MovementValidationResult validateClientMovementReport(
    const ServerPlayer& player,
    const ClientMovementReport& report,
    const MovementValidationContext& context,
    const MovementValidationConfig& config)
{
    if (!context.playerExists)
        return reject(MovementValidationReason::UnknownPlayer);
    if (!context.connectionActive)
        return reject(MovementValidationReason::InactiveConnection);
    if (!context.connectionOwnsPlayer)
        return reject(MovementValidationReason::WrongOwner);
    if (!player.spawned)
        return reject(MovementValidationReason::NotSpawned);
    const bool reportIsCurrentLife =
        report.lifecycle.spawnGeneration == player.spawnGeneration &&
        report.lifecycle.transformEpoch == player.transformEpoch;
    if (player.spawnState != ServerPlayer::Active)
    {
        // Implicit lifecycle resume: a client report carrying the player's
        // CURRENT spawn generation + transform epoch proves the client already
        // received the authoritative spawn sync, so it must never stay wedged
        // frozen at the spawn point waiting for a SpawnAck that packet loss,
        // jitter, or reorder can delay indefinitely. The generation + epoch
        // checks below still reject every stale-life report, so this cannot
        // resurrect an old life's movement.
        if (!reportIsCurrentLife)
            return reject(MovementValidationReason::NotActive);
    }
    if (player.dead)
        return reject(MovementValidationReason::Dead);
    if (!player.movement.movementEnabled)
    {
        // movementEnabled is only false because spawnState is still
        // AwaitingSpawnAck; a current-life report IS the proof of life, so let
        // it through (stateFromAcceptedReport re-enables movement on accept).
        // Otherwise a respawned player would be frozen at the spawn point on
        // the server until the one-shot SpawnAck round-trips.
        if (!reportIsCurrentLife)
            return reject(MovementValidationReason::MovementDisabled);
    }
    if (report.lifecycle.spawnGeneration != player.spawnGeneration)
        return reject(MovementValidationReason::SpawnGenerationMismatch);
    if (report.lifecycle.transformEpoch != player.transformEpoch)
        return reject(MovementValidationReason::TransformEpochMismatch);
    if (player.hasMovementSequence)
    {
        if (report.movementSequence == player.lastMovementSequence)
            return reject(MovementValidationReason::DuplicateSequence);
        if (!movementReportSequenceIsNewer(report.movementSequence,
                                           player.lastMovementSequence))
            return reject(MovementValidationReason::OldSequence);
    }
    if (player.movementValidation.lastAcceptedClientTick != 0 &&
        report.clientSimulationTick <= player.movementValidation.lastAcceptedClientTick)
    {
        return reject(MovementValidationReason::StaleClientTick);
    }

    // Client-authoritative physical body: a force-driven "roll" avatar is
    // simulated by its owning client (the same rule runs server-side as a
    // fallback). After the ownership/lifecycle/sequence checks above, accept the
    // client's reported transform so the rolling body stays responsive. This
    // mirrors the ragdoll root-authoritative path.
    {
        const AvatarRig* rig =
            AvatarAnimationRegistry::instance().getRig(player.avatarName);
        if (rig && rig->movement.mode == "roll" &&
            movementIsFinite(report.position) &&
            movementIsFinite(report.baseVelocity)) {
            MovementValidationResult accepted;
            accepted.decision = MovementValidationDecision::Accept;
            accepted.reason = MovementValidationReason::None;
            accepted.acceptedState = stateFromAcceptedReport(player, report, config);
            accepted.clearsAuthoritativeTransformAck = true;
            return accepted;
        }
    }

    MovementValidationResult result;
    result.acceptedState = stateFromAcceptedReport(player, report, config);

    const bool finiteState =
        movementIsFinite(report.moveAxes) &&
        movementIsFinite(report.horizontalCameraForward) &&
        movementIsFinite(report.position) &&
        movementIsFinite(report.baseVelocity) &&
        movementIsFinite(report.externalImpulse) &&
        movementIsFinite(report.yaw) &&
        movementIsFinite(report.lookPitch) &&
        movementIsFinite(report.sizeScale) &&
        movementIsFinite(result.acceptedState);
    if (!finiteState)
        return reject(MovementValidationReason::NonFinite);
    const float maximumBaseVelocity = player.flyEnabled
        ? kMaximumFlightSpeed : kFiniteVelocityLimit;
    if (!withinSanityLimit(report.position, config) ||
        !componentMagnitudeAllowed(report.baseVelocity, maximumBaseVelocity) ||
        !componentMagnitudeAllowed(report.externalImpulse, kFiniteVelocityLimit) ||
        report.sizeScale <= 0.0f)
    {
        return reject(!withinSanityLimit(report.position, config)
            ? MovementValidationReason::SanityLimit
            : MovementValidationReason::MalformedState);
    }

    // if (player.awaitingAuthoritativeTransformAck)
    // {
    //     const float distanceFromAuthoritative =
    //         glm::length(report.position - player.authoritativeTransformPosition);
    //     if (report.lifecycle.transformEpoch != player.authoritativeTransformEpoch)
    //         return reject(MovementValidationReason::TransformEpochMismatch);
    //     if (distanceFromAuthoritative > config.authoritativeAckDistance)
    //     {
    //         MovementValidationResult ackReject =
    //             reject(MovementValidationReason::TooFarFromAuthoritative);
    //         ackReject.metrics.positionError = distanceFromAuthoritative;
    //         return ackReject;
    //     }
    //     result.clearsAuthoritativeTransformAck = true;
    // }

    // 7 22 2026 1209 testing so we can actual move 
    // 7 22 2026 1215 it didnt work 
    if (player.awaitingAuthoritativeTransformAck)
    {
        // The epoch is the acknowledgement.
        //
        // Do not require the client to remain within a tiny radius after applying
        // the transform. The locally predicted player may legitimately move before
        // the first matching-epoch report reaches the server.
        if (report.lifecycle.transformEpoch != player.authoritativeTransformEpoch)
            return reject(MovementValidationReason::TransformEpochMismatch);

        // The first matching-epoch report is a teleport acknowledgement, not
        // a movement trajectory. The client can still contain one predicted
        // frame when the new epoch arrives, so keep the server at the exact
        // authoritative target and clear motion for this handoff.
        result.acceptedState.position = player.authoritativeTransformPosition;
        result.acceptedState.baseVelocity = glm::vec3(0.0f);
        result.acceptedState.externalImpulse = glm::vec3(0.0f);
        result.clearsAuthoritativeTransformAck = true;
    }

    // ── Active human players use validated client-transform authority ──
    // Skip per‑packet speed, displacement, and ability‑transition checks.
    // The client owns its movement integration and world collision.
    // The server retains only structural, lifecycle, sequence, finite‑value,
    // and catastrophic‑bound validation.

    const glm::vec3 previousPosition = player.hasAcceptedClientTransform
        ? player.lastAcceptedClientPosition
        : player.pos;

    // ── Post-blackout drift correction ────────────────────────────────
    // A client that skipped many simulation ticks (inputs/snapshots lost during
    // a blackout or reconnect) can have locally predicted its way far from the
    // server's authoritative simulation. Blindly accepting the drifted position
    // makes the wrong spot stick for BOTH clients until a death forces an epoch
    // snap. Correct it back to the server's position so the two re-converge as
    // soon as traffic resumes (the client snaps back via its post-gap resync).
    // Normal latency leads the accepted tick by ~ping worth of ticks (well below
    // postGapCorrectionMinTicks), so healthy play is untouched.
    const uint64_t clientGapTicks =
        (player.movementValidation.lastAcceptedClientTick != 0 &&
         report.clientSimulationTick > player.movementValidation.lastAcceptedClientTick)
            ? report.clientSimulationTick - player.movementValidation.lastAcceptedClientTick
            : 0u;
    if (clientGapTicks > config.postGapCorrectionMinTicks)
    {
        const float drift = glm::length(report.position - player.pos);
        if (drift > config.postGapCorrectionDistance)
        {
            mimita_network_policy::MovementValidationPolicyV1 policy{};
            policy.version = mimita_network_policy::ABI_VERSION;
            policy.structSize = sizeof(policy);
            policy.reasonCode = 22u;
            policy.clientGapTicks = static_cast<uint32_t>(
                std::min<uint64_t>(clientGapTicks, 0xffffffffu));
            policy.flyEnabled = player.flyEnabled ? 1u : 0u;
            policy.belowVoid = (context.world &&
                report.position.z < context.world->boundsMin.z) ? 1u : 0u;
            policy.positionError = drift;
            policy.postGapCorrectionDistance = config.postGapCorrectionDistance;
            const bool policyApplied =
                ModuleHost::instance().networkMovementValidationPolicy(&policy);
            if (!policyApplied || policy.outAllowCorrection) {
                result.decision = MovementValidationDecision::Correct;
                result.reason = MovementValidationReason::TooFarFromAuthoritative;
                result.acceptedState.position = player.pos;
                result.acceptedState.baseVelocity = glm::vec3(0.0f);
                result.acceptedState.externalImpulse = glm::vec3(0.0f);
                result.metrics.positionError = drift;
                return result;
            }
        }
    }

    glm::vec3 blockingNormal(0.0f);
    if (crossesBlockingGeometry(context.world,
                                previousPosition,
                                report.position,
                                config.wallSweepTolerance,
                                &blockingNormal,
                                nullptr,
                                player.flyEnabled))
    {
        // Skip the correction when the player is falling into the void below
        // the map. Void death handles the fall; snapping back up would
        // rubberband the player above the kill threshold forever.
        const bool belowVoid =
            context.world && report.position.z < context.world->boundsMin.z;
        mimita_network_policy::MovementValidationPolicyV1 policy{};
        policy.version = mimita_network_policy::ABI_VERSION;
        policy.structSize = sizeof(policy);
        policy.reasonCode = 19u;
        policy.clientGapTicks = static_cast<uint32_t>(
            std::min<uint64_t>(clientGapTicks, 0xffffffffu));
        policy.clientTick = static_cast<uint32_t>(
            std::min<uint64_t>(report.clientSimulationTick, 0xffffffffu));
        policy.flyEnabled = player.flyEnabled ? 1u : 0u;
        policy.belowVoid = belowVoid ? 1u : 0u;
        policy.positionError = glm::length(report.position - previousPosition);
        policy.postGapCorrectionDistance = config.postGapCorrectionDistance;
        const bool policyApplied =
            ModuleHost::instance().networkMovementValidationPolicy(&policy);
        if ((policyApplied && !policy.outAllowCorrection) ||
            (!player.flyEnabled && belowVoid))
        {
            // The module (or void handling) suppressed the correction.
        }
        else
        {
            result.decision = MovementValidationDecision::Correct;
            result.reason = MovementValidationReason::BlockingGeometry;
            result.acceptedState.position = previousPosition;
            const auto removeIntoWall = [&](glm::vec3 velocity) {
                const float intoWall = glm::dot(velocity, blockingNormal);
                if (intoWall < 0.0f)
                    velocity -= blockingNormal * intoWall;
                return velocity;
            };
            result.acceptedState.baseVelocity =
                removeIntoWall(result.acceptedState.baseVelocity);
            result.acceptedState.externalImpulse =
                removeIntoWall(result.acceptedState.externalImpulse);
            result.metrics.positionError = glm::length(report.position - previousPosition);
            return result;
        }
    }

    result.decision = MovementValidationDecision::Accept;
    result.reason = MovementValidationReason::None;
    return result;
}

void applyMovementValidationCounters(MovementValidationCounters& counters,
                                     const MovementValidationResult& result,
                                     const ClientMovementReport& report)
{
    counters.lastReason = result.reason;
    counters.maximumPositionError = std::max(
        counters.maximumPositionError, result.metrics.positionError);
    counters.maximumVelocityError = std::max(
        counters.maximumVelocityError, result.metrics.velocityError);

    if (result.decision == MovementValidationDecision::Accept)
        ++counters.acceptedReports;
    else if (result.decision == MovementValidationDecision::Correct)
        ++counters.correctedReports;
    else
        ++counters.rejectedReports;

    if (result.reason == MovementValidationReason::DuplicateSequence ||
        result.reason == MovementValidationReason::OldSequence)
        ++counters.duplicateReports;
    if (result.reason == MovementValidationReason::SpawnGenerationMismatch)
        ++counters.oldLifeReports;
    if (result.reason == MovementValidationReason::TransformEpochMismatch)
        ++counters.wrongEpochReports;
    if (result.reason == MovementValidationReason::NonFinite ||
        result.reason == MovementValidationReason::MalformedState)
        ++counters.nonFiniteReports;
    if (result.reason == MovementValidationReason::SanityLimit)
        ++counters.sanityLimitCorrections;
    if (result.reason == MovementValidationReason::BlockingGeometry)
        ++counters.wallCorrections;

    if (result.decision != MovementValidationDecision::Reject)
    {
        counters.lastAcceptedSequence = report.movementSequence;
        counters.lastAcceptedClientTick = report.clientSimulationTick;
    }
}

void resetServerMovementForAuthoritativeLifecycle(
    ServerPlayer& player,
    const MovementConfig& movementConfig)
{
    MovementState state;
    state.lifecycle = MovementLifecycleIdentity{
        player.spawnGeneration,
        static_cast<uint32_t>(player.transformEpoch)};
    state.movementEnabled =
        !player.dead && player.spawnState == ServerPlayer::Active;
    state.position = player.pos;
    state.baseVelocity = player.vel;
    state.externalImpulse = glm::vec3(0.0f);
    state.lastInputMoveAxes = movementClampUnitOrZero(player.input.wish);
    state.yaw = player.yaw;
    state.sizeScale = safeSizeScale(player.sizeScale);
    state.ground.onGround = player.onGround;
    state.ground.stableOnGround = player.onGround;
    state.ground.hasWorldContact = player.onGround;
    state.jump.airJumpsLeft = movementConfig.maximumAirJumps;
    state.jump.airJumpArmed = true;
    state.jump.airJumpLocked = false;
    state.dash.dashAvailable = true;
    state.dash.frictionOverride = 1.0f;
    state.downDash.available = true;
    state.freeze.available = true;
    state.groundReturn.available = true;
    state.downDash = MovementDownDashState{};
    state.freeze = MovementFreezeState{};
    state.groundReturn = MovementGroundReturnState{};
    state.dashMomentumProtection = MovementDashMomentumProtectionState{};
    state.jump.airJumpsLeft = movementConfig.maximumAirJumps;
    state.jump.airJumpArmed = true;
    state.dash.dashAvailable = true;
    state.downDash.available = true;
    state.freeze.available = true;
    state.groundReturn.available = true;
    state.contactHistory.resetForLifecycle(state.lifecycle);

    player.movement = state;
    player.hasMovementSequence = false;
    player.lastMovementSequence = 0;
    player.hasAcceptedClientTransform = false;
    player.movementValidation.lastAcceptedSequence = 0;
    player.movementValidation.lastAcceptedClientTick = 0;
    // Reset input command buffer (spec: no stale inputs across lives)
    player.lastInputCommandSequence = 0;
    player.lastProcessedInputCommandSequence = 0;
    for (auto& entry : player.inputCommandBuffer)
        entry.valid = false;
}

void recordServerMovementExternalImpulse(ServerPlayer& player,
                                         const glm::vec3& impulse)
{
    if (!movementIsFinite(impulse))
        return;
    player.movement.lifecycle = MovementLifecycleIdentity{
        player.spawnGeneration,
        static_cast<uint32_t>(player.transformEpoch)};
    player.movement.position = player.pos;
    if (!movementIsFinite(player.movement.externalImpulse))
        player.movement.externalImpulse = glm::vec3(0.0f);
    player.movement.externalImpulse += impulse;
    player.movement.baseVelocity = player.vel - player.movement.externalImpulse;
    player.movement.movementEnabled =
        !player.dead && player.spawnState == ServerPlayer::Active;
    player.movement.yaw = player.yaw;
    player.movement.sizeScale = safeSizeScale(player.sizeScale);
}

} // namespace MimitaNet
