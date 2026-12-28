// 2026-12-03
// Compiled disaster primitive runtime. See disaster-primitives.h.

#include "physics/collision-primitives.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-common.h"
#include "gamemode/disaster-primitives.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>

#include <nlohmann/json.hpp>

#include <glm/gtc/constants.hpp>

#include "config/actor-collision-config.h"
#include "debug/structured-log.h"
#include "entities/player-avatar-animations.h"
#include "gamemode/disaster-environment.h"
#include "gamemode/match-roles.h"
#include "network/network-weapons.h"
#include "network/server-gamemode.h"
#include "network/server-npc-admission.h"
#include "npc/npc-behavior.h"
#include "npc/npc-internal.h"
#include "physics/movement/actor-pair-collision.h"
#include "physics/physical-entity.h"

namespace MimitaGamemode {

namespace {

using namespace MimitaNet;
using json = nlohmann::json;

constexpr float kContactSlopM = 0.05f;
constexpr float kMaxKnockbackMps = 40.0f;

struct RegionBox
{
    bool valid = false;
    glm::vec3 center{0.0f};
    glm::vec3 half{1.0f};
    std::vector<glm::vec3> spawnPoints;
};

uint64_t nextRandom(DisasterPrimitiveState& state)
{
    // xorshift64*, deterministic from the replicated round seed.
    uint64_t x = state.rng ? state.rng : 0x9e3779b97f4a7c15ull;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    state.rng = x;
    return x * 0x2545F4914F6CDD1Dull;
}

float rand01(DisasterPrimitiveState& state)
{
    return (float)((nextRandom(state) >> 11) *
                   (1.0 / 9007199254740992.0));
}

glm::vec3 randRange(DisasterPrimitiveState& state, const glm::vec3& half)
{
    return glm::vec3((rand01(state) * 2.0f - 1.0f) * half.x,
                     (rand01(state) * 2.0f - 1.0f) * half.y,
                     (rand01(state) * 2.0f - 1.0f) * half.z);
}

RegionBox regionFor(const MimitaNet::HeadlessWorld& world, const std::string& id,
                    std::string& error)
{
    RegionBox box;
    glm::vec3 sum(0.0f);
    for (const MimitaNet::ServerSpawnPoint& spawn : world.spawnPoints) {
        sum += spawn.position;
        box.spawnPoints.push_back(spawn.position);
    }
    const glm::vec3 center = world.spawnPoints.empty()
        ? glm::vec3(0.0f)
        : sum / (float)world.spawnPoints.size();

    box.center = center;
    if (id == "arena_center" || id == "arena") {
        box.half = glm::vec3(1.0f);
        box.valid = true;
        return box;
    }
    if (id == "arena_bounds") {
        // First-slice fallback from the authored spawn cluster. The arena
        // spec's 100m square is a target, not a hardcoded world coordinate.
        box.half = glm::vec3(50.0f, 50.0f, 20.0f);
        box.valid = true;
        return box;
    }
    if (id == "hazard_bounds") {
        // The arena spec targets a 100 m square, but falling hazards use the
        // central play area so a 45 s round actually threatens the actors.
        box.center = center + glm::vec3(0.0f, 0.0f, 60.0f);
        box.half = glm::vec3(30.0f, 30.0f, 15.0f);
        box.valid = true;
        return box;
    }
    if (id == "spawn_group" || id == "arena_spawns" || id == "survivors_spawn") {
        if (box.spawnPoints.empty()) {
            error = "missing authored spawn points for region \"" + id + "\"";
            return box;
        }
        box.half = glm::vec3(1.0f);
        box.valid = true;
        return box;
    }
    if (id == "safe_zone" || id == "house_group" || id == "shop_floor") {
        // Authored region support is a later slice; use the arena center so a
        // disaster that names it still runs deterministically.
        box.half = glm::vec3(20.0f, 20.0f, 10.0f);
        box.valid = true;
        return box;
    }
    error = "unknown spawn region \"" + id + "\"";
    return box;
}

float shapeVolume(const DisasterPrimitiveDef& def)
{
    if (def.shape == "sphere") {
        const float r = std::max(def.radiusM, 0.001f);
        return (4.0f / 3.0f) * glm::pi<float>() * r * r * r;
    }
    return std::max(0.001f, def.sizeM.x * def.sizeM.y * def.sizeM.z);
}

void logDisasterEvent(const char* name, const std::string& correlation,
                      uint32_t tick, const json& fields,
                      StructuredLevel level = StructuredLevel::Important)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, level, name, correlation,
        "disaster primitive runtime", tick, fields, __FILE__, __LINE__,
        __FUNCTION__);
}

void broadcastReliable(const DisasterPrimitiveContext& context, const void* data,
                       int bytes)
{
    if (!context.players || !context.packetsOut ||
        context.sock == INVALID_SOCKET)
        return;
    const uint32_t session = serverReliableEventSessionId();
    for (auto& kv : *context.players) {
        ServerPlayer& player = kv.second;
        if (!player.spawned)
            continue;
        const uint32_t eventId = nextReliableGameplayEventId();
        queueReliableGameplayEventToPlayer(context.sock, player, data, bytes,
                                           eventId, session,
                                           *context.packetsOut);
    }
}

uint16_t effectIdFromName(const std::string& name)
{
    if (name == "explosion")
        return DISASTER_WORLD_EFFECT_EXPLOSION;
    if (name == "snow_burst")
        return DISASTER_WORLD_EFFECT_SNOW_BURST;
    return DISASTER_WORLD_EFFECT_IMPACT_SPARK;
}

void sendWorldEffect(const DisasterPrimitiveContext& context,
                     DisasterPrimitiveState& state, const std::string& effect,
                     const glm::vec3& point, const glm::vec3& normal,
                     float scale)
{
    if (!context.players || !context.packetsOut)
        return;
    DisasterWorldEffectPacket packet{};
    packet.header.type = PACKET_DISASTER_WORLD_EFFECT;
    packet.header.tick = context.tick;
    packet.serverTick = context.tick;
    packet.effectId = effectIdFromName(effect);
    packet.position[0] = point.x;
    packet.position[1] = point.y;
    packet.position[2] = point.z;
    packet.normal[0] = normal.x;
    packet.normal[1] = normal.y;
    packet.normal[2] = normal.z;
    packet.scale = scale;
    broadcastReliable(context, &packet, sizeof(packet));
    (void)state;
}

void sendEnvironment(const DisasterPrimitiveContext& context,
                     DisasterPrimitiveState& state, bool active,
                     const DisasterEnvironment& environment, bool logEvent = true)
{
    if (!context.players || !context.packetsOut)
        return;
    DisasterEnvironmentPacket packet{};
    packet.header.type = PACKET_DISASTER_ENVIRONMENT;
    packet.header.tick = context.tick;
    packet.serverTick = context.tick;
    packet.active = active ? 1 : 0;
    packet.fogStartM = environment.fogStartM;
    packet.fogEndM = environment.fogEndM;
    packet.fogColor[0] = environment.fogColor.r;
    packet.fogColor[1] = environment.fogColor.g;
    packet.fogColor[2] = environment.fogColor.b;
    packet.fadeInSeconds = environment.fadeInSeconds;
    packet.fadeOutSeconds = environment.fadeOutSeconds;
    broadcastReliable(context, &packet, sizeof(packet));
    state.appliedFog = environment;
    state.lastEnvironmentTick = context.tick;
    state.fogSent = active;
    state.fogApplied = active;
    if (!logEvent)
        return;
    logDisasterEvent("disaster.environment.apply", state.disasterId,
                     context.tick,
                     json{{"disaster_id", state.disasterId},
                          {"field", "fog"},
                          {"active", active},
                          {"start_m", environment.fogStartM},
                          {"end_m", environment.fogEndM},
                          {"color", {environment.fogColor.r,
                                     environment.fogColor.g,
                                     environment.fogColor.b}},
                          {"fade_in", environment.fadeInSeconds},
                          {"fade_out", environment.fadeOutSeconds}});
}

uint32_t spawnPhysicalBody(MimitaNet::ServerGamemodeState& state,
                           DisasterPrimitiveState& primitive,
                           const DisasterPrimitiveContext& context,
                           const DisasterPrimitiveDef& def, uint32_t index)
{
    if (!context.world) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_physics_body"},
                              {"reason", "no world"}},
                         StructuredLevel::Errors);
        return 0;
    }
    if ((int)primitive.bodies.size() >= primitive.package.budget.maxPhysicalBodies) {
        logDisasterEvent("disaster.budget.exceeded", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"budget", "max_physical_bodies"},
                              {"actual", (int)primitive.bodies.size() + 1}},
                         StructuredLevel::Errors);
        return 0;
    }

    std::string regionError;
    const RegionBox region = regionFor(*context.world, def.spawnRegion, regionError);
    if (!region.valid) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_physics_body"},
                              {"region", def.spawnRegion},
                              {"reason", regionError}},
                         StructuredLevel::Errors);
        return 0;
    }

    glm::vec3 position = region.center + randRange(primitive, region.half);
    if (def.spawnMode == "spawn_points" && !region.spawnPoints.empty()) {
        const size_t pick = (size_t)(rand01(primitive) * region.spawnPoints.size());
        position = region.spawnPoints[std::min(pick, region.spawnPoints.size() - 1)];
        position.z += def.radiusM + 1.0f;
    }

    std::vector<CollisionTriangle> triangles;
    glm::vec3 halfExtents(def.radiusM);
    if (def.shape == "sphere") {
        buildSphereCollisionTriangles(triangles, glm::vec3(0.0f),
                                      std::max(def.radiusM, 0.01f));
    } else {
        halfExtents = def.sizeM * 0.5f;
        buildBoxCollisionTriangles(triangles, glm::vec3(0.0f), halfExtents);
    }

    glm::mat4 transform(1.0f);
    transform[3] = glm::vec4(position, 1.0f);
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    const uint32_t id = system.add(triangles, transform,
                                   PhysicalEntityMotion::Dynamic, 0);
    PhysicalEntity* entity = system.find(id);
    if (!entity) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_physics_body"},
                              {"reason", "entity add failed"}},
                         StructuredLevel::Errors);
        return 0;
    }

    const float volume = shapeVolume(def);
    const float mass = def.massKg > 0.0f
        ? def.massKg
        : std::max(def.densityKgM3 * volume, 0.001f);
    entity->networkId = id;
    entity->shape = def.shape == "sphere" ? PhysicalEntityShape::Sphere
                                          : PhysicalEntityShape::Box;
    entity->halfExtents = halfExtents;
    entity->mass = std::max(mass, 0.001f);
    entity->density = def.densityKgM3 > 0.0f
        ? def.densityKgM3
        : std::max(entity->mass / volume, 0.001f);
    entity->friction = std::max(0.0f, def.friction);
    entity->restitution = std::max(0.0f, std::min(1.0f, def.restitution));
    entity->linearDamping = def.linearDamping;
    entity->angularDamping = def.linearDamping;
    entity->gravityScale = 1.0f;
    entity->collidesWithActors = false; // contact_damage owns the actor response
    entity->motion = PhysicalEntityMotion::Dynamic;
    entity->serverSimulated = true;
    entity->replicate = true;
    entity->renderModel = false;
    entity->collisionBox = def.shape == "box";
    entity->velocity = def.velocityMps;
    entity->angularVelocity = def.angularVelocity;
    entity->sleeping = false;
    entity->sleepTicks = 0;
    entity->sleepAnchorValid = false;
    if (!def.model.empty()) {
        entity->modelPath = def.model;
        entity->renderModel = true;
    }
    refreshEntityMassProperties(*entity);

    DisasterRuntimeBody runtime;
    runtime.entityId = id;
    runtime.primitiveIndex = index;
    runtime.spawnTick = context.tick;
    runtime.expireTick = def.lifetimeSeconds > 0.0f
        ? context.tick + (uint32_t)(def.lifetimeSeconds * 60.0f + 0.5f)
        : 0;
    primitive.bodies.push_back(runtime);
    ++primitive.bodiesCreated;

    logDisasterEvent("disaster.primitive.spawn", primitive.disasterId,
                     context.tick,
                     json{{"disaster_id", primitive.disasterId},
                          {"primitive", "spawn_physics_body"},
                          {"source", "package"},
                          {"count", 1},
                          {"ids", {id}},
                          {"shape", def.shape},
                          {"mass", entity->mass},
                          {"radius", def.radiusM},
                          {"position", {position.x, position.y, position.z}},
                          {"velocity", {entity->velocity.x, entity->velocity.y,
                                        entity->velocity.z}}});
    return id;
}

uint32_t spawnNpc(MimitaNet::ServerGamemodeState& state,
                  DisasterPrimitiveState& primitive,
                  const DisasterPrimitiveContext& context,
                  const DisasterPrimitiveDef& def, uint32_t index)
{
    (void)state;
    if (!context.npcSystem || !context.world) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_npc"},
                              {"reason", "no npc system/world"}},
                         StructuredLevel::Errors);
        return 0;
    }
    if ((int)primitive.npcs.size() >= primitive.package.budget.maxNpcs) {
        logDisasterEvent("disaster.budget.exceeded", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"budget", "max_npcs"},
                              {"actual", (int)primitive.npcs.size() + 1}},
                         StructuredLevel::Errors);
        return 0;
    }

    std::string regionError;
    const RegionBox region = regionFor(*context.world, def.spawnRegion, regionError);
    if (!region.valid) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_npc"},
                              {"region", def.spawnRegion},
                              {"reason", regionError}},
                         StructuredLevel::Errors);
        return 0;
    }
    glm::vec3 position = region.center;
    if (!region.spawnPoints.empty()) {
        const size_t pick = (size_t)(rand01(primitive) * region.spawnPoints.size());
        position = region.spawnPoints[std::min(pick, region.spawnPoints.size() - 1)];
    }
    position += randRange(primitive, glm::vec3(2.0f, 2.0f, 0.0f));

    const MatchRoleDefinition* role =
        MatchRoleRegistry::instance().get(def.role);
    if (!role) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_npc"},
                              {"reason", "unknown role \"" + def.role + "\""}},
                         StructuredLevel::Errors);
        return 0;
    }

    uint32_t id = context.npcSystem->nextNpcId();
    for (int attempt = 0; attempt < 64; ++attempt) {
        bool used = false;
        for (const Npc& npc : context.npcSystem->all()) {
            if (npc.id == id) { used = true; break; }
        }
        if (!used && context.npcs && context.npcs->count(id) != 0)
            used = true;
        if (!used)
            break;
        id = context.npcSystem->nextNpcId();
    }

    const std::string name = def.npcName.empty()
        ? (role->displayName.empty() ? def.role : role->displayName)
        : def.npcName;
    context.npcSystem->spawnNpc(id, std::max(0.1f, def.difficulty), position,
                                name);
    Npc* npc = nullptr;
    for (Npc& candidate : context.npcSystem->all()) {
        if (candidate.id == id) { npc = &candidate; break; }
    }
    if (!npc) {
        logDisasterEvent("disaster.primitive.invalid", primitive.disasterId,
                         context.tick,
                         json{{"disaster_id", primitive.disasterId},
                              {"primitive", "spawn_npc"},
                              {"reason", "npc spawn failed"}},
                         StructuredLevel::Errors);
        return 0;
    }

    npc->behaviorProfileId = def.behaviorProfile.empty()
        ? role->behaviorProfile : def.behaviorProfile;
    npc->behavior = resolveNpcBehavior(npc->behaviorProfileId);
    npc->movementProfileId = role->movementPreset;
    npc->actorPresetId = role->actorPresetId;
    npc->body.matchTeam = def.team >= 0 ? def.team : role->team;
    npc->body.maxHp = role->health > 0 ? role->health : 1000;
    npc->body.currentHp = npc->body.maxHp;
    npc->avatarName = role->avatarName;
    npc->avatarIsPlaceholder = false;
    if (!role->startingWeapon.empty())
        npcApplyLoadout(*npc, {role->startingWeapon}, role->startingWeapon);
    finalizeServerNpcSpawn(*npc, ActorSpawnReason::NpcCreate);
    // finalize resolves the mode spawn profile and can overwrite the role.
    // Re-apply the role identity after the shared boundary so the disaster
    // actor keeps its authored team/health/avatar/loadout.
    if (def.team >= 0)
        npc->body.matchTeam = def.team;
    else if (role->team >= 0)
        npc->body.matchTeam = role->team;
    if (role->health > 0) {
        npc->body.maxHp = role->health;
        npc->body.currentHp = role->health;
    }
    if (!role->avatarName.empty()) {
        npc->avatarName = role->avatarName;
        npc->avatarIsPlaceholder = false;
    }
    if (!role->startingWeapon.empty())
        npcApplyLoadout(*npc, {role->startingWeapon}, role->startingWeapon);
    if (context.npcs)
        MimitaNet::admitServerNpc(*context.npcs, *npc, "disaster.spawn_npc");

    DisasterRuntimeNpc runtime;
    runtime.npcId = id;
    runtime.primitiveIndex = index;
    primitive.npcs.push_back(runtime);
    ++primitive.npcsCreated;
    if (context.npcIdsAlive)
        context.npcIdsAlive->insert(id);

    logDisasterEvent("disaster.primitive.spawn", primitive.disasterId,
                     context.tick,
                     json{{"disaster_id", primitive.disasterId},
                          {"primitive", "spawn_npc"},
                          {"source", "package"},
                          {"count", 1},
                          {"ids", {id}},
                          {"role", def.role},
                          {"behavior", npc->behaviorProfileId},
                          {"team", npc->body.matchTeam},
                          {"health", npc->body.maxHp},
                          {"position", {position.x, position.y, position.z}}});
    return id;
}

void removeBody(DisasterPrimitiveState& state, size_t index)
{
    DisasterRuntimeBody& body = state.bodies[index];
    if (PhysicalEntitySystem::instance().remove(body.entityId))
        ++state.bodiesRemoved;
    body = state.bodies.back();
    state.bodies.pop_back();
}

void expireBodies(DisasterPrimitiveState& state, const DisasterPrimitiveContext& context)
{
    for (size_t i = state.bodies.size(); i-- > 0;) {
        if (state.bodies[i].expireTick != 0 &&
            context.tick >= state.bodies[i].expireTick) {
            removeBody(state, i);
        }
    }
}

struct ActorContactView
{
    uint32_t id = 0;
    uint8_t kind = ENTITY_PLAYER;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    float yaw = 0.0f;
    float sizeScale = 1.0f;
    std::string presetId;
    // R-MOVE-CROUCH-ANCHOR-01: a crouched actor's physical-contact capsule
    // must match the movement owner's sampled shape, not the standing height.
    float heightScale = 1.0f;
    int crouchAnchorMode = 1;
    bool dead = true;
};

std::vector<ActorContactView> collectActors(const DisasterPrimitiveContext& context)
{
    std::vector<ActorContactView> actors;
    if (context.players) {
        actors.reserve(context.players->size() +
                       (context.npcs ? context.npcs->size() : 0));
        for (const auto& kv : *context.players) {
            const ServerPlayer& p = kv.second;
            if (!p.spawned || p.dead || p.downed || p.health <= 0)
                continue;
            ActorContactView view;
            view.id = p.id;
            view.kind = ENTITY_PLAYER;
            view.pos = p.pos;
            view.vel = p.vel;
            view.yaw = p.yaw;
            view.sizeScale = p.sizeScale;
            view.presetId = p.actorPresetId;
            const bool crouching =
                (p.inputStateFlags & NET_STATE_CROUCHING) != 0;
            view.heightScale = crouching
                ? animationRuntimeSettings().crouchHeightScale : 1.0f;
            view.crouchAnchorMode = crouching
                ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
            view.dead = false;
            actors.push_back(std::move(view));
        }
    }
    if (context.npcs) {
        for (const auto& kv : *context.npcs) {
            const ServerNpc& n = kv.second;
            if (n.health <= 0)
                continue;
            ActorContactView view;
            view.id = n.entityId;
            view.kind = ENTITY_NPC;
            view.pos = n.pos;
            view.vel = n.vel;
            view.yaw = n.yaw;
            view.sizeScale = n.sizeScale;
            view.dead = false;
            actors.push_back(std::move(view));
        }
    }
    return actors;
}

void applyContactDamage(DisasterPrimitiveState& state,
                        const DisasterPrimitiveContext& context,
                        const DisasterPrimitiveDef& def,
                        const PhysicalEntity& body,
                        const ActorContactView& actor,
                        const glm::vec3& point, const glm::vec3& normal,
                        float speed, float factor, uint32_t episodeStart)
{
    const float momentum = body.mass * speed;
    float damage = def.damageBase + def.damageScale * momentum * factor;
    damage = std::min(damage, def.damageCap);
    const int damageInt = (int)std::lround(std::max(0.0f, damage));
    const float knockbackSpeed =
        std::min(std::max(0.0f, speed) * def.knockbackScale, kMaxKnockbackMps);
    const glm::vec3 knockback = normal * knockbackSpeed;

    if (context.players && actor.kind == ENTITY_PLAYER) {
        auto it = context.players->find(actor.id);
        if (it == context.players->end())
            return;
        if (damageInt <= 0)
            return;
        const ServerDamageResult result = applyServerDamage(
            *context.players, it->second, 0, damageInt, knockback,
            ServerDamageSource::PhysicalContact, ActorBodyPart::Torso, point);
        if (result.applied && context.sock != INVALID_SOCKET &&
            context.packetsOut) {
            queueServerDamageConfirmedEvent(
                context.sock, *context.players, context.tick,
                *context.packetsOut, 0, it->second, damageInt, result, point,
                normal, knockback, ServerDamageSource::PhysicalContact,
                NETWORK_WEAPON_NONE);
        }
    } else if (context.npcs && actor.kind == ENTITY_NPC) {
        auto it = context.npcs->find(actor.id);
        if (it == context.npcs->end() || damageInt <= 0)
            return;
        ServerNpc& npc = it->second;
        npc.health = std::max(0, npc.health - damageInt);
        npc.knockbackImpulse += knockback;
        if (context.sock != INVALID_SOCKET && context.packetsOut) {
            broadcastNpcDamageEvent(
                context.sock, *context.players, context.tick,
                *context.packetsOut, 0, npc, damageInt, npc.health <= 0, point,
                point, normal, normal, NETWORK_WEAPON_NONE, ENTITY_PLAYER,
                momentum, 0, false);
        }
    } else {
        return;
    }

    ++state.contactDamageEvents;
    logDisasterEvent("disaster.contact.damage", state.disasterId, context.tick,
                     json{{"disaster_id", state.disasterId},
                          {"body", body.networkId},
                          {"actor", actor.id},
                          {"actor_kind", actor.kind},
                          {"damage", damageInt},
                          {"momentum", momentum},
                          {"speed", speed},
                          {"factor", factor},
                          {"knockback", {knockback.x, knockback.y, knockback.z}},
                          {"episode_start_tick", episodeStart}});
}

void tickContacts(DisasterPrimitiveState& state,
                  const DisasterPrimitiveContext& context)
{
    const DisasterPrimitiveDef* contact = nullptr;
    for (const DisasterPrimitiveDef& primitive : state.package.primitives) {
        if (primitive.type == "contact_damage") {
            contact = &primitive;
            break;
        }
    }
    if (!contact) {
        state.contacts.clear();
        return;
    }

    const std::vector<ActorContactView> actors = collectActors(context);
    const uint32_t intervalTicks =
        (uint32_t)std::max(1.0f, contact->damageIntervalSeconds * 60.0f);

    for (size_t bodyIndex = state.bodies.size(); bodyIndex-- > 0;) {
        PhysicalEntity* body =
            PhysicalEntitySystem::instance().find(state.bodies[bodyIndex].entityId);
        if (!body)
            continue;
        const glm::vec3 center(body->transform[3]);
        const float radius = body->shape == PhysicalEntityShape::Sphere
            ? std::max(body->halfExtents.x, 0.01f)
            : std::max(std::max(body->halfExtents.x, body->halfExtents.y),
                       body->halfExtents.z);

        for (const ActorContactView& actor : actors) {
            const ActorCollisionProfile& profile =
                ActorCollisionConfig::instance().profileFor(actor.presetId);
            const Capsule capsule = actorPairCapsuleFor(
                profile, actor.pos, actor.yaw, actor.sizeScale, false,
                actor.heightScale, actor.crouchAnchorMode);

            const glm::vec3 ab = capsule.b - capsule.a;
            const float lengthSq = glm::dot(ab, ab);
            const float t = lengthSq > 1e-6f
                ? std::clamp(glm::dot(center - capsule.a, ab) / lengthSq,
                             0.0f, 1.0f)
                : 0.0f;
            const glm::vec3 closest = capsule.a + ab * t;
            const glm::vec3 delta = closest - center;
            const float distance = glm::length(delta);
            if (distance > radius + capsule.r + kContactSlopM)
                continue;

            const glm::vec3 normal = distance > 1e-4f
                ? delta / distance
                : glm::vec3(0.0f, 0.0f, 1.0f);
            const glm::vec3 relative = body->velocity - actor.vel;
            const float speed = std::max(0.0f, glm::dot(relative, normal));
            if (speed < contact->minimumSpeedMps)
                continue;

            auto episode = std::find_if(
                state.contacts.begin(), state.contacts.end(),
                [&](const DisasterContactEpisode& e) {
                    return e.bodyEntityId == body->networkId &&
                           e.actorId == actor.id && e.actorKind == actor.kind;
                });
            const float factor = contact->contactFactorFace;
            if (episode == state.contacts.end()) {
                DisasterContactEpisode next;
                next.bodyEntityId = body->networkId;
                next.actorId = actor.id;
                next.actorKind = actor.kind;
                next.startTick = context.tick;
                next.nextDamageTick = context.tick + intervalTicks;
                next.lastSeenTick = context.tick;
                state.contacts.push_back(next);
                ++state.contactBegins;

                const float momentum = body->mass * speed;
                const float predicted =
                    std::min(contact->damageBase +
                                 contact->damageScale * momentum * factor,
                             contact->damageCap);
                logDisasterEvent(
                    "disaster.contact.begin", state.disasterId, context.tick,
                    json{{"disaster_id", state.disasterId},
                         {"body", body->networkId},
                         {"actor", actor.id},
                         {"actor_kind", actor.kind},
                         {"point", {closest.x, closest.y, closest.z}},
                         {"normal", {normal.x, normal.y, normal.z}},
                         {"speed", speed},
                         {"mass", body->mass},
                         {"momentum", momentum},
                         {"damage", (int)std::lround(predicted)},
                         {"effect", contact->effect}});
                sendWorldEffect(context, state, contact->effect, closest, normal,
                                1.0f);
                applyContactDamage(state, context, *contact, *body, actor, closest,
                                   normal, speed, factor, context.tick);
            } else {
                episode->lastSeenTick = context.tick;
                if (context.tick >= episode->nextDamageTick) {
                    episode->nextDamageTick = context.tick + intervalTicks;
                    applyContactDamage(state, context, *contact, *body, actor,
                                       closest, normal, speed, factor,
                                       episode->startTick);
                }
            }
        }
    }

    // Close every episode that was not refreshed this tick.
    for (size_t i = state.contacts.size(); i-- > 0;) {
        const DisasterContactEpisode& episode = state.contacts[i];
        if (episode.lastSeenTick == context.tick)
            continue;
        logDisasterEvent("disaster.contact.end", state.disasterId, context.tick,
                         json{{"disaster_id", state.disasterId},
                              {"body", episode.bodyEntityId},
                              {"actor", episode.actorId},
                              {"actor_kind", episode.actorKind},
                              {"duration_ticks",
                               context.tick - episode.startTick}});
        state.contacts[i] = state.contacts.back();
        state.contacts.pop_back();
    }
}

} // namespace

const DisasterPackage* disasterPrimitivesPackage(const std::string& disasterId)
{
    return DisasterCatalog::instance().find(disasterId);
}

bool disasterPrimitivesValidate(const DisasterDefinition& disaster,
                                std::string& error)
{
    error.clear();
    const DisasterPackage* package = disasterPrimitivesPackage(disaster.id);
    if (!package) {
        // Legacy inline disaster: it may still declare the wrapper-level
        // primitive list. Reject a type this build cannot execute instead of
        // silently doing nothing.
        for (const DisasterPrimitive& primitive : disaster.primitives) {
            if (primitive.type != "spawn_physics_body" &&
                primitive.type != "spawn_npc" &&
                primitive.type != "contact_damage" &&
                primitive.type != "fog" &&
                primitive.type != "cleanup" &&
                primitive.type != "luau_script") {
                error = "unsupported primitive type \"" + primitive.type +
                        "\" in inline disaster \"" + disaster.id + "\"";
                return false;
            }
        }
        return true;
    }
    DisasterPackage copy = *package;
    return disasterPackageValidate(copy, error);
}

void disasterPrimitivesBegin(MimitaNet::ServerGamemodeState& state, uint32_t tick)
{
    DisasterPrimitiveState& runtime = state.disasterPrimitives;
    runtime = DisasterPrimitiveState{};
    runtime.initialized = true;

    const DisasterPackage* package =
        disasterPrimitivesPackage(state.disaster.disasterId);
    if (!package) {
        // Legacy inline disaster (for example random_weapon_last_alive). The
        // no-op path is valid and must not block the round. Remember the round
        // identity so the auto-begin check does not re-enter every tick.
        runtime.disasterId = state.disaster.disasterId;
        runtime.startTick = tick;
        return;
    }

    runtime.active = true;
    runtime.disasterId = package->id;
    runtime.catalog = package->catalog;
    runtime.package = *package;
    runtime.startTick = tick;
    runtime.endTick = tick + (uint32_t)(package->durationSeconds * 60.0f + 0.5f);
    runtime.rng = (uint64_t)state.disaster.seed * 0x9e3779b97f4a7c15ull +
                  (uint64_t)tick * 0xbf58476d1ce4e5b9ull + 0x94d049bb133111ebull;
    if (runtime.rng == 0)
        runtime.rng = 0x9e3779b97f4a7c15ull;

    runtime.nextSpawnTick.resize(runtime.package.primitives.size(), tick);
    runtime.spawnedCount.resize(runtime.package.primitives.size(), 0);
    for (size_t i = 0; i < runtime.package.primitives.size(); ++i) {
        const DisasterPrimitiveDef& primitive = runtime.package.primitives[i];
        runtime.nextSpawnTick[i] =
            tick + (uint32_t)(primitive.startSeconds * 60.0f + 0.5f);
    }

    logDisasterEvent("disaster.package.begin", runtime.disasterId, tick,
                     json{{"disaster_id", runtime.disasterId},
                          {"catalog", runtime.catalog},
                          {"duration_ticks", runtime.endTick - runtime.startTick},
                          {"primitives", runtime.package.primitives.size()},
                          {"fog", runtime.package.environment.hasFog}},
                     StructuredLevel::Important);
}

void disasterPrimitivesTick(MimitaNet::ServerGamemodeState& state,
                            const DisasterPrimitiveContext& context)
{
    DisasterPrimitiveState& runtime = state.disasterPrimitives;

    // Self-arming lifecycle: the core owns phase transitions, so the runtime
    // begins when the replicated disaster is active and ends when it stops.
    // This keeps the call site to one tick hook and cannot fork core state.
    if (!state.disaster.configured || !state.disaster.active) {
        if (runtime.active)
            disasterPrimitivesEnd(state, context);
        return;
    }
    const uint32_t expectedStart = state.disaster.startTick != 0
        ? state.disaster.startTick : context.tick;
    if (!runtime.initialized || runtime.startTick != expectedStart ||
        runtime.disasterId != state.disaster.disasterId) {
        disasterPrimitivesBegin(state, expectedStart);
    }
    if (!runtime.active)
        return;

    const auto tickStart = std::chrono::steady_clock::now();

    // Environment block (fog) applies once at GO. A scheduled fog primitive can
    // also apply it later in the round.
    if (runtime.package.environment.hasFog && !runtime.fogSent) {
        sendEnvironment(context, runtime, true, runtime.package.environment);
        runtime.fogStartTick = context.tick;
    } else if (runtime.fogSent &&
               (runtime.lastEnvironmentTick == 0 ||
                context.tick - runtime.lastEnvironmentTick >= 60)) {
        // Late joiners and lost reliable deliveries converge within a second.
        sendEnvironment(context, runtime, true, runtime.appliedFog, false);
    }

    for (size_t i = 0; i < runtime.package.primitives.size(); ++i) {
        const DisasterPrimitiveDef& primitive = runtime.package.primitives[i];
        if (primitive.type == "contact_damage" || primitive.type == "cleanup")
            continue;
        if (context.tick < runtime.nextSpawnTick[i])
            continue;
        if (runtime.spawnedCount[i] >= primitive.count)
            continue;

        if (primitive.type == "fog") {
            DisasterEnvironment environment;
            environment.hasFog = true;
            environment.fogStartM = primitive.fogStartM;
            environment.fogEndM = primitive.fogEndM;
            environment.fogColor = primitive.fogColor;
            environment.fadeInSeconds = primitive.fadeInSeconds;
            environment.fadeOutSeconds = primitive.fadeOutSeconds;
            sendEnvironment(context, runtime, true, environment);
            runtime.fogStartTick = context.tick;
            runtime.spawnedCount[i] = primitive.count;
            continue;
        }

        const int remaining = primitive.count - runtime.spawnedCount[i];
        if (remaining <= 0)
            continue;
        if (primitive.type == "spawn_physics_body") {
            spawnPhysicalBody(state, runtime, context, primitive, (uint32_t)i);
            ++runtime.spawnedCount[i];
        } else if (primitive.type == "spawn_npc") {
            spawnNpc(state, runtime, context, primitive, (uint32_t)i);
            ++runtime.spawnedCount[i];
        }
        if (primitive.intervalSeconds > 0.0f) {
            runtime.nextSpawnTick[i] =
                context.tick +
                (uint32_t)(std::max(0.01f, primitive.intervalSeconds) * 60.0f +
                           0.5f);
        } else {
            runtime.nextSpawnTick[i] = context.tick;
        }
    }

    expireBodies(runtime, context);
    tickContacts(runtime, context);

    const double expectedMs = 8.0;
    const double elapsedMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - tickStart).count();
    static uint32_t sLastOverrunTick = 0;
    if (elapsedMs > expectedMs &&
        (sLastOverrunTick == 0 || context.tick - sLastOverrunTick >= 60)) {
        sLastOverrunTick = context.tick;
        logDisasterEvent("disaster.tick_overrun", runtime.disasterId, context.tick,
                         json{{"disaster_id", runtime.disasterId},
                              {"ms", elapsedMs},
                              {"budget_ms", expectedMs},
                              {"bodies", runtime.bodies.size()},
                              {"npcs", runtime.npcs.size()},
                              {"contacts", runtime.contacts.size()}},
                         StructuredLevel::Errors);
    }
}

void disasterPrimitivesEnd(MimitaNet::ServerGamemodeState& state,
                           const DisasterPrimitiveContext& context)
{
    DisasterPrimitiveState& runtime = state.disasterPrimitives;
    if (!runtime.active && runtime.bodies.empty() && runtime.npcs.empty() &&
        runtime.contacts.empty() && !runtime.fogSent)
        return;

    const auto start = std::chrono::steady_clock::now();

    // Close every open contact episode first so the evidence has an end.
    for (const DisasterContactEpisode& episode : runtime.contacts) {
        logDisasterEvent("disaster.contact.end", runtime.disasterId, context.tick,
                         json{{"disaster_id", runtime.disasterId},
                              {"body", episode.bodyEntityId},
                              {"actor", episode.actorId},
                              {"actor_kind", episode.actorKind},
                              {"duration_ticks", context.tick - episode.startTick},
                              {"reason", "cleanup"}});
    }
    runtime.contacts.clear();

    std::vector<uint32_t> bodyIds;
    bodyIds.reserve(runtime.bodies.size());
    for (const DisasterRuntimeBody& body : runtime.bodies)
        bodyIds.push_back(body.entityId);
    std::vector<uint32_t> npcIds;
    npcIds.reserve(runtime.npcs.size());
    for (const DisasterRuntimeNpc& npc : runtime.npcs)
        npcIds.push_back(npc.npcId);

    for (uint32_t id : bodyIds) {
        if (PhysicalEntitySystem::instance().remove(id))
            ++runtime.bodiesRemoved;
    }
    if (context.npcSystem && !npcIds.empty())
        context.npcSystem->destroySelected(npcIds);
    runtime.npcsRemoved += (uint32_t)npcIds.size();
    if (context.npcIdsAlive) {
        for (uint32_t id : npcIds)
            context.npcIdsAlive->erase(id);
    }

    if (runtime.fogSent)
        sendEnvironment(context, runtime, false, runtime.appliedFog);

    // Verify nothing survived. Force-report an orphan instead of hiding it.
    for (uint32_t id : bodyIds) {
        if (PhysicalEntitySystem::instance().find(id))
            ++runtime.orphans;
    }
    if (context.npcSystem) {
        for (uint32_t id : npcIds) {
            for (const Npc& candidate : context.npcSystem->all()) {
                if (candidate.id == id) {
                    ++runtime.orphans;
                    break;
                }
            }
        }
    }
    if (runtime.orphans > 0) {
        logDisasterEvent("disaster.primitive.orphan", runtime.disasterId,
                         context.tick,
                         json{{"disaster_id", runtime.disasterId},
                              {"orphans", runtime.orphans}},
                         StructuredLevel::Errors);
    }

    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    logDisasterEvent("disaster.cleanup.done", runtime.disasterId, context.tick,
                     json{{"disaster_id", runtime.disasterId},
                          {"removed", runtime.bodiesRemoved + runtime.npcsRemoved},
                          {"removed_bodies", runtime.bodiesRemoved},
                          {"removed_npcs", runtime.npcsRemoved},
                          {"orphans", runtime.orphans},
                          {"ms", ms}});

    runtime.active = false;
    runtime.initialized = false;
    runtime.bodies.clear();
    runtime.npcs.clear();
    runtime.contacts.clear();
    runtime.fogSent = false;
    runtime.fogApplied = false;
}

DisasterPrimitiveReport disasterPrimitivesReport(
    const MimitaNet::ServerGamemodeState& state)
{
    const DisasterPrimitiveState& runtime = state.disasterPrimitives;
    DisasterPrimitiveReport report;
    report.active = runtime.active;
    report.disasterId = runtime.disasterId;
    report.bodies = runtime.bodies.size();
    report.npcs = runtime.npcs.size();
    report.contacts = runtime.contacts.size();
    report.bodiesCreated = runtime.bodiesCreated;
    report.bodiesRemoved = runtime.bodiesRemoved;
    report.npcsCreated = runtime.npcsCreated;
    report.npcsRemoved = runtime.npcsRemoved;
    report.orphans = runtime.orphans;
    report.fogApplied = runtime.fogApplied;
    return report;
}

bool disasterPrimitivesSelfTest(std::string& report)
{
    report.clear();
    int checks = 0;
    auto check = [&](bool condition, const char* what) {
        ++checks;
        if (!condition)
            report += std::string("  FAIL: ") + what + "\n";
        return condition;
    };

    DisasterPackage package;
    package.id = "selftest";
    package.name = "Self Test";
    package.durationSeconds = 30.0f;
    DisasterPrimitiveDef body;
    body.type = "spawn_physics_body";
    body.count = 2;
    body.massKg = 1200.0f;
    body.radiusM = 2.5f;
    package.primitives.push_back(body);
    DisasterPrimitiveDef contact;
    contact.type = "contact_damage";
    contact.damageScale = 0.01f;
    package.primitives.push_back(contact);

    std::string error;
    bool ok = check(disasterPackageValidate(package, error),
                    "valid package passes validation");
    ok &= check(error.empty(), "valid package reports no error");

    DisasterPackage overBudget = package;
    overBudget.budget.maxPhysicalBodies = 1;
    error.clear();
    ok &= check(!disasterPackageValidate(overBudget, error),
                "over-budget package is rejected");
    ok &= check(error.find("budget") != std::string::npos,
                "budget rejection names the budget");

    DisasterPackage noPrimitives;
    noPrimitives.id = "empty";
    noPrimitives.name = "Empty";
    noPrimitives.durationSeconds = 30.0f;
    error.clear();
    ok &= check(!disasterPackageValidate(noPrimitives, error),
                "empty primitives rejected");

    DisasterPackage badPrimitive = package;
    badPrimitive.primitives[0].type = "script";
    error.clear();
    ok &= check(!disasterPackageValidate(badPrimitive, error),
                "unknown primitive rejected");
    ok &= check(error.find("unsupported") != std::string::npos,
                "unknown primitive error is explicit");

    DisasterPackage badDuration = package;
    badDuration.durationSeconds = 500.0f;
    error.clear();
    ok &= check(!disasterPackageValidate(badDuration, error),
                "out-of-range duration rejected");

    DisasterPackage badFactors = package;
    badFactors.primitives[1].contactFactorFace = 2.0f;
    badFactors.primitives[1].contactFactorEdge = 1.0f;
    error.clear();
    ok &= check(!disasterPackageValidate(badFactors, error),
                "contact factor ordering rejected");

    report = "  checks=" + std::to_string(checks) + "\n" + report;
    return ok;
}

} // namespace MimitaGamemode
