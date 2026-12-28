// 2026-12-10
/* purpose
 * Apply contact damage for authored runtime parts through the shared actor
 * damage owner and the shared impact owner.
 * Does NOT own physics, rendering, or replication. Does NOT add a second
 * damage formula: actor hits use applyActorDamage(PhysicalContact), body hits
 * use ImpactSystem::submit.
 */

#include "network/schema/packet-physical.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/schema/packet-ids.h"
#include "network/server.h"
#include "network/server-gamemode.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "debug/structured-log.h"
#include "impact/impact-event.h"
#include "impact/impact-system.h"
#include "physics/physical-entity.h"

namespace MimitaNet {
namespace {

struct BodyContactState
{
    std::unordered_map<std::uint64_t, std::uint32_t> lastActorHitTick;
    std::unordered_map<std::uint64_t, std::uint32_t> lastBodyHitTick;
    std::uint64_t eventSerial = 1;
};

BodyContactState g_bodyContact;

std::uint64_t pairKey(std::uint32_t a, std::uint32_t b)
{
    return (static_cast<std::uint64_t>(a) << 32) | b;
}

float partRadius(const PhysicalEntity& entity)
{
    return std::max({entity.halfExtents.x, entity.halfExtents.y,
                     entity.halfExtents.z, 0.05f});
}

// Vehicle chassis and the arena ball are rule-owned gameplay bodies, not
// authored damage parts: their contact is physics only (vehicle-arena spec
// section 18: vehicle modes have no health). The possessing driver's actor
// sits inside the chassis, so treating the chassis as a damage part dealt
// self-damage every 12 ticks while driving (issue-d1f8fbc9e984).
bool isRuleOwnedGameplayBody(const PhysicalEntity& entity)
{
    return entity.vehicleChassis || entity.persistenceId == "arena-ball";
}

// R-RL-NO-ACTOR-DAMAGE-01: the no-actor-damage rule is mode-scoped. Vehicle
// freeplay/arena have no driver health system, so their rule-owned bodies and
// seated drivers are physics-only there; every other mode keeps the existing
// actor damage behavior (on-foot victims included).
bool vehicleModeHasNoActorHealth()
{
    const std::string& mode = MimitaNet::serverGamemodeState().matchMode;
    return mode == "vehicle_freeplay" || mode == "vehicle_arena" ||
           mode == "vehicle_match";
}

struct ContactFeature
{
    const char* name = "face";
    float scale = 0.5f;
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float angle = 1.0f;
    float angleScale = 1.0f;
    glm::vec3 point{0.0f};
};

// Classifies the contact point on the source box by how many face planes it
// touches. Corner > edge > face follows the creator's physical damage decision.
ContactFeature classifyContact(const PhysicalEntity& entity,
                               const glm::vec3& contactWorld,
                               const glm::vec3& velocity)
{
    ContactFeature feature;
    feature.point = contactWorld;
    const glm::mat4 inverse = glm::inverse(entity.transform);
    glm::vec3 local = glm::vec3(inverse * glm::vec4(contactWorld, 1.0f));
    const glm::vec3 half = entity.halfExtents;
    int nearAxes = 0;
    glm::vec3 localNormal(0.0f);
    for (int axis = 0; axis < 3; ++axis)
    {
        const float h = (&half.x)[axis];
        if (h <= 0.0f)
            continue;
        const float band = std::min(0.03f, std::max(0.005f, h * 0.12f));
        const float distance = h - std::fabs(local[axis]);
        if (distance <= band)
        {
            ++nearAxes;
            local[axis] = std::copysign(h, local[axis] == 0.0f ? 1.0f : local[axis]);
            localNormal[axis] = local[axis] >= 0.0f ? 1.0f : -1.0f;
        }
    }
    if (nearAxes >= 3)
    {
        feature.name = "corner";
        feature.scale = 3.0f;
    }
    else if (nearAxes == 2)
    {
        feature.name = "edge";
        feature.scale = 1.5f;
    }
    else
    {
        feature.name = "face";
        feature.scale = 0.5f;
        // A face hit uses the dominant local axis as its normal.
        int dominant = 0;
        float best = -1.0f;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float h = (&half.x)[axis];
            if (h <= 0.0f) continue;
            const float score = std::fabs(local[axis]) / h;
            if (score > best) { best = score; dominant = axis; }
        }
        localNormal = glm::vec3(0.0f);
        localNormal[dominant] = local[dominant] >= 0.0f ? 1.0f : -1.0f;
    }
    const glm::vec3 worldNormal = glm::normalize(
        glm::mat3(entity.transform) * localNormal);
    feature.normal = worldNormal;

    const float speed = glm::length(velocity);
    if (speed > 1e-4f)
    {
        const float dot = glm::dot(velocity / speed, worldNormal);
        feature.angle = std::clamp(std::fabs(dot), 0.0f, 1.0f);
        feature.angleScale = 0.25f + 0.75f * feature.angle;
    }
    return feature;
}

bool rateLimited(std::unordered_map<std::uint64_t, std::uint32_t>& table,
                 std::uint64_t key, std::uint32_t tick, std::uint32_t interval)
{
    const auto it = table.find(key);
    if (it != table.end() && tick >= it->second && tick - it->second < interval)
        return true;
    table[key] = tick;
    return false;
}

glm::vec3 closestPointOnBox(const PhysicalEntity& entity,
                            const glm::vec3& worldPoint)
{
    const glm::mat4 inverse = glm::inverse(entity.transform);
    glm::vec3 local = glm::vec3(inverse * glm::vec4(worldPoint, 1.0f));
    local = glm::clamp(local, -entity.halfExtents, entity.halfExtents);
    return glm::vec3(entity.transform * glm::vec4(local, 1.0f));
}

void broadcastImpactSound(
    SOCKET sock,
    std::unordered_map<std::uint32_t, ServerPlayer>& players,
    std::uint64_t& totalPacketsOut,
    std::uint32_t tick,
    const glm::vec3& position,
    float speed,
    std::uint32_t materialId)
{
    ImpactSoundPacket packet{};
    packet.header.type = PACKET_IMPACT_SOUND;
    packet.header.tick = tick;
    packet.eventId = static_cast<std::uint32_t>(g_bodyContact.eventSerial++);
    packet.materialId = materialId;
    packet.position[0] = position.x;
    packet.position[1] = position.y;
    packet.position[2] = position.z;
    packet.speedMps = speed;
    packet.volume = std::clamp(speed / 25.0f, 0.2f, 1.0f);
    for (auto& entry : players)
    {
        if (!entry.second.spawned)
            continue;
        if (serverSendToPlayer(sock, entry.second, &packet, sizeof(packet)))
            ++totalPacketsOut;
    }
}

void applyPartActorDamage(
    SOCKET sock,
    std::unordered_map<std::uint32_t, ServerPlayer>& players,
    std::unordered_map<std::uint32_t, ServerNpc>& npcs,
    std::uint32_t tick,
    std::uint64_t& totalPacketsOut,
    PhysicalEntity& entity,
    float speed,
    const glm::vec3& position,
    bool skipSeatedVictims)
{
    const glm::vec3 knockback = speed > 0.01f
        ? glm::normalize(entity.velocity) * std::min(speed * 0.6f, 15.0f)
        : glm::vec3(0.0f);
    const float reach = partRadius(entity) + 0.9f;

    for (auto& entry : players)
    {
        ServerPlayer& player = entry.second;
        if (player.dead)
            continue;
        // A seated actor is contained by the vehicle seat (vehicles.md
        // section 26: the seated player skips actor-vs-occupied-vehicle
        // contacts). Its server pos is the seat anchor inside the chassis,
        // so proximity to a moving part here is containment, not a hit.
        // R-RL-NO-ACTOR-DAMAGE-01 scopes this to modes without driver health;
        // other modes keep body-contact damage for seated and on-foot actors.
        if (skipSeatedVictims && player.seatedVehicleId != 0)
            continue;
        if (glm::length(glm::vec3(entity.transform[3]) - player.pos) > reach)
            continue;
        if (rateLimited(g_bodyContact.lastActorHitTick,
                        pairKey(entity.id, player.id), tick, 12))
            continue;
        const glm::vec3 actorCenter = player.pos + glm::vec3(0.0f, 0.0f, 0.9f);
        const ContactFeature feature = classifyContact(
            entity, closestPointOnBox(entity, actorCenter), entity.velocity);
        // Creator decision 2026-12-10: no damage cap. A fast, heavy, corner hit
        // may one-shot. Damage is fully derived from mass, speed, contact
        // feature, and impact angle.
        const int damage = std::max(1, static_cast<int>(std::lround(
            entity.mass * speed * 1.5f * feature.scale * feature.angleScale)));
        ServerActorDamageRequest request;
        request.victim.id = player.id;
        request.victim.kind = ServerActorKind::Player;
        request.victim.player = nullptr;
        request.victim.npc = nullptr;
        request.attacker = request.victim;
        request.damage = damage;
        request.knockback = knockback;
        request.source = ServerDamageSource::PhysicalContact;
        request.serverTick = tick;
        request.eventId = static_cast<std::uint32_t>(g_bodyContact.eventSerial++);
        const ServerDamageResult result =
            applyActorDamage(players, npcs, request);
        if (!result.applied)
            continue;
        queueServerDamageConfirmedEvent(
            sock, players, tick, totalPacketsOut, 0, player, damage, result,
            position, glm::vec3(0.0f, 0.0f, 1.0f), knockback,
            ServerDamageSource::PhysicalContact, 0, 0, 0, 0, "luau-part",
            speed);
        broadcastImpactSound(sock, players, totalPacketsOut, tick,
                             feature.point, speed, entity.materialId);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "impact.body_contact.applied", std::to_string(entity.id),
            "moving part damaged a player", tick,
            {{"part_id", entity.id},
             {"network_id", entity.networkId},
             {"actor_id", player.id},
             {"actor_kind", "player"},
             {"speed", speed},
             {"speed_mps", speed},
             {"mass", entity.mass},
             {"mass_kg", entity.mass},
             {"feature", feature.name},
             {"feature_scale", feature.scale},
             {"angle", feature.angle},
             {"angle_scale", feature.angleScale},
             {"damage", damage},
             {"health_after", result.healthAfter},
             {"killed", result.killed}},
            __FILE__, __LINE__, __func__);
    }

    for (auto& entry : npcs)
    {
        ServerNpc& npc = entry.second;
        if (npc.health <= 0)
            continue;
        if (glm::length(glm::vec3(entity.transform[3]) - npc.pos) > reach)
            continue;
        if (rateLimited(g_bodyContact.lastActorHitTick,
                        pairKey(entity.id, npc.entityId), tick, 12))
            continue;
        const glm::vec3 actorCenter = npc.pos + glm::vec3(0.0f, 0.0f, 0.9f);
        const ContactFeature feature = classifyContact(
            entity, closestPointOnBox(entity, actorCenter), entity.velocity);
        const int damage = std::max(1, static_cast<int>(std::lround(
            entity.mass * speed * 1.5f * feature.scale * feature.angleScale)));
        ServerActorDamageRequest request;
        request.victim.id = npc.entityId;
        request.victim.kind = ServerActorKind::Npc;
        request.victim.player = nullptr;
        request.victim.npc = nullptr;
        request.attacker = request.victim;
        request.damage = damage;
        request.knockback = knockback;
        request.source = ServerDamageSource::PhysicalContact;
        request.serverTick = tick;
        request.eventId = static_cast<std::uint32_t>(g_bodyContact.eventSerial++);
        const ServerDamageResult result =
            applyActorDamage(players, npcs, request);
        if (!result.applied)
            continue;
        broadcastNpcDamageEvent(
            sock, players, tick, totalPacketsOut, 0, npc, damage,
            result.killed, npc.pos, npc.pos, glm::vec3(0.0f, 0.0f, -1.0f),
            glm::vec3(0.0f, 0.0f, 1.0f), 0,
            static_cast<std::uint8_t>(ENTITY_PLAYER), speed, 0, false);
        broadcastImpactSound(sock, players, totalPacketsOut, tick,
                             feature.point, speed, entity.materialId);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "impact.body_contact.applied", std::to_string(entity.id),
            "moving part damaged an NPC", tick,
            {{"part_id", entity.id},
             {"network_id", entity.networkId},
             {"actor_id", npc.entityId},
             {"actor_kind", "npc"},
             {"speed", speed},
             {"speed_mps", speed},
             {"mass", entity.mass},
             {"mass_kg", entity.mass},
             {"feature", feature.name},
             {"feature_scale", feature.scale},
             {"angle", feature.angle},
             {"angle_scale", feature.angleScale},
             {"damage", damage},
             {"health_after", result.healthAfter},
             {"killed", result.killed}},
            __FILE__, __LINE__, __func__);
    }
}

void applyPartPartImpact(std::uint32_t tick, PhysicalEntity& a, PhysicalEntity& b)
{
    const glm::vec3 delta = glm::vec3(a.transform[3]) - glm::vec3(b.transform[3]);
    const float distance = glm::length(delta);
    if (distance > partRadius(a) + partRadius(b))
        return;
    const glm::vec3 relative = a.velocity - b.velocity;
    const float speed = glm::length(relative);
    if (speed < 2.0f)
        return;
    if (rateLimited(g_bodyContact.lastBodyHitTick,
                    pairKey(std::min(a.id, b.id), std::max(a.id, b.id)),
                    tick, 6))
        return;

    const glm::vec3 normal = distance > 0.001f
        ? delta / distance : glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 direction = speed > 0.001f
        ? relative / speed : normal;
    const glm::vec3 point = glm::vec3(a.transform[3]) - normal * partRadius(a);
    const ContactFeature feature = classifyContact(
        b, closestPointOnBox(b, glm::vec3(a.transform[3])), relative);

    MimitaImpact::ImpactEvent event;
    event.eventId = g_bodyContact.eventSerial++;
    event.simulationTick = tick;
    event.source = MimitaImpact::ImpactSource::PhysicalEntity;
    event.target = MimitaImpact::ImpactTarget::PhysicalEntity;
    event.sourceEntityId = b.id;
    event.targetEntityId = a.id;
    event.worldPoint = point;
    event.worldNormal = feature.normal;
    event.worldDirection = direction;
    event.speed = speed;
    event.mass = b.mass;
    event.radius = partRadius(b);
    event.damage = std::max(1.0f, b.mass * speed * 0.5f *
                                  feature.scale * feature.angleScale);
    event.density = b.density;
    const MimitaImpact::ImpactResult result =
        MimitaImpact::ImpactSystem::instance().submit(event);

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "impact.body_contact.applied", std::to_string(a.id),
        "moving part impacted another part", tick,
        {{"part_id", a.id},
         {"other_part_id", b.id},
         {"speed", speed},
         {"speed_mps", speed},
         {"mass", b.mass},
         {"mass_kg", b.mass},
         {"feature", feature.name},
         {"feature_scale", feature.scale},
         {"angle", feature.angle},
         {"angle_scale", feature.angleScale},
         {"damage", event.damage},
         {"cut_created", result.cutCreated},
         {"fractured", result.fractured},
         {"fragments", result.fragmentCount}},
        __FILE__, __LINE__, __func__);
}

} // namespace

void tickServerBodyContactDamage(
    SOCKET sock,
    std::unordered_map<std::uint32_t, ServerPlayer>& players,
    std::unordered_map<std::uint32_t, ServerNpc>& npcs,
    std::uint32_t tick,
    std::uint64_t& totalPacketsOut)
{
    auto& system = PhysicalEntitySystem::instance();
    const bool vehiclePhysicsOnly = vehicleModeHasNoActorHealth();
    std::vector<std::uint32_t> active;
    for (PhysicalEntity& entity : system.entities())
    {
        if (entity.serverDriven || entity.motion != PhysicalEntityMotion::Dynamic)
            continue;
        const float speed = glm::length(entity.velocity);
        if (speed < 1.5f)
            continue;
        active.push_back(entity.id);
        if (!(vehiclePhysicsOnly && isRuleOwnedGameplayBody(entity)))
            applyPartActorDamage(sock, players, npcs, tick, totalPacketsOut,
                                 entity, speed, glm::vec3(entity.transform[3]),
                                 vehiclePhysicsOnly);
    }

    for (std::size_t i = 0; i < active.size(); ++i)
    {
        for (std::size_t j = i + 1; j < active.size(); ++j)
        {
            PhysicalEntity* a = system.find(active[i]);
            PhysicalEntity* b = system.find(active[j]);
            if (!a || !b)
                continue;
            applyPartPartImpact(tick, *a, *b);
        }
    }

    // Keep the per-pair tables bounded when parts are removed.
    if (g_bodyContact.lastActorHitTick.size() > 4096)
        g_bodyContact.lastActorHitTick.clear();
    if (g_bodyContact.lastBodyHitTick.size() > 4096)
        g_bodyContact.lastBodyHitTick.clear();
}

} // namespace MimitaNet
