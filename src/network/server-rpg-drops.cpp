// Session-only RPG drop/pickup transaction.
// One authoritative copy moves between the server session profile and one
// physical world entity. No restart persistence; a drop despawns after 60 s or
// on world reset. Pickup is server range-checked when a player touches it.
#include "network/server.h"
#include "network/server-gamemode.h"
#include "physics/physical-entity.h"
#include "rpg/rpg-profile-store.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace MimitaNet {

namespace {

constexpr float kPickupRadiusM = 1.6f;
constexpr uint64_t kPickupDelayMs = 250;
constexpr uint64_t kDespawnMs = 60000;
constexpr size_t kMaxDrops = 64;

struct DroppedItem
{
    uint32_t instanceId = 0;
    uint32_t physicalId = 0;
    uint32_t networkId = 0;
    uint32_t ownerPlayerId = 0;
    std::string itemId;
    glm::vec3 position{0.0f};
    uint64_t spawnMs = 0;
};

std::vector<DroppedItem> gDrops;
std::string gWorld;
uint32_t gNextInstanceId = 1;
uint32_t gNextItemEventId = 1;

void despawn(const DroppedItem& drop)
{
    if (drop.physicalId != 0)
        PhysicalEntitySystem::instance().remove(drop.physicalId);
}

void resetAll(const char* reason)
{
    for (const DroppedItem& drop : gDrops) despawn(drop);
    if (!gDrops.empty()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "rpg.item.drops.reset", "rpg-drops", reason ? reason : "", 0,
            {{"count", gDrops.size()}, {"world", gWorld}},
            __FILE__, __LINE__, __func__);
    }
    gDrops.clear();
}

uint32_t spawnDropEntity(const glm::vec3& position)
{
    glm::mat4 transform(1.0f);
    transform[3] = glm::vec4(position, 1.0f);
    const uint32_t id = PhysicalEntitySystem::instance().add(
        {}, transform, PhysicalEntityMotion::Static, 0);
    PhysicalEntity* entity = PhysicalEntitySystem::instance().find(id);
    if (!entity) return 0;
    entity->shape = PhysicalEntityShape::Box;
    entity->halfExtents = glm::vec3(0.25f);
    entity->renderModel = true;
    entity->modelPath = "generated:box";
    entity->collisionBox = false;
    entity->collidesWithActors = false;
    entity->density = 1.0f;
    // The physical-entity replication owner only sends entities that opted in
    // (renderModel alone is not the replication flag).
    entity->replicate = true;
    return id;
}

void broadcastProfile(const RpgProfileState& profile, uint32_t ownerPlayerId,
                      uint32_t tick,
                      std::unordered_map<uint32_t, ServerPlayer>& players)
{
    const uint64_t now = nowMs();
    for (auto& peer : players)
        queueRpgProfileRevisionToPlayer(peer.first, ownerPlayerId, profile,
                                        tick, now);
}

}  // namespace

bool serverRpgDropItem(uint32_t playerId, const std::string& itemId,
                       const glm::vec3& position, uint32_t tick, SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint64_t& totalPacketsOut)
{
    (void)sock;
    (void)totalPacketsOut;
    if (playerId == 0 || itemId.empty() || itemId.size() > 48) return false;
    if (gDrops.size() >= kMaxDrops) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Errors,
            "rpg.item.drop.failed", std::to_string(playerId),
            "drop limit reached", tick,
            {{"player", playerId}, {"item_id", itemId}, {"reason", "drop_limit"}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    const std::string world = getServerMapId().empty() ? "offline"
                                                       : getServerMapId();
    if (world != gWorld) {
        resetAll("world_changed");
        gWorld = world;
    }
    RpgProfileState profile;
    std::string reason;
    if (!RpgProfileStore::instance().removeSessionItem(
            world, playerId, itemId, profile, reason)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "rpg.item.drop.failed", std::to_string(playerId),
            "drop transaction rejected", tick,
            {{"player", playerId}, {"item_id", itemId}, {"reason", reason},
             {"profile_revision", profile.revision}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    const uint32_t physicalId = spawnDropEntity(position);
    if (physicalId == 0) {
        // Roll the profile change back so the copy is never lost.
        RpgProfileState restored;
        std::string restoreReason;
        RpgProfileStore::instance().addSessionItem(world, playerId, itemId,
                                                   restored, restoreReason);
        return false;
    }
    DroppedItem drop;
    drop.instanceId = gNextInstanceId++;
    drop.physicalId = physicalId;
    drop.networkId = physicalId;
    drop.ownerPlayerId = playerId;
    drop.itemId = itemId;
    drop.position = position;
    drop.spawnMs = nowMs();
    gDrops.push_back(drop);
    broadcastProfile(profile, playerId, tick, players);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "rpg.item.dropped", "instance:" + std::to_string(drop.instanceId),
        "one item copy moved from the session profile to a world entity", tick,
        {{"instance_id", drop.instanceId}, {"network_id", drop.networkId},
         {"item_id", itemId}, {"player", playerId},
         {"position", {position.x, position.y, position.z}},
         {"profile_revision", profile.revision},
         {"event_id", gNextItemEventId++}, {"world", world}},
        __FILE__, __LINE__, __func__);
    return true;
}

void serverRpgDropsTick(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        uint32_t tick, uint64_t& totalPacketsOut)
{
    (void)sock;
    (void)totalPacketsOut;
    const std::string world = getServerMapId().empty() ? "offline"
                                                       : getServerMapId();
    if (world != gWorld) {
        resetAll("world_changed");
        gWorld = world;
    }
    if (gDrops.empty()) return;
    const uint64_t now = nowMs();
    for (auto it = gDrops.begin(); it != gDrops.end();) {
        DroppedItem& drop = *it;
        if (now - drop.spawnMs > kDespawnMs ||
            !PhysicalEntitySystem::instance().find(drop.physicalId)) {
            despawn(drop);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.item.despawned", "instance:" +
                    std::to_string(drop.instanceId),
                "dropped item despawned", tick,
                {{"instance_id", drop.instanceId}, {"item_id", drop.itemId},
                 {"world", world}},
                __FILE__, __LINE__, __func__);
            it = gDrops.erase(it);
            continue;
        }
        if (now - drop.spawnMs < kPickupDelayMs) { ++it; continue; }
        bool picked = false;
        for (auto& entry : players) {
            ServerPlayer& player = entry.second;
            if (player.dead || player.spawnState != ServerPlayer::Active)
                continue;
            const glm::vec3 delta = player.pos - drop.position;
            if (glm::dot(delta, delta) >
                kPickupRadiusM * kPickupRadiusM)
                continue;
            RpgProfileState profile;
            std::string reason;
            if (!RpgProfileStore::instance().addSessionItem(
                    world, player.id, drop.itemId, profile, reason))
                continue;
            const uint32_t instanceId = drop.instanceId;
            const std::string itemId = drop.itemId;
            const glm::vec3 position = drop.position;
            despawn(drop);
            broadcastProfile(profile, player.id, tick, players);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rpg.item.picked_up", "instance:" + std::to_string(instanceId),
                "player touched the drop and the copy returned to the profile",
                tick,
                {{"instance_id", instanceId}, {"network_id", drop.networkId},
                 {"item_id", itemId}, {"player", player.id},
                 {"position", {position.x, position.y, position.z}},
                 {"profile_revision", profile.revision},
                 {"event_id", gNextItemEventId++}, {"world", world}},
                __FILE__, __LINE__, __func__);
            it = gDrops.erase(it);
            picked = true;
            break;
        }
        if (!picked) ++it;
    }
}

void serverRpgDropsResetWorld(const std::string& worldId)
{
    if (worldId == gWorld) resetAll("world_reset");
    gWorld = worldId.empty() ? "offline" : worldId;
}

}  // namespace MimitaNet
