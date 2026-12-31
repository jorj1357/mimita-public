// Internal NPC header refresh (2026-12-19): dependent objects must be
// invalidated with npc.h layout changes.
#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>
#include "npc/npc.h"

struct World;
struct WeaponDefinition;
struct NpcMovementPolicy;
struct NpcNavigationSettings;

// One server window of per-actor decision/execution cost. updateOneNpc records
// the costs it already measures; the server NPC tick owner drains the window
// once per second so the actor, server-NPC, and canonical server tick timing
// levels can be reconciled instead of drifting as independent families.
struct NpcActorPhaseWindow {
    std::uint64_t updates = 0;
    std::uint64_t senseRuns = 0;
    std::uint64_t senseSkipped = 0;
    std::uint64_t navigationRuns = 0;
    std::uint64_t navigationSkipped = 0;
    std::uint64_t navCandidateGathers = 0;
    std::uint64_t navCandidates = 0;
    std::uint64_t animationSkipped = 0;
    std::uint64_t aimSkipped = 0;
    double senseMs = 0.0;
    double decisionMs = 0.0;
    double decisionNavMs = 0.0;
    double navigatorMs = 0.0;
    double pathMs = 0.0;
    double physicsMs = 0.0;
    double physicsConfigMs = 0.0;
    double movePreMs = 0.0;
    double collisionMs = 0.0;
    double movePostMs = 0.0;
    double facingMs = 0.0;
    double animationMs = 0.0;
    double aimMs = 0.0;
    double poseMs = 0.0;
    double combatMs = 0.0;
    double tailMs = 0.0;
    double totalMs = 0.0;
    double worstMs = 0.0;
    std::uint32_t worstActor = 0;
};

// Enabled by npcBeginSimulationTick (the server path), so the local client NPC
// update never feeds the server window. Thread-local: one simulation thread.
void npcActorPhaseWindowReset();
void npcActorPhaseWindowAccumulate(std::uint32_t actor,
                                   const NpcActorPhaseWindow& sample);
NpcActorPhaseWindow npcActorPhaseWindowTake();

float clamp01(float v);
float difficulty01(float difficulty);
float random01(unsigned int& state);
glm::vec3 randomPlanarDirection(unsigned int& state);
// Randomized first-fire delay for a new NPC life, expressed as fixed 60 Hz
// server ticks in JSON and converted to the shared cooldown's seconds here.
float npcSpawnFireDelaySeconds(Npc& npc);

// Apply the behavior profile's data-driven difficulty (0-10) to the actor so
// shared movement/dash rules are not suppressed by a hardcoded roster value.
void npcApplyBehaviorDifficulty(Npc& npc);

// The actor-preset movement policy for this NPC, resolved live from
// MatchRoleRegistry by npc.actorPresetId. Returns nullptr when the NPC has no
// preset policy (legacy brain) or the configured flag is unset.
const NpcMovementPolicy* activeMovementPolicy(const Npc& npc);

// The actor-preset navigation settings for this NPC, resolved live from
// MatchRoleRegistry by npc.actorPresetId. Returns nullptr when the NPC has no
// preset navigation block (shared navigator defaults).
const NpcNavigationSettings* activeNavigationSettings(const Npc& npc);

// Situational dash: returns true if NPC should dash (engage, escape, dodge)
bool shouldDash(Npc& npc, float d01, float distance, const WeaponDefinition* def, bool targetCanSeeMe);

// Check if the target has line of sight back to the NPC
float targetCanSeeNpc(const Npc& npc, const World& world);

// Get effective range of the NPC's equipped weapon (from WeaponDefinition or default 150)
float weaponEffectiveRange(const Npc& npc);

// Effective range of a weapon definition (same formula as above).
float weaponEffectiveRangeOf(const WeaponDefinition& def);

// Practical selection range for weapon scoring: explicit effectiveRange, else
// projectile travel, else hitscan falloff distance, else melee/near.
float weaponSelectionRangeOf(const WeaponDefinition& def);

// Initialize all weapons in the NPC's loadout (from config) and equip the starting weapon.
// Each loadout weapon gets a WeaponRuntime with full ammo.
void npcInitLoadout(Npc& npc);

// Apply an explicit role-resolved loadout: replaces the NPC's weapon runtimes
// with exactly these weapons, stores the list as the AI switching override, and
// equips startingWeapon (or the first weapon). An empty list clears the
// override and leaves the current loadout untouched.
void npcApplyLoadout(Npc& npc, const std::vector<std::string>& weaponIds,
                     const std::string& startingWeapon);

// Switch the NPC's equipped weapon. Starts background reload on the old weapon.
// Returns true if the switch succeeded.
bool npcSwitchWeapon(Npc& npc, const std::string& weaponId);

// Best rocket-family weapon the actor owns with ammo, regardless of what is
// currently equipped. Used to arm a rocket jump one tick before launch.
bool npcFindRocketJumpWeapon(const Npc& npc, std::string& outWeaponId);

// R-NPC-GOAL-01: authored-goal decision identity attached to the accepted
// request and joined to npc.goal-changed / npc.goal.outcome. Kept out of the
// Npc struct so the hot-module public header stays unchanged.
struct NpcScriptGoalOrigin
{
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint32_t requestTick = 0;
    std::string label;
};

bool npcRequestScriptGoal(NpcSystem& system, std::uint32_t npcId,
                          const NpcGoal& goal, int ticks,
                          const NpcScriptGoalOrigin& origin);

// Shared 3D arrival test (planar tolerance + vertical band), owned by
// npc-navigator.cpp and reused by navigation and goal-outcome reporting.
bool npcArrivedAtGoal3D(const glm::vec3& pos, const glm::vec3& goal,
                        float planarTolerance, float verticalTolerance);

// R-NPC-MOVE-01: bounded raw movement-input request from server Luau. While
// active it owns the shared movement kernel input for the actor (native
// behavior/navigation policy no longer chooses movement) and is bounded by
// ticks. Shared physics, collision and ability legality still execute.
struct NpcScriptMoveInputRequest
{
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint32_t requestTick = 0;
    float moveX = 0.0f;
    float moveY = 0.0f;
    bool jump = false;
    bool dash = false;
    bool downDash = false;
    bool sprint = false;
    bool crouch = false;
    float lookPitchDeg = 0.0f;
    float lookYawDeg = 0.0f;
    int ticks = 1;
};

bool npcSetScriptMoveInput(NpcSystem& system, std::uint32_t npcId,
                           const NpcScriptMoveInputRequest& request);
void npcClearScriptMoveInput(NpcSystem& system, std::uint32_t npcId);

// R-TDM-LUAU-NPC-01: bounded script combat decision (target + fire intent).
// While active it owns NPC target selection and the fire-intent decision;
// native shared weapon legality/cooldown/ammo/damage still execute.
struct NpcScriptCombatRequest
{
    std::uint64_t decisionId = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint32_t requestTick = 0;
    std::uint32_t targetId = 0;
    bool fire = false;
    int ticks = 1;
};

bool npcSetScriptCombatInput(NpcSystem& system, std::uint32_t npcId,
                             const NpcScriptCombatRequest& request);
void npcClearScriptCombatInput(NpcSystem& system, std::uint32_t npcId);
bool npcScriptCombatInputActive(std::uint32_t npcId, std::uint32_t tick,
                                std::uint32_t& targetId, bool& fire);
