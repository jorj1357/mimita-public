// 09 01 2026, 00 00
/* purpose
* Owns authoritative server damage application and confirmed damage event packet creation.
* Bridges server-owned knockback into shared movement external impulse state.
* Keeps kill, death, health, and damage-confirmed replication decisions server-side.
* Filters friendly fire in team-based modes (TDM) at the authoritative damage path.
* Does NOT trust client health, ammo, score, damage, projectile hits, or knockback outcomes.
* Does NOT simulate movement frames, poll sockets, or render damage presentation.
* Does NOT let death leave active movement impulse state behind.
*/

#include "network/movement-validation-types.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/schema/packet-ids.h"
#include "network/server.h"
#include "network/server-gamemode.h"
#include "entities/actor-body.h"
#include "gamemode/gamemode.h"
#include "config/networking-config.h"
#include "persistence/persistence-emit.h"
#include "combat/weapon-registry.h"
#include "network/network-weapons.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <cstdio>

namespace MimitaNet {

static bool destructibleBodyPartsEnabled()
{
    const ServerGamemodeState& state = serverGamemodeState();
    return GamemodeRegistry::instance().get(state.matchMode)
        .features.destructibleBodyParts;
}

static const char* damageSourceName(ServerDamageSource source)
{
    switch (source)
    {
    case ServerDamageSource::Hitscan: return "hitscan";
    case ServerDamageSource::Melee: return "melee";
    case ServerDamageSource::PhysicalContact: return "physical_contact";
    case ServerDamageSource::RocketExplosion: return "rocket_explosion";
    case ServerDamageSource::GrenadeExplosion: return "grenade_explosion";
    case ServerDamageSource::Environment: return "environment";
    default: return "unknown";
    }
}

static uint8_t damageConfirmedSource(ServerDamageSource source)
{
    switch (source)
    {
    case ServerDamageSource::Hitscan: return DAMAGE_CONFIRMED_HITSCAN;
    case ServerDamageSource::Melee: return DAMAGE_CONFIRMED_MELEE;
    case ServerDamageSource::PhysicalContact: return DAMAGE_CONFIRMED_PHYSICAL_CONTACT;
    case ServerDamageSource::RocketExplosion: return DAMAGE_CONFIRMED_ROCKET_EXPLOSION;
    case ServerDamageSource::GrenadeExplosion: return DAMAGE_CONFIRMED_GRENADE_EXPLOSION;
    case ServerDamageSource::Environment: return DAMAGE_CONFIRMED_ENVIRONMENT;
    default: return 0;
    }
}

ServerActorRef findServerActor(uint32_t actorId,
                               ServerActorKind actorKind,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    ServerActorRef ref;
    ref.id = actorId;
    ref.kind = actorKind;
    if (actorKind == ServerActorKind::Npc) {
        auto it = npcs.find(actorId);
        if (it != npcs.end()) ref.npc = &it->second;
    } else {
        auto it = players.find(actorId);
        if (it != players.end()) ref.player = &it->second;
    }
    return ref;
}

static ServerDamageResult applyPlayerDamageLegacy(
    std::unordered_map<uint32_t, ServerPlayer>& players,
    ServerPlayer& target,
    uint32_t attackerPlayerId,
    int attackerTeamOverride,
    bool attackerIsNpc,
    int damage,
    const glm::vec3& knockback,
    ServerDamageSource source,
    ActorBodyPart bodyPart,
    uint64_t correlationId = 0,
    const std::string& damageId = std::string(),
    const std::string& toolId = std::string(),
    const std::string& actionId = std::string())
{
    ServerDamageResult result;
    result.healthBefore = target.health;
    result.healthAfter = target.health;

    int attackerTeam = attackerTeamOverride;
    if (attackerTeam < 0)
    {
        const ServerGamemodeState& mode = serverGamemodeState();
        auto attackerIt = players.find(attackerPlayerId);
        attackerTeam = attackerIt != players.end()
            ? attackerIt->second.matchTeam : -1;
        if (attackerTeam < 0)
        {
            auto rosterIt = mode.matchTeams.find(attackerPlayerId);
            if (rosterIt != mode.matchTeams.end()) attackerTeam = rosterIt->second;
        }
    }
    const ServerGamemodeState& mode = serverGamemodeState();
    int targetTeam = target.matchTeam;
    if (targetTeam < 0)
    {
        auto rosterIt = mode.matchTeams.find(target.id);
        if (rosterIt != mode.matchTeams.end()) targetTeam = rosterIt->second;
    }

    if (target.dead || target.downed || damage <= 0)
    {
        DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s accepted=0 "
            "reason=%s damage=%d health=%d",
            target.id, attackerPlayerId, damageSourceName(source),
            target.dead ? "target-dead" : "non-positive-damage",
            damage, target.health);
        return result;
    }

    // Disconnected/reconnecting players take no damage: someone who crashed or
    // froze should not die while offline. Their body is frozen and invulnerable
    // for the reconnect grace window.
    // TODO(anti-cheat): a client could drop packets to dodge damage. Honest-play
    // assumption for now; revisit with server-side movement/DPS accounting.
    if (target.connectionStale)
    {
        DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s accepted=0 "
            "reason=target-reconnecting damage=%d health=%d",
            target.id, attackerPlayerId, damageSourceName(source), damage, target.health);
        return result;
    }

    if (target.teleportInvulnerabilityTicks > 0)
    {
        target.health = target.maxHealth > 0 ? target.maxHealth : serverMaxHp();
        DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s accepted=0 "
            "reason=teleport-invulnerability ticks=%u health=%d",
            target.id, attackerPlayerId, damageSourceName(source),
            (unsigned)target.teleportInvulnerabilityTicks, target.health);
        return result;
    }

    // Melee 60-tick spawn protection: block damage/knockback immediately after
    // a respawn, then end it on schedule (serverMeleeActorProtected reads the
    // authoritative server tick).
    if (serverMeleeActorProtected(target.id))
    {
        target.health = target.maxHealth > 0 ? target.maxHealth : serverMaxHp();
        DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s accepted=0 "
            "reason=melee-spawn-protection health=%d",
            target.id, attackerPlayerId, damageSourceName(source), target.health);
        return result;
    }

    // Team-based friendly fire filtering: teammates cannot damage each other.
    // Use the gamemode roster as the authoritative fallback because a player
    // mirror can briefly have matchTeam == -1 while the roster already knows
    // the assignment. Self-damage remains allowed for rocket jumping.
    if (!serverFriendlyFireEnabled() && (attackerIsNpc || attackerPlayerId != target.id))
    {
        if (attackerTeam >= 0 && targetTeam >= 0 && attackerTeam == targetTeam)
        {
            DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s accepted=0 "
                "reason=friendly-fire teams=%d damage=%d health=%d",
                target.id, attackerPlayerId, damageSourceName(source),
                targetTeam, damage, target.health);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.damage.rejected", std::to_string(target.id),
                "same-team damage blocked", 0,
                {{"attacker_id", attackerPlayerId},
                 {"attacker_type", attackerIsNpc ? "npc" : (attackerPlayerId == 0 ? "world" : "player")},
                 {"target_actor_id", target.id},
                 {"target_actor_type", "player"},
                 {"attacker_team", attackerTeam},
                 {"target_team", targetTeam},
                 {"source", damageSourceName(source)},
                 {"damage_requested", damage},
                 {"friendly_fire", false}} ,
                __FILE__, __LINE__, __FUNCTION__);
            return result;
        }
    }

    const double damageLimit = NetworkingConfig::instance().data().combat.maxAuthoritativeDamage;
    const int clampedDamage = std::max(1,
        (int)std::min<double>(damage, damageLimit));
    target.health = std::max(0, target.health - clampedDamage);
    result.damageApplied = clampedDamage;
    if (bodyPart == ActorBodyPart::Unknown)
        bodyPart = ActorBodyPart::Torso;
    const bool bodyPartsEnabled = destructibleBodyPartsEnabled();
    result.partHealthBefore = target.body.health(bodyPart);
    const bool partDestroyed = bodyPartsEnabled &&
        target.body.applyDamage(bodyPart, clampedDamage);
    if (bodyPartsEnabled && !ActorBodyConfig::instance().goreMode2() &&
        partDestroyed && target.body.lethalPartDestroyed())
        target.health = 0;
    result.bodyPart = bodyPart;
    result.partHealthAfter = target.body.health(bodyPart);
    result.partDestroyed = partDestroyed;
    target.vel += knockback;
    recordServerMovementExternalImpulse(target, knockback);
    result.applied = true;
    result.healthAfter = target.health;
    target.combatWindow.damageTaken += (double)clampedDamage;
    if (attackerPlayerId != 0 && !attackerIsNpc)
    {
        auto attackerIt = players.find(attackerPlayerId);
        if (attackerIt != players.end() &&
            attackerIt->second.id != target.id)
            attackerIt->second.combatWindow.damageDealt +=
                (double)clampedDamage;
    }
    {
        ServerGamemodeState& mode = serverGamemodeState();
        if (mode.zombieTower && !attackerIsNpc && attackerPlayerId != target.id) {
            auto& stats = mode.ztStats[attackerPlayerId];
            stats.damageDealt += (uint64_t)clampedDamage;
            if (stats.name.empty()) {
                auto attackerIt = players.find(attackerPlayerId);
                if (attackerIt != players.end()) stats.name = attackerIt->second.name;
            }
        }
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "server.damage.applied", std::to_string(target.id),
        "authoritative server damage changed health", 0,
        { {"attacker_id", attackerPlayerId},
          {"attacker_type", attackerIsNpc ? "npc" : (attackerPlayerId == 0 ? "world" : "player")},
          {"attacker_team", attackerTeam}, {"target_actor_id", target.id},
          {"target_actor_type", "player"}, {"target_name", target.name},
          {"target_team", targetTeam},
          {"request_id", correlationId},
          {"damage_requested", damage}, {"damage_applied", clampedDamage},
          {"health_before", result.healthBefore}, {"health_after", result.healthAfter},
          {"dead_before", false}, {"dead_after", target.health <= 0},
          {"killed", target.health <= 0}, {"source", damageSourceName(source)},
          {"body_part", actorBodyPartName(result.bodyPart)},
          {"region", result.bodyPart == ActorBodyPart::Head ? "head" : "body"},
          {"damage_id", damageId}, {"tool_id", toolId}, {"action_id", actionId},
          {"part_health_before", result.partHealthBefore},
          {"part_health_after", result.partHealthAfter},
          {"part_gore_damage", target.body.goreDamage(result.bodyPart)},
          {"gore_mode", ActorBodyConfig::instance().goreMode},
          {"layer_after", (int)target.body.layer(result.bodyPart)},
          {"part_destroyed", result.partDestroyed},
          {"spawn_generation", target.spawnGeneration},
          {"position", {target.pos.x, target.pos.y, target.pos.z}},
          {"knockback", {knockback.x, knockback.y, knockback.z}} },
        __FILE__, __LINE__, __FUNCTION__);

    if (target.health == 0)
    {
        ServerGamemodeState& mode = serverGamemodeState();
        int targetTeam = target.matchTeam;
        if (targetTeam < 0) {
            auto it = mode.matchTeams.find(target.id);
            if (it != mode.matchTeams.end()) targetTeam = it->second;
        }
        if (mode.zombieTower && targetTeam == 0 && !target.downed)
        {
            target.downed = true;
            target.downedHealth = 100.0f;
            target.reviveProgress = 0.0f;
            target.health = 0;
            target.respawnSeconds = -1.0f;
            target.vel = glm::vec3(0.0f);
            target.movement.movementEnabled = false;
            target.movement.baseVelocity = glm::vec3(0.0f);
            target.movement.externalImpulse = glm::vec3(0.0f);
            target.attackQueued = false;
            result.killed = false;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "zombie_tower.actor-downed", std::to_string(target.id),
                "human-team actor entered downed state", 0,
                {{"attacker_id", attackerPlayerId}, {"target_actor_id", target.id},
                 {"target_name", target.name}, {"target_team", targetTeam},
                 {"health_before", result.healthBefore}, {"source", damageSourceName(source)}},
                __FILE__, __LINE__, __FUNCTION__);
            return result;
        }
        target.dead = true;
        serverConsumeNpcWaveLife(target.id);
        // Honor the active gamemode's respawn rule. One-life modes set a
        // negative timer so the respawn pump never revives the actor and the
        // match state advances it to Spectating.
        const bool respawnAllowed = serverPlayerRespawnsEnabled(target.id);
        target.respawnSeconds = respawnAllowed ? serverActorRespawnSeconds(target.id) : -1.0f;
        target.vel = glm::vec3(0.0f);
        target.movement.movementEnabled = false;
        target.movement.baseVelocity = glm::vec3(0.0f);
        target.movement.externalImpulse = glm::vec3(0.0f);
        target.attackQueued = false;
        target.deaths += 1;
        // Clear NPC damage tracking on death so it doesn't carry over to next life
        target.lastNpcDamageSourceId = 0;
        target.lastNpcDamageTick = 0;
        // Kill credit, heal, persistence, and the killfeed are owned by
        // serverGamemodeRecordKill so there is one authoritative kill owner.
        result.killed = true;

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.death.transition", std::to_string(target.id),
            "authoritative server actor transitioned alive to dead", 0,
            { {"attacker_id", attackerPlayerId}, {"target_actor_id", target.id},
              {"target_name", target.name}, {"target_team", target.matchTeam},
              {"health_before", result.healthBefore}, {"health_after", result.healthAfter},
              {"damage_applied", clampedDamage}, {"source", damageSourceName(source)},
              {"spawn_generation", target.spawnGeneration},
              {"respawn_allowed", respawnAllowed},
              {"npc_waves", serverGamemodeState().npcWaves},
              {"wave", serverGamemodeState().waveNumber},
              {"wave_lives_remaining", serverGamemodeState().waveLivesRemaining},
              {"position", {target.pos.x, target.pos.y, target.pos.z}},
              {"respawn_seconds", target.respawnSeconds} },
            __FILE__, __LINE__, __FUNCTION__);
    }

    DBG(Network, "SERVER DAMAGE target=%u attacker=%u source=%s damage=%d "
        "healthBefore=%d healthAfter=%d killed=%d knockback=(%.2f,%.2f,%.2f)",
        target.id, attackerPlayerId, damageSourceName(source), clampedDamage,
        result.healthBefore, result.healthAfter, (int)result.killed,
        knockback.x, knockback.y, knockback.z);
    return result;
}

static ActorBodyPart classifyPlayerBodyPart(const ServerPlayer& target,
                                             const glm::vec3& point)
{
    if (const auto* tpl = standardPlayerBodyTemplate())
    {
        const float c = std::cos(target.yaw);
        const float s = std::sin(target.yaw);
        for (const auto& part : *tpl)
        {
            if (part.actorPart != 0xFF &&
                target.body.destroyed((ActorBodyPart)part.actorPart))
                continue;
            const glm::vec3 offset(part.offset.x * c - part.offset.y * s,
                                   part.offset.x * s + part.offset.y * c,
                                   part.offset.z);
            const glm::vec3 center = target.pos + offset;
            if (point.x >= center.x - part.half.x && point.x <= center.x + part.half.x &&
                point.y >= center.y - part.half.y && point.y <= center.y + part.half.y &&
                point.z >= center.z - part.half.z && point.z <= center.z + part.half.z)
                return (ActorBodyPart)part.actorPart;
        }
    }
    return ActorBodyPart::Torso;
}

static ActorBodyPart classifyNpcBodyPart(const ServerNpc& target,
                                          const glm::vec3& point)
{
    for (uint8_t i = 0; i < target.bodyPartCount && i < target.bodyParts.size(); ++i)
    {
        const ServerNpcBodyPartSample& part = target.bodyParts[i];
        if (part.actorPart != 0xFF &&
            target.body.destroyed((ActorBodyPart)part.actorPart))
            continue;
        if (point.x >= part.cx - part.hx && point.x <= part.cx + part.hx &&
            point.y >= part.cy - part.hy && point.y <= part.cy + part.hy &&
            point.z >= part.cz - part.hz && point.z <= part.cz + part.hz)
            return (ActorBodyPart)part.actorPart;
    }
    // Arcade NPCs have no collision body parts. Classify damage from the shared
    // limb template so every actor still gets head/torso/limb hit zones without
    // paying for body-part collision.
    if (const auto* tpl = standardPlayerBodyTemplate())
    {
        const float scale = target.sizeScale > 0.0f ? target.sizeScale : 1.0f;
        const float c = std::cos(target.yaw);
        const float s = std::sin(target.yaw);
        for (const auto& part : *tpl)
        {
            if (part.actorPart != 0xFF &&
                target.body.destroyed((ActorBodyPart)part.actorPart))
                continue;
            const glm::vec3 offset(part.offset.x * c - part.offset.y * s,
                                   part.offset.x * s + part.offset.y * c,
                                   part.offset.z);
            const glm::vec3 center = target.pos + offset * scale;
            const glm::vec3 half = part.half * scale;
            if (point.x >= center.x - half.x && point.x <= center.x + half.x &&
                point.y >= center.y - half.y && point.y <= center.y + half.y &&
                point.z >= center.z - half.z && point.z <= center.z + half.z)
                return (ActorBodyPart)part.actorPart;
        }
    }
    return ActorBodyPart::Torso;
}

ServerDamageResult applyActorDamage(
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    const ServerActorDamageRequest& request)
{
    ServerDamageResult result;
    result.eventId = request.eventId;
    result.correlationId = request.correlationId;

    const ServerActorRef victim = findServerActor(
        request.victim.id, request.victim.kind, players, npcs);
    if ((victim.kind == ServerActorKind::Player && !victim.player) ||
        (victim.kind == ServerActorKind::Npc && !victim.npc)) {
        result.rejectionReason = "victim-not-found";
        Debug::log(Debug::Category::Networking,
            "[ACTOR_DAMAGE_REJECTED] victim=%u kind=%u reason=%s event=%u\n",
            request.victim.id, (unsigned)request.victim.kind,
            result.rejectionReason.c_str(), request.eventId);
        return result;
    }

    const ServerActorRef attacker = findServerActor(
        request.attacker.id, request.attacker.kind, players, npcs);
    if ((request.attacker.kind == ServerActorKind::Player && !attacker.player) ||
        (request.attacker.kind == ServerActorKind::Npc && !attacker.npc)) {
        result.rejectionReason = "attacker-not-found";
        Debug::log(Debug::Category::Networking,
            "[ACTOR_DAMAGE_REJECTED] attacker=%u kind=%u reason=%s event=%u\n",
            request.attacker.id, (unsigned)request.attacker.kind,
            result.rejectionReason.c_str(), request.eventId);
        return result;
    }

    Debug::log(Debug::Category::Networking,
        "[ACTOR_DAMAGE_BEGIN] attacker=%u victim=%u damage=%d event=%u tick=%u\n",
        request.attacker.id, request.victim.id, request.damage,
        request.eventId, request.serverTick);
    ActorBodyPart bodyPart = request.bodyPart;
    if (bodyPart == ActorBodyPart::Unknown &&
        glm::length(request.hitPoint) > 0.0001f)
    {
        bodyPart = request.victim.kind == ServerActorKind::Npc
            ? classifyNpcBodyPart(*victim.npc, request.hitPoint)
            : classifyPlayerBodyPart(*victim.player, request.hitPoint);
    }
    int attackerTeam = attacker.player ? attacker.player->matchTeam
        : attacker.npc->matchTeam;
    if (attackerTeam < 0)
    {
        const auto teamIt = serverGamemodeState().matchTeams.find(attacker.id);
        if (teamIt != serverGamemodeState().matchTeams.end())
            attackerTeam = teamIt->second;
    }

    if (victim.kind == ServerActorKind::Npc)
    {
        ServerNpc& target = *victim.npc;
        result.healthBefore = target.health;
        result.healthAfter = target.health;
        if (target.health <= 0 || request.damage <= 0)
        {
            result.rejectionReason = target.health <= 0 ? "target-dead" : "non-positive-damage";
            return result;
        }

        int targetTeam = target.matchTeam;
        if (targetTeam < 0)
        {
            const auto teamIt = serverGamemodeState().matchTeams.find(target.entityId);
            if (teamIt != serverGamemodeState().matchTeams.end())
                targetTeam = teamIt->second;
        }
        if (!serverFriendlyFireEnabled() &&
            (attacker.kind != ServerActorKind::Npc || attacker.id != target.entityId) &&
            attackerTeam >= 0 && targetTeam >= 0 && attackerTeam == targetTeam)
        {
            result.rejectionReason = "friendly-fire";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.damage.rejected", std::to_string(target.entityId),
                "same-team actor damage blocked", request.serverTick,
                {{"attacker_id", attacker.id},
                 {"attacker_type", attacker.kind == ServerActorKind::Npc ? "npc" : "player"},
                 {"attacker_team", attackerTeam}, {"target_actor_id", target.entityId},
                 {"target_actor_type", "npc"}, {"target_team", targetTeam},
                 {"source", damageSourceName(request.source)},
                 {"damage_requested", request.damage}, {"friendly_fire", false}},
                __FILE__, __LINE__, __FUNCTION__);
            return result;
        }

        // Generic retaliation: an actor that damages this team becomes that
        // team's next stale-priority focus candidate. The rule is the same for
        // human and NPC attackers; there is no human-specific priority.
        if ((targetTeam == 0 || targetTeam == 1) && attacker.id != 0) {
            ServerGamemodeState& mode = serverGamemodeState();
            TeamBrain& victimBrain = targetTeam == 0
                ? mode.teamBrainA
                : mode.teamBrainB;
            victimBrain.state().lastTargetedTick[attacker.id] = 0u;
            // Personal retaliation: this exact NPC turns on its attacker on the
            // next NPC tick, independent of squad focus. The window is 5 s.
            mode.pendingNpcRetaliation[target.entityId] = {
                attacker.id, request.serverTick + 300u};
        }

        const double damageLimit = NetworkingConfig::instance().data().combat.maxAuthoritativeDamage;
        const int appliedDamage = std::max(1,
            (int)std::min<double>(request.damage, damageLimit));
        target.health = std::max(0, target.health - appliedDamage);
        target.knockbackImpulse += request.knockback;
        // R-REWARD-SHARE-01: the one ledger hook for shared contact damage.
        if (attacker.player && appliedDamage > 0)
            serverRecordNpcDamageContribution(target.entityId,
                target.transformEpoch, attacker.player->id, appliedDamage);
        if (attacker.player)
            attacker.player->combatWindow.damageDealt += (double)appliedDamage;
        ActorBodyPart part = bodyPart;
        if (part == ActorBodyPart::Unknown)
            part = ActorBodyPart::Torso;
        const bool bodyPartsEnabled = destructibleBodyPartsEnabled();
        result.partHealthBefore = target.body.health(part);
        const bool partDestroyed = bodyPartsEnabled &&
            target.body.applyDamage(part, appliedDamage);
        if (bodyPartsEnabled && !ActorBodyConfig::instance().goreMode2() &&
            partDestroyed && target.body.lethalPartDestroyed())
            target.health = 0;
        result.bodyPart = part;
        result.partHealthAfter = target.body.health(part);
        result.partDestroyed = partDestroyed;
        result.applied = true;
        result.damageApplied = appliedDamage;
        result.healthAfter = target.health;
        result.killed = target.health == 0;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.damage.applied", std::to_string(target.entityId),
            "authoritative actor damage changed NPC health", request.serverTick,
            {{"attacker_id", attacker.id},
             {"attacker_type", attacker.kind == ServerActorKind::Npc ? "npc" : "player"},
             {"attacker_team", attackerTeam}, {"target_actor_id", target.entityId},
             {"target_actor_type", "npc"}, {"target_team", targetTeam},
             {"damage_requested", request.damage}, {"damage_applied", appliedDamage},
             {"health_before", result.healthBefore}, {"health_after", result.healthAfter},
             {"killed", result.killed}, {"source", damageSourceName(request.source)},
             {"body_part", actorBodyPartName(result.bodyPart)},
             {"region", result.bodyPart == ActorBodyPart::Head ? "head" : "body"},
             {"damage_id", request.damageId}, {"tool_id", request.toolId},
             {"action_id", request.actionId},
             {"part_health_before", result.partHealthBefore},
             {"part_health_after", result.partHealthAfter},
             {"part_gore_damage", target.body.goreDamage(result.bodyPart)},
             {"gore_mode", ActorBodyConfig::instance().goreMode},
             {"layer_after", (int)target.body.layer(result.bodyPart)},
             {"part_destroyed", result.partDestroyed},
             {"knockback", {request.knockback.x, request.knockback.y, request.knockback.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        result.eventId = request.eventId;
        result.correlationId = request.correlationId;
        // Luau `combat.on_hit` feed: presentation reads the confirmed result;
        // damage authority stays here.
        {
            ServerGamemodeState::ConfirmedHitRecord hit;
            hit.attackerId = attacker.id;
            hit.attackerType = attacker.kind == ServerActorKind::Npc
                ? ENTITY_NPC : ENTITY_PLAYER;
            hit.victimId = target.entityId;
            hit.victimType = ENTITY_NPC;
            hit.damage = appliedDamage;
            hit.healthBefore = result.healthBefore;
            hit.healthAfter = result.healthAfter;
            hit.killed = result.killed;
            hit.bodyPart = static_cast<uint8_t>(result.bodyPart);
            hit.hitX = request.hitPoint.x;
            hit.hitY = request.hitPoint.y;
            hit.hitZ = request.hitPoint.z;
            hit.tick = request.serverTick;
            serverRecordConfirmedHit(hit);
        }
        return result;
    }

    result = applyPlayerDamageLegacy(players, *victim.player,
                                     attacker.id, attackerTeam,
                                     attacker.kind == ServerActorKind::Npc,
                                     request.damage,
                                     request.knockback, request.source,
                                     bodyPart, request.correlationId,
                                     request.damageId, request.toolId,
                                     request.actionId);
    if (result.applied && !result.killed && attacker.kind == ServerActorKind::Npc) {
        victim.player->lastNpcDamageSourceId = attacker.id;
        victim.player->lastNpcDamageTick = request.serverTick;
    }
    result.eventId = request.eventId;
    result.correlationId = request.correlationId;
    if (result.applied) {
        ServerGamemodeState::ConfirmedHitRecord hit;
        hit.attackerId = attacker.id;
        hit.attackerType = attacker.kind == ServerActorKind::Npc
            ? ENTITY_NPC : ENTITY_PLAYER;
        hit.victimId = victim.player->id;
        hit.victimType = ENTITY_PLAYER;
        hit.damage = result.healthBefore - result.healthAfter;
        hit.healthBefore = result.healthBefore;
        hit.healthAfter = result.healthAfter;
        hit.killed = result.killed;
        hit.bodyPart = static_cast<uint8_t>(result.bodyPart);
        hit.hitX = request.hitPoint.x;
        hit.hitY = request.hitPoint.y;
        hit.hitZ = request.hitPoint.z;
        hit.tick = request.serverTick;
        serverRecordConfirmedHit(hit);
    }
    Debug::log(Debug::Category::Networking,
        "[ACTOR_DAMAGE_APPLIED] attacker=%u victim=%u applied=%d killed=%d health=%d->%d event=%u\n",
        request.attacker.id, request.victim.id, (int)result.applied,
        (int)result.killed, result.healthBefore, result.healthAfter,
        request.eventId);
    return result;
}

ServerDamageResult applyServerDamage(std::unordered_map<uint32_t, ServerPlayer>& players,
                                     ServerPlayer& target,
                                     uint32_t attackerPlayerId,
                                     int damage,
                                     const glm::vec3& knockback,
                                     ServerDamageSource source,
                                     ActorBodyPart bodyPart,
                                     const glm::vec3& hitPoint)
{
    // Compatibility wrapper for existing callers. Player-to-player damage
    // now crosses the shared actor boundary; NPC callers retain their legacy
    // behavior until their migration phase supplies the NPC registry.
    if (attackerPlayerId != 0) {
        std::unordered_map<uint32_t, ServerNpc> noNpcs;
        ServerActorDamageRequest request;
        request.attacker = {attackerPlayerId, ServerActorKind::Player, nullptr, nullptr};
        request.victim = {target.id, ServerActorKind::Player, nullptr, nullptr};
        request.damage = damage;
        request.knockback = knockback;
        request.source = source;
        request.bodyPart = bodyPart;
        request.hitPoint = hitPoint;
        return applyActorDamage(players, noNpcs, request);
    }
    return applyPlayerDamageLegacy(players, target, attackerPlayerId, -1, false,
                                   damage, knockback, source, bodyPart);
}

ReliableGameplayEventQueueResult queueServerDamageConfirmedEvent(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    uint32_t attackerPlayerId,
    const ServerPlayer& target,
    int damage,
    const ServerDamageResult& result,
    const glm::vec3& hit,
    const glm::vec3& normal,
    const glm::vec3& knockback,
    ServerDamageSource source,
    uint8_t weapon,
    uint32_t causeSerial,
    uint32_t projectileId,
    uint32_t attackerNpcId,
    const std::string& weaponDefId,
    float contactForce)
{
    if (!result.applied)
        return ReliableGameplayEventQueueResult::Queued;

    DamageConfirmedEventPacket event{};
    event.header.type = PACKET_DAMAGE_CONFIRMED_EVENT;
    event.header.tick = tick;
    event.header.playerId = attackerPlayerId;
    event.eventId = nextReliableGameplayEventId();
    event.eventSessionId = serverReliableEventSessionId();
    event.attackerPlayerId = attackerNpcId != 0 ? attackerNpcId : attackerPlayerId;
    event.attackerEntityType = attackerNpcId != 0 ? ENTITY_NPC : ENTITY_PLAYER;
    event.targetPlayerId = target.id;
    event.causeSerial = causeSerial;
    event.projectileId = projectileId;
    auto attackerIt = players.find(attackerPlayerId);
    event.attackerSpawnGeneration = attackerIt != players.end()
        ? attackerIt->second.spawnGeneration : 0;
    event.targetSpawnGeneration = target.spawnGeneration;
    event.damage = damage;
    event.healthBefore = result.healthBefore;
    event.healthAfter = result.healthAfter;
    event.source = damageConfirmedSource(source);
    event.weapon = weapon;
    event.bodyPart = (uint8_t)result.bodyPart;
    event.partHealthBefore = result.partHealthBefore;
    event.partHealthAfter = result.partHealthAfter;
    event.partDestroyed = result.partDestroyed ? 1 : 0;
    event.contactForce = contactForce;
    event.weaponDefNetworkId = weaponDefId.empty() ? 0 : weaponDefNetworkIdFor(weaponDefId);
    event.killed = result.killed ? 1 : 0;
    event.hitX = hit.x;
    event.hitY = hit.y;
    event.hitZ = hit.z;
    event.normalX = normal.x;
    event.normalY = normal.y;
    event.normalZ = normal.z;
    event.knockX = knockback.x;
    event.knockY = knockback.y;
    event.knockZ = knockback.z;
    if (result.killed)
    {
        // NPC damage attribution: if the victim was recently damaged by an NPC,
        // attribute the kill to the NPC even if the final blow was ownerless or
        // self-inflicted (e.g. rocket splash). 120 ticks = 2 seconds window.
        uint32_t effectiveAttackerNpcId = attackerNpcId;
        uint32_t effectiveAttackerPlayerId = attackerPlayerId;
        const bool hasRealPlayerAttacker =
            effectiveAttackerPlayerId != 0 && effectiveAttackerPlayerId != target.id;
        if (effectiveAttackerNpcId == 0 && !hasRealPlayerAttacker &&
            target.lastNpcDamageSourceId != 0 &&
            (tick - target.lastNpcDamageTick) <= 120)
        {
            effectiveAttackerNpcId = target.lastNpcDamageSourceId;
            effectiveAttackerPlayerId = 0;
            DBG(Network,
                "NPC_KILL_REATTRIBUTION victim=%u originalAttacker=%u npcAttacker=%u "
                "npcDamageTick=%u currentTick=%u window=%u",
                target.id, attackerPlayerId, effectiveAttackerNpcId,
                target.lastNpcDamageTick, tick, tick - target.lastNpcDamageTick);
        }

        std::string weaponId = weaponDefId.empty()
            ? std::string(networkWeaponTypeName(weapon)) : weaponDefId;
        std::string weaponDisplayName = weaponId;
        if (const WeaponDefinition* definition = WeaponRegistry::instance().get(weaponId))
            weaponDisplayName = definition->displayName.empty()
                ? definition->id : definition->displayName;
        if (effectiveAttackerNpcId != 0)
        {
            serverGamemodeRecordKill(sock, players, nullptr,
                effectiveAttackerNpcId, ENTITY_NPC, target.id, ENTITY_PLAYER,
                weaponId, weaponDisplayName, event.eventId,
                hit, target.pos, tick, totalPacketsOut);
            event.attackerPlayerId = effectiveAttackerNpcId;
            event.attackerEntityType = ENTITY_NPC;
            DBG(Network,
                "KILL_EVENT_ENQUEUE type=NPC_KILLS_PLAYER killerNpcId=%u victimPlayerId=%u "
                "weaponId=\"%s\" weaponDisplay=\"%s\" eventId=%u tick=%u",
                effectiveAttackerNpcId, target.id,
                weaponId, weaponDisplayName.c_str(),
                event.eventId, tick);
        }
        else if (effectiveAttackerPlayerId != 0)
        {
            glm::vec3 killerPos = target.pos;
            auto killerIt = players.find(effectiveAttackerPlayerId);
            if (killerIt != players.end()) killerPos = killerIt->second.pos;
            serverGamemodeRecordKill(sock, players, nullptr,
                effectiveAttackerPlayerId, ENTITY_PLAYER, target.id, ENTITY_PLAYER,
                weaponId, weaponDisplayName, event.eventId,
                killerPos, target.pos, tick, totalPacketsOut);
            DBG(Network,
                "KILL_EVENT_ENQUEUE type=PLAYER_KILLS_PLAYER killerPlayerId=%u victimPlayerId=%u "
                "weaponId=\"%s\" weaponDisplay=\"%s\" eventId=%u tick=%u",
                effectiveAttackerPlayerId, target.id,
                weaponId, weaponDisplayName.c_str(),
                event.eventId, tick);
        }
    }
    return queueReliableGameplayEventToAll(
        sock, players, &event, sizeof(event), event.eventId,
        event.eventSessionId, totalPacketsOut);
}

} // namespace MimitaNet
