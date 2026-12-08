#pragma once

#include <cstdint>
#include <cstddef>

#include <glm/glm.hpp>

struct MultiplayerContext;
struct DamageConfirmedEventPacket;

namespace MimitaNet {

// Queue a server-confirmed health change for a non-local victim (remote player
// or NPC replica) so its health follows the attacker's shot visual. The queue
// is bounded: if it grows too far behind, mpDrainRemoteVictimHealth applies the
// whole backlog in one step instead of waiting.
void mpQueueRemoteVictimHealth(MultiplayerContext& ctx,
                               const DamageConfirmedEventPacket& event,
                               const glm::vec3& knockback);

// True when any remote victim queue has reached the flush bound (depth, age, or
// total-entry cap). The caller then flushes every queue in one step.
bool mpRemoteDamageQueueBacklog(const MultiplayerContext& ctx);

// Oldest queued remote entry age in milliseconds, 0 when nothing is queued.
uint64_t mpRemoteDamageQueueOldestAgeMs();

// Discard presentation-only confirmed damage retained from a session that is
// being torn down. Returns the number of entries removed.
std::size_t mpClearRemoteVictimHealth();

// Applies queued remote victim health. When flushAll is true every queued entry
// is applied now; otherwise only entries whose hold has elapsed. Returns the
// number of entries applied.
int mpDrainRemoteVictimHealth(MultiplayerContext& ctx, bool flushAll);

} // namespace MimitaNet
