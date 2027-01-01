// 2026-09-30
/* purpose
* Implement server-side replication of destructible PhysicalEntity objects.
* Edges against the authoritative entity list become reliable gameplay events
  * (spawn / cut / despawn); transforms go out as a small unreliable per-tick
* state broadcast. No triangle data is ever sent: clients rebuild the same
* canonical base (box half extents or a GLB path) and apply the same ordered
* cut events, so destruction stays deterministic and cheap.
* Does NOT own the authoritative simulation; PhysicalEntitySystem still does.
*/

#include "network/schema/packet-physical.h"
#include "network/server-player.h"
#include "network/server-listen-state.h"
#include "network/schema/packet-ids.h"
#include "network/server.h"

#include <cstdio>
#include <cstring>
#include <vector>
#include <unordered_set>

#include <glm/glm.hpp>

#include "luau/luau-script-host.h"
#include "luau/luau-session-state.h"

#include "physics/physical-entity.h"

namespace MimitaNet {
namespace {

bool entityIsReplicable(const PhysicalEntity& e)
{
    return !e.serverDriven && (e.destructible.enabled || e.replicate) &&
           e.networkId != 0;
}

void copyPath(char* out, size_t capacity, const std::string& value)
{
    if (capacity == 0)
        return;
    std::memset(out, 0, capacity);
    std::strncpy(out, value.c_str(), capacity - 1);
}

void fillSpawnPacket(const PhysicalEntity& e,
                     PhysicalEntitySpawnEventPacket& pkt, uint32_t tick)
{
    pkt.header.type = PACKET_PHYSICAL_ENTITY_SPAWN;
    pkt.header.tick = tick;
    pkt.networkId = e.networkId;
    pkt.motion = (uint8_t)e.motion;
    pkt.reserved = (e.renderModel ? 1u : 0u) | (e.collisionBox ? 2u : 0u) |
                   (e.persistenceId == "arena-ball" ? 4u : 0u) |
                   (e.collidesWithActors ? 0u : 8u);
    pkt.materialId = e.destructible.materialId != 0 ? e.destructible.materialId
                                                    : e.materialId;
    pkt.halfExtents[0] = e.halfExtents.x;
    pkt.halfExtents[1] = e.halfExtents.y;
    pkt.halfExtents[2] = e.halfExtents.z;

    const glm::vec3 position(e.transform[3]);
    pkt.position[0] = position.x;
    pkt.position[1] = position.y;
    pkt.position[2] = position.z;
    pkt.orientation[0] = e.orientation.w;
    pkt.orientation[1] = e.orientation.x;
    pkt.orientation[2] = e.orientation.y;
    pkt.orientation[3] = e.orientation.z;
    pkt.velocity[0] = e.velocity.x;
    pkt.velocity[1] = e.velocity.y;
    pkt.velocity[2] = e.velocity.z;
    pkt.angularVelocity[0] = e.angularVelocity.x;
    pkt.angularVelocity[1] = e.angularVelocity.y;
    pkt.angularVelocity[2] = e.angularVelocity.z;
    pkt.density = e.density;

    // "generated:" marks a procedural base; anything else is an authored GLB.
    const bool authoredDescriptor =
        e.modelPath.rfind("authored-block:", 0) == 0;
    const bool isGlb = !e.modelPath.empty() &&
                       e.modelPath.rfind("generated:", 0) != 0;
    if (e.shape == PhysicalEntityShape::Sphere)
        pkt.sourceKind = PHYSICAL_ENTITY_SOURCE_SPHERE;
    else if (authoredDescriptor && e.modelPath.find("|s=box|") != std::string::npos)
        pkt.sourceKind = PHYSICAL_ENTITY_SOURCE_BOX;
    else
        pkt.sourceKind = isGlb ? PHYSICAL_ENTITY_SOURCE_GLB
                               : PHYSICAL_ENTITY_SOURCE_BOX;
    if (isGlb || authoredDescriptor)
        copyPath(pkt.modelPath, sizeof(pkt.modelPath), e.modelPath);
    copyPath(pkt.texturePath, sizeof(pkt.texturePath), e.texturePath);
}

void fillCutPacket(const PhysicalEntity& e, const MimitaImpact::DestructionCut& cut,
                   PhysicalEntityCutEventPacket& pkt, uint32_t tick)
{
    pkt.header.type = PACKET_ENTITY_CUT_EVENT;
    pkt.header.tick = tick;
    pkt.networkId = e.networkId;
    pkt.cutId = (uint32_t)cut.cutId;
    pkt.sourceEntityId = cut.sourceEntityId;
    pkt.predictionKey = cut.predictionKey;
    pkt.cutterType = (uint8_t)cut.cutter.type;
    pkt.materialId = cut.materialId;
    pkt.localCenter[0] = cut.cutter.localCenter.x;
    pkt.localCenter[1] = cut.cutter.localCenter.y;
    pkt.localCenter[2] = cut.cutter.localCenter.z;
    pkt.localDirection[0] = cut.cutter.localDirection.x;
    pkt.localDirection[1] = cut.cutter.localDirection.y;
    pkt.localDirection[2] = cut.cutter.localDirection.z;
    pkt.radius = cut.cutter.radius;
    pkt.length = cut.cutter.length;
    pkt.damage = cut.damage;
    pkt.energy = cut.energy;
}

} // namespace

void serverReplicatePhysicalEntities(SOCKET sock,
                                     std::unordered_map<uint32_t, ServerPlayer>& players,
                                     uint32_t tick, uint64_t& totalPacketsOut,
                                     PhysicalEntityReplicationState& state)
{
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();

    std::vector<const PhysicalEntity*> replicable;
    std::unordered_set<uint32_t> liveNetworkIds;
    bool hasArenaBall = false;
    for (const PhysicalEntity& e : system.entities())
    {
        if (entityIsReplicable(e))
        {
            replicable.push_back(&e);
            liveNetworkIds.insert(e.networkId);
            if (e.persistenceId == "arena-ball")
                hasArenaBall = true;
        }
    }

    uint32_t spawnCount = 0;
    uint32_t cutCount = 0;
    const uint32_t session = serverReliableEventSessionId();
    for (auto& kv : players)
    {
        ServerPlayer& player = kv.second;
        if (!player.spawned)
            continue;
        auto& known = state.playerKnownCuts[player.id];
        for (const PhysicalEntity* e : replicable)
        {
            const bool visible = LuauSession::serverPartVisibleToPlayer(
                player.id, e->networkId);
            auto it = known.find(e->networkId);
            if (!visible)
            {
                if (it != known.end())
                {
                    PhysicalEntityDespawnEventPacket despawn{};
                    despawn.header.type = PACKET_PHYSICAL_ENTITY_DESPAWN;
                    despawn.header.tick = tick;
                    despawn.networkId = e->networkId;
                    const uint32_t eventId = nextReliableGameplayEventId();
                    queueReliableGameplayEventToPlayer(
                        sock, player, &despawn, sizeof(despawn), eventId,
                        session, totalPacketsOut);
                    known.erase(it);
                }
                continue;
            }
            if (it == known.end())
            {
                PhysicalEntitySpawnEventPacket spawn{};
                fillSpawnPacket(*e, spawn, tick);
                const uint32_t eventId = nextReliableGameplayEventId();
                queueReliableGameplayEventToPlayer(sock, player, &spawn,
                                                   sizeof(spawn), eventId,
                                                   session, totalPacketsOut);
                it = known.emplace(e->networkId, 0u).first;
                ++spawnCount;
            }
            uint32_t& alreadySent = it->second;
            while (alreadySent < e->destructible.cuts.size())
            {
                PhysicalEntityCutEventPacket cut{};
                fillCutPacket(*e, e->destructible.cuts[alreadySent], cut, tick);
                const uint32_t eventId = nextReliableGameplayEventId();
                queueReliableGameplayEventToPlayer(sock, player, &cut,
                                                   sizeof(cut), eventId,
                                                   session, totalPacketsOut);
                ++alreadySent;
                ++cutCount;
            }
        }

        // Despawn anything this player knows about that no longer replicates
        // or is filtered out by the session visibility scope.
        for (auto it = known.begin(); it != known.end(); )
        {
            if (liveNetworkIds.count(it->first) != 0 &&
                LuauSession::serverPartVisibleToPlayer(player.id, it->first))
            {
                ++it;
                continue;
            }
            PhysicalEntityDespawnEventPacket despawn{};
            despawn.header.type = PACKET_PHYSICAL_ENTITY_DESPAWN;
            despawn.header.tick = tick;
            despawn.networkId = it->first;
            const uint32_t eventId = nextReliableGameplayEventId();
            queueReliableGameplayEventToPlayer(sock, player, &despawn,
                                               sizeof(despawn), eventId,
                                               session, totalPacketsOut);
            it = known.erase(it);
        }
    }

    // Drop knowledge for players that disconnected or are no longer spawned.
    for (auto it = state.playerKnownCuts.begin();
         it != state.playerKnownCuts.end(); )
    {
        auto pit = players.find(it->first);
        if (pit == players.end() || !pit->second.spawned)
            it = state.playerKnownCuts.erase(it);
        else
            ++it;
    }

    // Presentation-only hold state for the gravity gun. Sent at 5 Hz so the
    // client can draw the beam/hum without a continuous per-frame stream.
    if ((tick % 12u) == 0u)
    {
        const std::vector<LuauScriptHost::HoldSnapshot> holds =
            LuauScriptHost::activeHolds();
        if (!holds.empty())
        {
            HoldStatePacket holdPkt{};
            holdPkt.header.type = PACKET_HOLD_STATE;
            holdPkt.header.tick = tick;
            for (const auto& hold : holds)
            {
                if (holdPkt.count >= MAX_HOLD_STATE_ENTRIES)
                    break;
                HoldStateEntry& entry = holdPkt.holds[holdPkt.count++];
                entry.holderId = hold.holderId;
                entry.targetKind = hold.targetKind;
                entry.targetId = hold.targetId;
                entry.targetGeneration = hold.targetGeneration;
                entry.distanceM = hold.distanceM;
                entry.state = hold.state;
            }
            if (holdPkt.count > 0)
                for (auto& kv : players)
                {
                    if (!kv.second.spawned)
                        continue;
                    if (serverSendToPlayer(sock, kv.second, &holdPkt,
                                           sizeof(holdPkt)))
                        ++totalPacketsOut;
                }
        }
    }

    // Transform broadcast at 30 Hz (every other 60 Hz tick) for ordinary
    // bodies. The arena ball is sent every tick: its fast trajectory needs the
    // fresher authoritative sample for age-compensated reconciliation. The
    // reliable events above carry membership; this only keeps visible motion
    // smooth.
    if (!hasArenaBall && (tick & 1u) != 0u)
        return;

    // Transform broadcast is built once per player so visibility scopes keep
    // private arenas out of other players' state stream. The default (no
    // scope) includes every replicable entity exactly as before.
    for (auto& kv : players)
    {
        if (!kv.second.spawned)
            continue;
        PhysicalEntityStatePacket statePkt{};
        statePkt.header.type = PACKET_PHYSICAL_ENTITY_STATE;
        statePkt.header.tick = tick;
        uint16_t count = 0;
        for (const PhysicalEntity* e : replicable)
        {
            if (count >= MAX_PHYSICAL_ENTITY_STATE_ENTRIES)
                break;
            if (!LuauSession::serverPartVisibleToPlayer(kv.first, e->networkId))
                continue;
            PhysicalEntityStateEntry& entry = statePkt.entities[count++];
            entry.networkId = e->networkId;
            const glm::vec3 position(e->transform[3]);
            entry.position[0] = position.x;
            entry.position[1] = position.y;
            entry.position[2] = position.z;
            entry.orientation[0] = e->orientation.w;
            entry.orientation[1] = e->orientation.x;
            entry.orientation[2] = e->orientation.y;
            entry.orientation[3] = e->orientation.z;
            entry.velocity[0] = e->velocity.x;
            entry.velocity[1] = e->velocity.y;
            entry.velocity[2] = e->velocity.z;
            entry.angularVelocity[0] = e->angularVelocity.x;
            entry.angularVelocity[1] = e->angularVelocity.y;
            entry.angularVelocity[2] = e->angularVelocity.z;
        }
        if (count == 0)
            continue;
        statePkt.entityCount = count;
        if (serverSendToPlayer(sock, kv.second, &statePkt, sizeof(statePkt)))
            ++totalPacketsOut;
    }

    if ((spawnCount > 0 || cutCount > 0) && (tick % 60u) == 0u)
    {
        printf("[PHYS REPL] tick=%u spawned=%u cuts=%u tracked=%zu\n",
               tick, spawnCount, cutCount, state.playerKnownCuts.size());
    }
}

} // namespace MimitaNet
