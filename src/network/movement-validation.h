// 07 21 2026, 16 45
/* purpose
* Declares Stage 3A client movement report validation data and helpers.
* Keeps movement report authority separate from packet transport and simulation ownership.
* Exposes bounded diagnostics, ordering, lifecycle, and correction classification APIs.
* Does NOT send packets, poll sockets, render, play audio, or mutate clients.
* Does NOT implement server-derived movement replay, input acknowledgements, or rewind.
* Does NOT trust damage, health, ammo, score, projectile hits, or weapon outcomes.
*/

#pragma once

#include "network/movement-validation-types.h"
#include "network/server-player.h"
#include "physics/movement/movement-types.h"

namespace MimitaNet {

struct MovementValidationResult
{
    MovementValidationDecision decision = MovementValidationDecision::Reject;
    MovementValidationReason reason = MovementValidationReason::None;
    MovementState acceptedState;
    MovementValidationMetrics metrics;
    bool clearsAuthoritativeTransformAck = false;
};

MovementValidationResult validateClientMovementReport(
    const ServerPlayer& player,
    const ClientMovementReport& report,
    const MovementValidationContext& context,
    const MovementValidationConfig& config);

void applyMovementValidationCounters(MovementValidationCounters& counters,
                                     const MovementValidationResult& result,
                                     const ClientMovementReport& report);

} // namespace MimitaNet
