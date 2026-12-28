#include "entities/player.h"
#include "npc/npc-spawn-config.h"
#include "entities/player-geometry.h"
#include "network/multiplayer-context.h"
#include "combat/death-system.h"
#include "game/resident-state-module.h"
#include "combat/weapon-runtime.h"
#include "config/ragdoll-death-config.h"
#include "config/spawn-velocity-config.h"
#include "game/spawn-utils.h"


#include <algorithm>
#include <chrono>
#include <cmath>
#include <nlohmann/json.hpp>

#include "config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"
#include "perf/perf-frame.h"
#include "debug/debug-visuals.h"
#include "debug/transform-debug.h"
#include "debug/gl-debug.h"
#include "camera.h"
#include "audio/audio.h"
#include "input/input-state.h"
#include "npc/npc.h"
#include "physics/physics-mini.h"
#include "physics/movement/physics-collision.h"
#include "render/render-player.h"
#include "renderer/renderer.h"
#include "replay/replay.h"
#include "world/world.h"
#include "game/duel.h"
#include "duel/duel-queue.h"
#include "network/community-match-client.h"
#include "game/spawn-utils.h"
#include "game/spawn-override.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "ragdoll/ragdoll-mode.h"
#include "terminal/terminal-state.h"
#include "killfeed/killfeed.h"

extern DuelManager gDuelManager;

extern Renderer* gRenderer;

namespace {
constexpr float RESPAWN_SECONDS = 0.01f;  // instant respawn: next update tick

void emitLifecycleEvent(const char* type,
                        const Player& actor,
                        const std::string& actorId,
                        const std::string& otherActorId)
{
    ReplayEffectEvent event;
    event.type = type;
    event.position = actor.pos;
    event.direction = actor.vel;
    event.sourceActorId = otherActorId;
    event.targetActorId = actorId;
    captureReplayEffect(event);
}
}

DeathSystem& DeathSystem::instance()
{
    static DeathSystem system;
    return system;
}

void DeathSystem::healKillerToFull(Player& player, const std::string& killerName)
{
    const int newHp = DevOverrides::healthOverrideEnabled
        ? DevOverrides::healthOverrideValue
        : player.maxHp;
    const int healed = newHp - player.currentHp;
    if (healed <= 0)
        return;
    player.currentHp = newHp;
    HitEffects::spawnHealthGainedEffect(player.pos);
    EffectPartSystem::instance().spawnDamage(player.pos, killerName, -healed);
}

bool DeathSystem::kill(
    Player& victim,
    const std::string& actorId,
    const std::string& actorType,
    const std::string& killer,
    const glm::vec3& shotDirection,
    float lethalForce)
{
    MIMITA_PERF_SCOPE("DeathSystem::Kill");
    using clock = std::chrono::steady_clock;
    auto tStart = clock::now();
    perfSetCorrelation(actorId.c_str());

    const uint32_t eventTick = static_cast<uint32_t>(victim.movementSimulationTick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Ragdoll, StructuredLevel::Important,
        "death.kill.enter", actorId, "death kill path entered", eventTick,
        { {"actor_id", actorId}, {"actor_type", actorType},
          {"killer", killer}, {"health_before", victim.currentHp},
          {"last_damaged_by", victim.lastDamagedBy},
          {"killed_by_before", victim.killedBy},
          {"killed_by_weapon", victim.killedByWeapon},
          {"position", {victim.pos.x, victim.pos.y, victim.pos.z}},
          {"lethal_force", lethalForce},
          {"already_dead", victim.dead},
          {"network_death_presented", victim.networkDeathPresented},
          {"physical_part_count", victim.geometry().physicalBody.parts.size()},
          {"physical_mesh_count", victim.geometry().physicalBody.partMeshes.size()} },
        __FILE__, __LINE__, __FUNCTION__);

    if (victim.dead) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "death.kill.suppressed", actorId, "victim already dead", eventTick,
            { {"actor_id", actorId}, {"reason", "already_dead"} },
            __FILE__, __LINE__, __FUNCTION__);
        perfClearCorrelation();
        return false;
    }

    glm::vec3 direction = glm::length(shotDirection) > 0.001f
        ? glm::normalize(shotDirection)
        : glm::vec3(0.0f, 0.0f, -1.0f);

    // Step 1: capture pre-death momentum BEFORE freezing
    glm::vec3 linearVel = victim.vel;
    glm::vec3 externalVel = victim.externalImpulse;
    glm::vec3 victimPos = victim.pos;
    glm::quat victimRotation = glm::angleAxis(glm::radians(victim.yaw), glm::vec3(0.0f, 0.0f, 1.0f));

    // Step 1b: a life that ends in live ragdoll mode exits the ragdoll here. The
    // corpse is the death presentation; a ragdoll body left active would re-sync
    // player.pos back to the last simulated pose on the next tick and drag the
    // respawn onto the death spot instead of the authoritative spawn. The
    // transform is preserved so the captured momentum and the corpse stay put.
    if (&victim == mimita::game::playerPtr() && RagdollModeSystem::instance().isActive()) {
        RagdollModeSystem::instance().deactivate(victim, /*movePlayerToBody=*/false);
        victim.ragdollModeActive = false;
    }

    // Step 2: spawn a SEPARATE death visual (fall-over clone) so the real
    // player body is never pinned, frozen, or hidden by the death anim.
    // Only the first death presenter for a life spawns the ghost.
    if (!victim.networkDeathPresented)
    {
        victim.networkDeathPresented = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "death.ragdoll.requested", actorId,
            "first death presentation for life", eventTick,
            { {"actor_id", actorId}, {"position", {victim.pos.x, victim.pos.y, victim.pos.z}},
              {"health_before", victim.currentHp}, {"spawn_generation", victim.spawnGeneration} },
            __FILE__, __LINE__, __FUNCTION__);
        RagdollModeSystem::instance().spawnCorpse(
            victim, direction * lethalForce, actorId, 0);
    }
    else {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Ragdoll, StructuredLevel::Important,
            "death.ragdoll.suppressed", actorId,
            "death presentation already emitted for life", eventTick,
            { {"actor_id", actorId}, {"reason", "network_death_presented"} },
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Step 3: mark the victim dead for gameplay only (respawn logic, hit
    // gating). The body itself is left untouched so it respawns cleanly.
    victim.vel = glm::vec3(0.0f);
    victim.externalImpulse = glm::vec3(0.0f);
    victim.inputWishMove = glm::vec2(0.0f);
    victim.currentHp = 0;
    victim.dead = true;

    if (DebugConfig::DEBUG_DEATH_TIMELINE)
        Debug::log(Debug::Category::Ragdoll, "[DEATH TIMELINE] t=%lldms freeze+pose complete\n",
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - tStart).count());

    printf("[DEATH] victim=%s hitDir=(%.2f %.2f %.2f) damage=%.0f\n",
           victim.username.c_str(), direction.x, direction.y, direction.z, lethalForce);

    // ── Heal the killer (local path) ──────────────────────────────
    {
        std::string killerName = killer;
        if (killerName.empty() || killerName == "unknown") {
            if (!victim.lastDamagedBy.empty())
                killerName = victim.lastDamagedBy;
        }
        if (!killerName.empty() && killerName != "unknown")
        {
            if (mimita::game::playerPtr() && killerName == mimita::game::playerPtr()->username)
            {
                healKillerToFull(*mimita::game::playerPtr(), killerName);
            }
            else if (mimita::game::npcSystemPtr())
            {
                for (Npc& npc : mimita::game::npcSystemPtr()->all())
                {
                    if (npc.body.username == killerName)
                    {
                        int healed = npc.body.maxHp - npc.body.currentHp;
                        if (healed > 0)
                        {
                            npc.body.currentHp = npc.body.maxHp;
                            HitEffects::spawnHealthGainedEffect(npc.body.pos);
                            EffectPartSystem::instance().spawnDamage(npc.body.pos, killerName, -healed);
                        }
                        break;
                    }
                }
            }
        }
    }

    emitLifecycleEvent("death", victim, actorId, killer);

    // Step 3 (continued from above): duel tracking and respawn timer
    // Local/offline duel only. Network duels are controlled by DuelQueue + server DuelStatePacket.
    // TODO-DELETE (single-player): remove DuelManager offline duel tracking;
    // only the server-authoritative DuelQueue path should remain.
    const DuelPhase duelPhaseBeforeDeath = gDuelManager.enabled()
        ? gDuelManager.phase() : DuelPhase::Off;
    if (gDuelManager.enabled())
    {
        if (actorType == "player")
            gDuelManager.onEntityDeath(DuelTeam::Player);
        else if (actorType == "npc")
            gDuelManager.onEntityDeath(DuelTeam::NPC);
    }
    const bool roundWinningKill =
        duelPhaseBeforeDeath == DuelPhase::Active &&
        gDuelManager.phase() != DuelPhase::Active;
    notifyReplayKill(
        killer.empty() ? "unknown" : killer,
        actorId,
        roundWinningKill);
    {
        std::string effectiveKiller = killer;
        if (effectiveKiller.empty() || effectiveKiller == "unknown") {
            if (!victim.lastDamagedBy.empty())
                effectiveKiller = victim.lastDamagedBy;
            else
                effectiveKiller = "unknown";
        }
        std::string victimName = victim.username.empty() ? actorId : victim.username;
        std::string weaponName = victim.killedByWeapon.empty() ? "unknown" : victim.killedByWeapon;
        const uint32_t eventTick = gActiveReplayRecorder
            ? gActiveReplayRecorder->currentTick() : 0;
        // In a networked session the server's authoritative KillEventPacket is
        // the single killfeed source; presenting here too would duplicate it.
        if (!(mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active))
        {
            KillfeedManager::instance().onKill(
                effectiveKiller, victimName, weaponName, false, eventTick);
        }

        ReplayKillfeedEvent kfEvent;
        kfEvent.killerId = effectiveKiller;
        kfEvent.killerName = effectiveKiller;
        kfEvent.victimId = actorId;
        kfEvent.victimName = victimName;
        kfEvent.weaponName = weaponName;
        kfEvent.tick = (int)eventTick;
        captureReplayKillfeed(kfEvent);
    }
    victim.respawnTimer = (actorType == "npc") ? npcRespawnDelaySeconds : RESPAWN_SECONDS;
    victim.killedBy = killer.empty() ? "unknown" : killer;

    if (actorType == "npc")
        Debug::log(Debug::Category::NpcCombat, "[NPC] Respawning in %.2f seconds\n", victim.respawnTimer);

    if (actorType == "npc")
        AudioManager::instance().play(
            {"npc_death", AudioCategory::NPC, true, victimPos, 1.0f, 0.9f, 45.0f, 0});

    if (DebugConfig::DEBUG_DEATH_TIMELINE || DebugConfig::DEBUG_DEATH_PERF)
        Debug::log(Debug::Category::Ragdoll, "[DEATH PERF] kill() total=%.3fms actor=%s\n",
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - tStart).count(),
            actorId.c_str());

    perfClearCorrelation();
    return true;
}

void DeathSystem::respawn(Player& actor, const std::string& actorId, const World& world)
{
    MIMITA_PERF_SCOPE("DeathSystem::Respawn");
    using clock = std::chrono::steady_clock;
    auto tStart = clock::now();

    int spawnIndex = -1;
    glm::vec3 overridePos;
    if (tryGetSpawnOverride(overridePos)) {
        actor.pos = overridePos;
        actor.respawnPosition = overridePos;
        Debug::log(Debug::Category::General, "[PLAYER RESPAWN] override active spawning at (%.1f %.1f %.1f)\n",
                   overridePos.x, overridePos.y, overridePos.z);
    } else {
        SpawnPoint* sp = const_cast<World&>(world).pickSpawnPoint();
        if (sp) {
            const glm::vec3 safe = resolveSafeStandingSpawn(
                world, sp->position,
                0.65f * actor.sizeScale, 3.5f * actor.sizeScale);
            actor.pos = safe;
            actor.respawnPosition = safe;
            for (size_t i = 0; i < world.spawnPoints.size(); ++i) {
                if (&world.spawnPoints[i] == sp) { spawnIndex = (int)i; break; }
            }
        } else {
            actor.pos = actor.respawnPosition;
        }
    }

    actor.vel = glm::vec3(0.0f);
    actor.externalImpulse = glm::vec3(0.0f);

    // Apply spawn velocity impulse from config
    {
        const auto& svc = SpawnVelocityConfig::instance();
        if (svc.enabled()) {
            actor.vel = svc.computeSpawnImpulse(actor.yaw);
            Debug::log(Debug::Category::General,
                "[SPAWN VELOCITY] applied impulse=(%.1f,%.1f,%.1f) mode=%s speed=%.1f\n",
                actor.vel.x, actor.vel.y, actor.vel.z,
                svc.mode().c_str(), svc.speed());
        }
    }

    // Apply developer HP override if enabled
    bool isNpc = actorId.find("npc_") == 0;
    if (!isNpc && DevOverrides::playerHealthOverrideEnabled) {
        actor.maxHp = DevOverrides::playerHealthOverrideValue;
        actor.currentHp = DevOverrides::playerHealthOverrideValue;
    } else if (DevOverrides::healthOverrideEnabled) {
        actor.maxHp = DevOverrides::healthOverrideValue;
        actor.currentHp = DevOverrides::healthOverrideValue;
    } else {
        actor.currentHp = actor.maxHp;
    }
    actor.dead = false;
    actor.deathAnim = Player::DeathAnimState{};
    actor.proceduralFrozen = false;
    actor.networkDeathPresented = false;  // allow the next death to present
    actor.respawnTimer = 0.0f;
    actor.voidDeathTriggered = false;
    actor.spawnFlashTimer = 10.0f;
    actor.killedBy.clear();
    actor.ground.onGround = false;
    playWorldSound("entity/player/spawning", actor.pos, 1.0f);
    Debug::log(Debug::Category::Audio, "[SPAWN FX] playing spawning.wav\n");
    resetAllWeaponRuntimesForSpawn(actor, "DeathSystem::respawn");
    actor.syncLegacyStateToLayers();
    actor.updateModelWorldTransforms();
    emitLifecycleEvent("respawn", actor, actorId, actorId);

    Debug::log(Debug::Category::General,
               "[SPAWN] player spawn_index=%d position=(%.3f %.3f %.3f)\n",
               spawnIndex, actor.pos.x, actor.pos.y, actor.pos.z);

    if (DebugConfig::DEBUG_DEATH_TIMELINE || DebugConfig::DEBUG_DEATH_PERF)
        Debug::log(Debug::Category::Ragdoll, "[DEATH PERF] respawn() total=%.3fms actor=%s\n",
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - tStart).count(),
            actorId.c_str());
}

void DeathSystem::update(
    World& world,
    Player& player,
    NpcSystem& npcs,
    bool instantRespawnPressed,
    float dt)
{
    // Kill any entity that just reached 0 HP
    if (player.currentHp <= 0 && !player.dead) {
        kill(player, player.username, "player", "unknown", player.vel, 12.0f);
    }
    for (Npc& npc : npcs.all()) {
        if (npc.body.currentHp <= 0 && !npc.body.dead) {
            kill(
                npc.body,
                "npc_" + std::to_string(npc.id),
                "npc",
                "unknown",
                npc.body.vel,
                18.0f);
        }
    }

    // Tick death animation for dead entities
    auto tickDeathAnim = [](Player& p) {
        if (!p.dead || !p.deathAnim.active)
            return;
        p.deathAnim.tick++;
        if (p.deathAnim.tick >= p.deathAnim.totalTicks)
            p.deathAnim.active = false;
    };
    tickDeathAnim(player);
    for (Npc& npc : npcs.all())
        tickDeathAnim(npc.body);

    // Respawn logic
    if (player.dead)
    {
        player.respawnTimer =
            std::max(0.0f, player.respawnTimer - dt);

        // Local/offline duel only. Network duels use server-controlled respawn.
        // TODO-DELETE (single-player): drop the offline DuelManager respawn gate.
        bool duelModeActive =
            gDuelManager.enabled() && gDuelManager.phase() != DuelPhase::Off;
        // Directly connected community servers (including Counter-Strike)
        // do not pass through DuelQueue. Their replicated mode is still
        // authoritative, so local DeathSystem must never auto-respawn them.
        bool networkDuelActive = DuelQueue::instance().inDuel() ||
            MimitaNet::CommunityMatchClient::instance().active();
        // Any live networked session owns respawn. Sandbox included: the
        // server already publishes an authoritative new life, and a second
        // local respawn makes death state race the server generation.
        const bool networkedSession = mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active;

        bool shouldRespawn =
            !duelModeActive && !networkDuelActive && !networkedSession;

        if (shouldRespawn)
        {
            if (instantRespawnPressed ||
                player.respawnTimer <= 0.0f)
            {
                respawn(
                    player,
                    player.username,
                    world);
            }
        }
    }

    for (Npc& npc : npcs.all())
    {
        if (!npc.body.dead)
            continue;

        npc.body.respawnTimer =
            std::max(0.0f,
            npc.body.respawnTimer - dt);

        // Local/offline duel only. Network duels use server-controlled respawn.
        // TODO-DELETE (single-player): drop the offline DuelManager respawn gate.
        bool duelModeActive =
            gDuelManager.enabled() && gDuelManager.phase() != DuelPhase::Off;
        bool networkDuelActive = DuelQueue::instance().inDuel() ||
            MimitaNet::CommunityMatchClient::instance().active();
        const bool networkedSession = mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active;

        bool shouldRespawn =
            !duelModeActive && !networkDuelActive && !networkedSession;

        if (shouldRespawn)
        {
            if (npc.body.respawnTimer <= 0.0f)
            {
                respawn(
                    npc.body,
                    "npc_" + std::to_string(npc.id),
                    world);
                Debug::log(Debug::Category::NpcCombat, "[NPC] Respawned at (%.2f, %.2f, %.2f)\n",
                           npc.body.pos.x, npc.body.pos.y, npc.body.pos.z);
            }
        }
    }
}


// Cache repair 2026-12-19: forced rebuild against the current npc.h layout (issue-b3d7a9a0efb8).
