// 08 16 2026, 18 00
/* purpose
* NPC spawn, loadout initialization, weapon switching, and tuning setup.
* Gives NPCs their full weapon loadout at spawn and handles hot-reloadable weapon switching.
* Does NOT own NPC AI decisions, state machines, or firing logic.
* Does NOT own server NPC simulation (see src/network/server-npcs.cpp).
*/

#include "combat/player-weapon-runtime.h"
#include "entities/player-dimensions.h"
#include "npc/npc-spawn-config.h"
#include "npc.h"
#include "npc/npc-internal.h"
#include "npc/npc-difficulty-config.h"
#include "npc/npc-avatar.h"
#include "combat/weapon-runtime.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"
#include "perf/perf-frame.h"
#include "game/spawn-override.h"
#include "audio/audio.h"
#include "effects/effect-part.h"
#include "devtools/dev-npc-selection.h"
#include "combat/weapon-registry.h"
#include "perf/perf.h"

float clamp01(float v)
{
    return std::clamp(v, 0.0f, 1.0f);
}

float difficulty01(float difficulty)
{
    return clamp01(difficulty / 10.0f);
}

float random01(unsigned int& state)
{
    state = state * 1664525u + 1013904223u;
    return (float)((state >> 8) & 0x00ffffffu) / (float)0x01000000u;
}

float npcSpawnFireDelaySeconds(Npc& npc)
{
    const auto& cfg = NpcDifficultyConfig::instance().settings();
    const int span = cfg.spawnFireDelayMaxTicks - cfg.spawnFireDelayMinTicks + 1;
    const int ticks = cfg.spawnFireDelayMinTicks +
        static_cast<int>(random01(npc.rngState) * static_cast<float>(std::max(1, span)));
    return static_cast<float>(ticks) / 60.0f;
}

glm::vec3 randomPlanarDirection(unsigned int& state)
{
    float angle = random01(state) * glm::two_pi<float>();
    return {std::cos(angle), std::sin(angle), 0.0f};
}

NpcDifficultyTuning tuningForDifficulty(float difficulty)
{
    float d = difficulty01(difficulty);
    NpcDifficultyTuning tuning;
    tuning.reactionDelay = 0.80f - d * 0.68f;
    tuning.actionInterval = 0.90f - d * 0.75f;
    tuning.aggression = 0.15f + d * 0.80f;
    tuning.dodgeChance = d * 0.50f;
    tuning.aimErrorRadians = 0.0f;
    tuning.movementPrecision = 0.15f + d * 0.80f;
    tuning.awarenessRange = 20.0f + d * 130.0f;
    tuning.prediction = 0.02f + d * 0.63f;
    tuning.turnSpeed = 180.0f + d * 900.0f;  // 180 deg/s at diff 0, 1080 deg/s at diff 10
    return tuning;
}

static bool equipNpcWeapon(Npc& npc, const std::string& weaponId, int slot = 1)
{
    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    if (!def) {
        Debug::log(Debug::Category::NpcCombat, "[NPC WEAPON] npc=%u weapon '%s' not found\n",
                   npc.id, weaponId.c_str());
        return false;
    }
    npc.body.equippedWeaponId = weaponId;
    npc.body.equippedSlot = slot;
    npc.body.hasValidWeapon = true;
    npc.body.weaponRuntimeState().runtimes[weaponId] = WeaponRuntime{};
    WeaponRuntimeHelper::initRuntime(npc.body.weaponRuntimeState().runtimes[weaponId], *def);
    resetAllWeaponRuntimesForSpawn(npc.body, "Npc equipWeapon");
    Debug::log(Debug::Category::NpcCombat,
        "[NPC WEAPON] npc=%u equipped weapon=%s slot=%d type=%d\n",
        npc.id, weaponId.c_str(), slot, (int)def->behaviorType);
    return true;
}

void npcApplyBehaviorDifficulty(Npc& npc)
{
    if (npc.behavior.active && npc.behavior.difficulty >= 0.0f)
        npc.difficulty = std::clamp(npc.behavior.difficulty, 0.0f, 10.0f);
}

void npcInitLoadout(Npc& npc)
{
    const auto& cfg = NpcDifficultyConfig::instance().settings();
    const auto& loadout = cfg.weaponLoadout;
    if (loadout.empty()) return;

    // Pre-initialize runtimes for ALL loadout weapons so switching is instant.
    for (const auto& wid : loadout) {
        const WeaponDefinition* def = WeaponRegistry::instance().get(wid);
        if (!def) {
            Debug::log(Debug::Category::NpcCombat,
                "[NPC LOADOUT] npc=%u weapon '%s' not found in registry, skipping\n",
                npc.id, wid.c_str());
            continue;
        }
        if (npc.body.weaponRuntimeState().runtimes.find(wid) == npc.body.weaponRuntimeState().runtimes.end()) {
            npc.body.weaponRuntimeState().runtimes[wid] = WeaponRuntime{};
            WeaponRuntimeHelper::initRuntime(npc.body.weaponRuntimeState().runtimes[wid], *def);
            Debug::log(Debug::Category::NpcCombat,
                "[NPC LOADOUT] npc=%u pre-loaded weapon=%s ammo=%d reserve=%d\n",
                npc.id, wid.c_str(),
                npc.body.weaponRuntimeState().runtimes[wid].currentAmmo,
                npc.body.weaponRuntimeState().runtimes[wid].reserveAmmo);
        }
    }

    // Equip the starting weapon (forceWeapon overrides startingWeapon)
    const std::string& equipWpn = cfg.forceWeapon.empty() ? cfg.startingWeapon : cfg.forceWeapon;
    bool found = false;
    for (const auto& wid : loadout) {
        if (wid == equipWpn) { found = true; break; }
    }
    const std::string& finalWpn = found ? equipWpn : loadout[0];

    const WeaponDefinition* def = WeaponRegistry::instance().get(finalWpn);
    if (def) {
        npc.body.equippedWeaponId = finalWpn;
        npc.body.equippedSlot = def->slot;
        npc.body.hasValidWeapon = true;
    }
    Debug::log(Debug::Category::NpcCombat,
        "[NPC LOADOUT] npc=%u loadout=%zu starting=%s forceWeapon=%s\n",
        npc.id, loadout.size(), finalWpn.c_str(), cfg.forceWeapon.c_str());
}

void npcApplyLoadout(Npc& npc, const std::vector<std::string>& weaponIds,
                     const std::string& startingWeapon)
{
    if (weaponIds.empty()) {
        // No role override: leave the current/global loadout untouched.
        npc.loadoutOverride.clear();
        npc.startingWeaponOverride.clear();
        return;
    }

    // Replace the runtime inventory with exactly the role weapons so the AI
    // cannot switch to a weapon outside the role loadout.
    npc.body.weaponRuntimeState().runtimes.clear();
    std::vector<std::string> valid;
    for (const auto& wid : weaponIds) {
        const WeaponDefinition* def = WeaponRegistry::instance().get(wid);
        if (!def) {
            Debug::log(Debug::Category::NpcCombat,
                "[NPC ROLE LOADOUT] npc=%u weapon '%s' not found, skipping\n",
                npc.id, wid.c_str());
            continue;
        }
        npc.body.weaponRuntimeState().runtimes[wid] = WeaponRuntime{};
        WeaponRuntimeHelper::initRuntime(npc.body.weaponRuntimeState().runtimes[wid], *def);
        valid.push_back(wid);
    }
    if (valid.empty()) {
        npc.loadoutOverride.clear();
        npc.startingWeaponOverride.clear();
        return;
    }

    npc.loadoutOverride = valid;
    npc.startingWeaponOverride = startingWeapon;

    std::string equip = startingWeapon;
    if (equip.empty() ||
        npc.body.weaponRuntimeState().runtimes.find(equip) == npc.body.weaponRuntimeState().runtimes.end())
        equip = valid.front();
    const WeaponDefinition* def = WeaponRegistry::instance().get(equip);
    if (def) {
        npc.body.equippedWeaponId = equip;
        npc.body.equippedSlot = def->slot;
        npc.body.hasValidWeapon = true;
    }
    resetAllWeaponRuntimesForSpawn(npc.body, "npc role loadout");
    Debug::log(Debug::Category::NpcCombat,
        "[NPC ROLE LOADOUT] npc=%u weapons=%zu equipped=%s\n",
        npc.id, valid.size(), equip.c_str());
}

bool npcSwitchWeapon(Npc& npc, const std::string& weaponId)
{
    if (npc.body.equippedWeaponId == weaponId) return false;

    const WeaponDefinition* newDef = WeaponRegistry::instance().get(weaponId);
    if (!newDef) return false;

    const WeaponDefinition* oldDef = WeaponRegistry::instance().get(npc.body.equippedWeaponId);
    if (oldDef) {
        // Start background reload on the weapon we're switching away from
        auto it = npc.body.weaponRuntimeState().runtimes.find(npc.body.equippedWeaponId);
        if (it != npc.body.weaponRuntimeState().runtimes.end() && !it->second.isReloading) {
            WeaponRuntimeHelper::startReload(it->second, *oldDef);
            Debug::log(Debug::Category::NpcCombat,
                "[NPC SWITCH] npc=%u background reload started for %s\n",
                npc.id, npc.body.equippedWeaponId.c_str());
        }
    }

    npc.body.equippedWeaponId = weaponId;
    npc.body.equippedSlot = newDef->slot;
    npc.body.hasValidWeapon = true;

    Debug::log(Debug::Category::NpcCombat,
        "[NPC SWITCH] npc=%u switched to %s\n",
        npc.id, weaponId.c_str());
    return true;
}

Npc::Npc(std::uint32_t npcId, float npcDifficulty, glm::vec3 spawn,
         const std::string& weaponId, const std::string& customName)
    : id(npcId), difficulty(std::clamp(npcDifficulty, 0.0f, 10.0f))
{
    const auto constructorStart = std::chrono::steady_clock::now();
    double loadoutInitMs = 0.0;
    double avatarIdentityMs = 0.0;
    double wakeupEffectMs = 0.0;
    tuning = tuningForDifficulty(difficulty);
    rngState = 0x9e3779b9u ^ (id * 747796405u);
    attackCooldown = npcSpawnFireDelaySeconds(*this);
    body.reset();
    body.isNpcActor = true;
    body.username = customName.empty() ? "NPC-" + std::to_string(id) : customName;
    body.currentHp = body.maxHp;
    if (DevOverrides::healthOverrideEnabled) {
        body.maxHp = DevOverrides::healthOverrideValue;
        body.currentHp = DevOverrides::healthOverrideValue;
    }
    body.pos = spawn;
    body.respawnPosition = spawn;
    body.vel = {0.0f, 0.0f, 0.0f};
    body.syncLegacyStateToLayers();
    previousPosition = body.pos;

    wakeupTimer = static_cast<float>(
        NpcDifficultyConfig::instance().settings().spawnActionDelayTicks) / 60.0f;

    stateMachine.nextDecisionTime = 0.0f;
    stateMachine.wanderTarget = spawn + randomPlanarDirection(rngState) * 5.0f;
    stateMachine.wanderTimer = 2.0f + random01(rngState) * 3.0f;
    stateMachine.orbitAngle = random01(rngState) * glm::two_pi<float>();
    stateMachine.orbitSwapTimer = 0.5f + random01(rngState) * 2.0f;

    aimTimer = 0.0f;
    reactionTimer = 0.0f;
    moveNoiseTimer = 0.1f + random01(rngState) * 0.3f;
    moveOffset = {0.0f, 0.0f};
    // Non-zero so the server firing-broadcast heuristic (timeSinceLastShot
    // resets to 0 only on an actual fire) never fires during the wakeup window.
    timeSinceLastShot = 1.0f;

    // Initialize full weapon loadout from config and equip starting weapon
    auto phaseStart = std::chrono::steady_clock::now();
    npcInitLoadout(*this);
    loadoutInitMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStart).count();
    // Select/store the per-life identity without loading GPU assets here.
    // Rendering queues the avatar through the shared asynchronous path.
    phaseStart = std::chrono::steady_clock::now();
    avatarName = npcAvatarNameForLife(id, transformEpoch);
    avatarIdentityMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStart).count();

    // Spawn wakeup visual sphere (30 ticks @ 60 Hz = 0.5s)
    {
        phaseStart = std::chrono::steady_clock::now();
        EffectPart sphere;
        sphere.position = spawn;
        sphere.replayType = "npc_spawn_sphere";
        sphere.color = {0.5f, 0.0f, 0.0f};
        sphere.alpha = 0.5f;
        sphere.maxLifetime = 0.5f;
        sphere.scale = PLAYER_RADIUS;
        sphere.endScale = PLAYER_RADIUS * 1.5f;
        sphere.sticky = true;
        sphere.billboardText = false;
        sphere.ownerId = id;
        EffectPartSystem::instance().spawn(sphere);
        wakeupEffectMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
    }

    Debug::log(Debug::Category::General,
               "[NPC] spawned id=%u difficulty=%.1f reaction=%.2f aggression=%.2f awareness=%.1f\n",
               id,
               difficulty,
               tuning.reactionDelay,
               tuning.aggression,
               tuning.awarenessRange);

    const double constructorMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - constructorStart).count();
    if (constructorMs >= 50.0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.spawn.constructor-breakdown", std::to_string(id),
            "slow server NPC constructor subphase timing", 0,
            nlohmann::json{{"npc_id", id}, {"constructor_ms", constructorMs},
                           {"loadout_init_ms", loadoutInitMs},
                           {"avatar_identity_ms", avatarIdentityMs},
                           {"wakeup_effect_ms", wakeupEffectMs}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

void NpcSystem::spawnPrototypeScene()
{
    clear();
    for (int i = 0; i < 5; ++i) {
        float d = 1.0f + i * 2.0f;
        if (i == 4) d = 10.0f;
        spawnNpc(d);
    }
}

void NpcSystem::clear()
{
    for (const Npc& npc : npcs) {
        AudioManager::instance().stopOwner(npc.id);
        EffectPartSystem::instance().destroyOwner(npc.id);
        Debug::log(Debug::Category::General, "[NPC] destroyed id=%u\n", npc.id);
    }
    npcs.clear();
    NpcSelectionManager::instance().clear();
    Debug::log(Debug::Category::General, "[NPC] cleanup complete\n");
}

void NpcSystem::spawnNpc(float difficulty)
{
    MIMITA_PERF_SCOPE("NpcSystem::SpawnNpc");
    Perf::ScopedTimer _spawnTimer("NpcSpawn");
    float d = globalDifficulty_ > 0.0f ? globalDifficulty_ : difficulty;
    uint32_t id = nextNpcId();
    char corrId[32];
    std::snprintf(corrId, sizeof(corrId), "NPC_%05u", id);
    perfSetCorrelation(corrId);
    glm::vec3 spawnPos = npcSpawnPoint;
    glm::vec3 overridePos;
    if (tryGetSpawnOverride(overridePos)) {
        spawnPos = overridePos;
        Debug::log(Debug::Category::General, "[NPC SPAWN] override active spawning at (%.1f %.1f %.1f)\n",
                   overridePos.x, overridePos.y, overridePos.z);
    }
    npcs.emplace_back(id, d, spawnPos);
    AudioManager::instance().play({"npc_spawn", AudioCategory::NPC, true, spawnPos, 0.8f, 1.0f, 35.0f, id});
    Debug::log(Debug::Category::General, "[NPC] spawned id=%u at (%.2f, %.2f, %.2f) (global diff=%.1f)\n",
               id, spawnPos.x, spawnPos.y, spawnPos.z, d);
}

void NpcSystem::spawnNpc(uint32_t id, float difficulty, glm::vec3 spawnPos,
                         const std::string& customName)
{
    const auto spawnCallStart = std::chrono::steady_clock::now();
    double constructorMs = 0.0;
    double audioStart = 0.0;
    double spawnLogMs = 0.0;
    Perf::ScopedTimer _spawnTimer("NpcSpawn");
    float d = globalDifficulty_ > 0.0f ? globalDifficulty_ : difficulty;
    auto phaseStart = std::chrono::steady_clock::now();
    npcs.emplace_back(id, d, spawnPos, "revolver", customName);
    constructorMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStart).count();
    phaseStart = std::chrono::steady_clock::now();
    AudioManager::instance().play({"npc_spawn", AudioCategory::NPC, true, spawnPos, 0.8f, 1.0f, 35.0f, id});
    audioStart = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStart).count();
    phaseStart = std::chrono::steady_clock::now();
    Debug::log(Debug::Category::General, "[NPC] spawned id=%u at (%.2f, %.2f, %.2f) (network, diff=%.1f)\n",
               id, spawnPos.x, spawnPos.y, spawnPos.z, d);
    spawnLogMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStart).count();
    const double spawnCallMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - spawnCallStart).count();
    if (spawnCallMs >= 50.0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.spawn.call-breakdown", std::to_string(id),
            "slow network NPC spawn call subphase timing", 0,
            nlohmann::json{{"npc_id", id}, {"total_ms", spawnCallMs},
                           {"constructor_ms", constructorMs},
                           {"audio_ms", audioStart}, {"spawn_log_ms", spawnLogMs}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

void NpcSystem::destroySelected(const std::vector<std::uint32_t>& ids)
{
    npcs.erase(std::remove_if(npcs.begin(), npcs.end(), [&](const Npc& npc) {
        if (std::find(ids.begin(), ids.end(), npc.id) == ids.end()) return false;
        AudioManager::instance().stopOwner(npc.id);
        EffectPartSystem::instance().destroyOwner(npc.id);
        NpcSelectionManager::instance().deselect(npc.id);
        Debug::log(Debug::Category::General, "[NPC] destroyed id=%u\n", npc.id);
        return true;
    }), npcs.end());
    Debug::log(Debug::Category::General, "[NPC] cleanup complete\n");
}

void NpcSystem::destroyAll() { clear(); }

void NpcSystem::setGlobalDifficulty(float d)
{
    globalDifficulty_ = std::clamp(d, 1.0f, 10.0f);
    for (Npc& npc : npcs)
    {
        npc.difficulty = globalDifficulty_;
        npc.tuning = tuningForDifficulty(globalDifficulty_);
        if (npc.behavior.active && npc.behavior.aggression >= 0.0f)
            npc.tuning.aggression = npc.behavior.aggression;
    }
    Debug::log(Debug::Category::General, "[NPC] global difficulty set to %.1f for %zu NPCs\n",
               globalDifficulty_, npcs.size());
}

void NpcSystem::refreshDifficultyTuning()
{
    for (Npc& npc : npcs)
        npc.tuning = tuningForDifficulty(npc.difficulty);
    // Re-apply role behavior aggression so a difficulty refresh cannot silently
    // overwrite a profile-driven value.
    for (Npc& npc : npcs)
        if (npc.behavior.active && npc.behavior.aggression >= 0.0f)
            npc.tuning.aggression = npc.behavior.aggression;
    Debug::log(Debug::Category::NpcCombat,
        "[NPC DIFFICULTY] refreshed existing NPC tuning count=%zu configRevision=%llu\n",
        npcs.size(), (unsigned long long)NpcDifficultyConfig::instance().revision());
}

float weaponEffectiveRangeOf(const WeaponDefinition& def)
{
    auto it = def.customParams.find("effectiveRange");
    if (it != def.customParams.end()) return it->second;
    if (def.projectileSpeed > 0.0f)
        return def.projectileSpeed * std::max(def.projectileLifetime, 2.0f);
    return 150.0f;
}

float weaponSelectionRangeOf(const WeaponDefinition& def)
{
    auto it = def.customParams.find("effectiveRange");
    if (it != def.customParams.end()) return it->second;
    if (def.projectileSpeed > 0.0f)
        return def.projectileSpeed * std::max(def.projectileLifetime, 2.0f);
    auto fo = def.customParams.find("distanceFalloffStart");
    if (fo != def.customParams.end() && fo->second > 0.0f) return fo->second;
    if (def.behaviorType == WeaponBehaviorType::Melee ||
        def.behaviorType == WeaponBehaviorType::Swordsword)
        return 2.5f;
    return 60.0f;
}

float weaponEffectiveRange(const Npc& npc)
{
    const WeaponDefinition* def = WeaponRegistry::instance().get(npc.body.equippedWeaponId);
    if (!def) return 150.0f;
    return weaponEffectiveRangeOf(*def);
}
