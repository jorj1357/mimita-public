// 2026-11-29
/* purpose
* Bounded presentation queue for server-confirmed health changes on non-local
* victims (remote players and NPC replicas).
* Mirrors the local-player pendingVictimHealth ordering: hold a confirmed HP
* change until the attacker's shot visual is ready, but never let the hold grow
* unbounded. When the bound trips the caller flushes every queue in one step so
* damage cannot arrive as a silent late burst.
* Does NOT change authoritative health, damage, death, or server timing.
* Applies only values the server already confirmed, once per queued entry.
* Rule: R-NET-SESSION-DAMAGE-01 (clear prior-session presentation entries).
*/

#include "network/schema/packet-combat.h"
#include "network/pending-victim-damage.h"

#include "network/multiplayer-context.h"
#include "config/networking-config.h"
#include "entities/player.h"

#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <vector>

namespace {

constexpr std::size_t kFlushDepth = 3;
constexpr uint64_t kFlushAgeMs = 120;
constexpr std::size_t kMaxQueuedEntries = 512;

struct PendingRemoteHealth
{
    int healthAfter = 0;
    bool killed = false;
    uint32_t spawnGeneration = 0;
    uint32_t attackerId = 0;
    uint32_t serverTick = 0;
    uint64_t receivedMs = 0;
    uint64_t applyAtMs = 0;
};

std::unordered_map<uint32_t, std::vector<PendingRemoteHealth>> gPending;
std::size_t gQueuedEntries = 0;

uint64_t steadyNowMs()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

bool actorBacklog(const std::vector<PendingRemoteHealth>& entries, uint64_t now)
{
    if (entries.size() >= kFlushDepth)
        return true;
    uint64_t oldest = 0;
    for (const PendingRemoteHealth& entry : entries)
    {
        if (entry.receivedMs != 0 &&
            (oldest == 0 || entry.receivedMs < oldest))
            oldest = entry.receivedMs;
    }
    return oldest != 0 && now >= oldest && now - oldest >= kFlushAgeMs;
}

} // namespace

namespace MimitaNet {

void mpQueueRemoteVictimHealth(MultiplayerContext& ctx,
                               const DamageConfirmedEventPacket& event,
                               const glm::vec3& knockback)
{
    (void)knockback; // remote replicas interpolate; no local impulse is applied
    if (event.targetPlayerId == 0 || event.targetPlayerId == ctx.localPlayerId)
        return;

    const auto npcIt = ctx.remoteNpcs.find(event.targetPlayerId);
    const auto playerIt = ctx.remotePlayers.find(event.targetPlayerId);
    if (npcIt == ctx.remoteNpcs.end() && playerIt == ctx.remotePlayers.end())
        return; // replica not present; the snapshot already carries the result

    const uint64_t now = steadyNowMs();
    const double maxHoldMs =
        NetworkingConfig::instance().data().eventTimeline.remoteEffectMaximumHoldMs;
    PendingRemoteHealth entry;
    entry.healthAfter = event.healthAfter;
    entry.killed = event.killed != 0;
    entry.spawnGeneration = event.targetSpawnGeneration;
    entry.attackerId = event.attackerPlayerId;
    entry.serverTick = static_cast<uint32_t>(event.header.tick);
    entry.receivedMs = now;
    entry.applyAtMs = now + static_cast<uint64_t>(std::max(16.0, maxHoldMs));

    auto& entries = gPending[event.targetPlayerId];
    entries.push_back(entry);
    ++gQueuedEntries;
}

bool mpRemoteDamageQueueBacklog(const MultiplayerContext& ctx)
{
    (void)ctx;
    if (gPending.empty())
        return false;
    const uint64_t now = steadyNowMs();
    if (gQueuedEntries > kMaxQueuedEntries)
        return true;
    for (const auto& kv : gPending)
    {
        if (actorBacklog(kv.second, now))
            return true;
    }
    return false;
}

uint64_t mpRemoteDamageQueueOldestAgeMs()
{
    if (gPending.empty())
        return 0;
    const uint64_t now = steadyNowMs();
    uint64_t oldest = 0;
    for (const auto& kv : gPending)
    {
        for (const PendingRemoteHealth& entry : kv.second)
        {
            if (entry.receivedMs != 0 &&
                (oldest == 0 || entry.receivedMs < oldest))
                oldest = entry.receivedMs;
        }
    }
    return oldest != 0 && now >= oldest ? now - oldest : 0;
}

std::size_t mpClearRemoteVictimHealth()
{
    const std::size_t discarded = gQueuedEntries;
    gPending.clear();
    gQueuedEntries = 0;
    return discarded;
}

int mpDrainRemoteVictimHealth(MultiplayerContext& ctx, bool flushAll)
{
    if (gPending.empty())
        return 0;
    const uint64_t now = steadyNowMs();
    int applied = 0;
    for (auto it = gPending.begin(); it != gPending.end(); )
    {
        auto npcIt = ctx.remoteNpcs.find(it->first);
        auto playerIt = ctx.remotePlayers.find(it->first);
        if (npcIt == ctx.remoteNpcs.end() && playerIt == ctx.remotePlayers.end())
        {
            gQueuedEntries -= std::min(gQueuedEntries, it->second.size());
            it = gPending.erase(it);
            continue;
        }
        Player& replica = npcIt != ctx.remoteNpcs.end()
            ? npcIt->second : playerIt->second;
        const bool applyAll = flushAll || actorBacklog(it->second, now);
        auto& entries = it->second;
        for (auto entryIt = entries.begin(); entryIt != entries.end(); )
        {
            // A queued change belongs to the life that produced it.
            if (entryIt->spawnGeneration != 0 &&
                replica.spawnGeneration != 0 &&
                entryIt->spawnGeneration != replica.spawnGeneration)
            {
                if (gQueuedEntries > 0) --gQueuedEntries;
                entryIt = entries.erase(entryIt);
                continue;
            }
            if (!applyAll && now < entryIt->applyAtMs)
            {
                ++entryIt;
                continue;
            }
            // Monotonic presentation: never raise health by applying an older
            // confirmed value after a newer snapshot already lowered it.
            if (entryIt->killed)
                replica.currentHp = 0;
            else if (entryIt->healthAfter <= replica.currentHp)
                replica.currentHp = std::max(0, entryIt->healthAfter);
            ++applied;
            if (gQueuedEntries > 0) --gQueuedEntries;
            entryIt = entries.erase(entryIt);
        }
        if (entries.empty())
            it = gPending.erase(it);
        else
            ++it;
    }
    return applied;
}

} // namespace MimitaNet
