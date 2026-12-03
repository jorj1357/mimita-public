// 09 11 2026
/* purpose
* Define and load reusable NPC behavior profiles from config/behavior-profiles.json.
* A profile is combat and pursuit tuning (aim error, reaction delay, fire cadence,
* aggression, preferred range, and remembered-target behavior) referenced by role
* definitions through behavior_profile.
* Humans have no NPC behavior profile; this is consumed by NPC combat/decisions.
* Does NOT assign profiles, simulate actors, or own combat state.
* Does NOT fail hard on bad JSON - keeps the last valid data and logs an error.
*/
#pragma once

#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "npc/npc-technique-tuning.h"

// One named behavior profile. Missing numeric fields are left at their
// "no override" sentinel so callers fall back to existing defaults.
struct BehaviorProfileDefinition
{
    std::string id;
    // Code-owned difficulty baseline. When set, the tier fills every capability
    // knob before explicit JSON fields override it. Empty = legacy profile that
    // only uses the values written in JSON.
    std::string skillTier;
    // Shared-movement difficulty (0-10). <0 = keep the actor's current value.
    float difficulty = -1.0f;
    float aimErrorDeg = -1.0f;           // <0 = no override
    float reactionDelay = -1.0f;         // <0 = no override
    float fireCadenceMultiplier = 1.0f;  // >1 = faster, <1 = slower
    // Hard floor between accepted NPC shots, in fixed 60 Hz ticks. <=0 = no
    // override (weapon/npc-difficulty delay still applies).
    int fireIntervalTicks = -1;
    // <0 = use the global NPC dash chance. >1 is allowed for "dash a lot".
    float dashChance = -1.0f;
    // <0 = use the existing difficulty formula; >0 = fixed ticks between dashes.
    int dashCooldownTicks = -1;
    // Objective formation spacing. <0 = default.
    int formationSlots = -1;
    float formationRadiusMeters = -1.0f;
    float separationMeters = -1.0f;
    float aggression = -1.0f;            // <0 = no override
    float preferredRange = -1.0f;        // <0 = no override
    // Elite tracking knobs. <0 = no override (use legacy difficulty values).
    float turnSpeedDegPerSec = -1.0f;    // gun/model turn rate
    float aimLeadSeconds = -1.0f;        // projectile lead time
    float predictionSeconds = -1.0f;     // perception aim prediction horizon
    float predictionErrorMeters = -1.0f; // deterministic aim-position error
    // Weapon visit cycle. Empty = legacy scored weapon switching.
    std::vector<std::string> weaponCycle;
    std::unordered_map<std::string, int> weaponVisitShots;
    int weaponVisitJitterShots = 0;
    float weaponSwitchDelayMin = -1.0f;  // <0 = use global switchCooldown
    float weaponSwitchDelayMax = -1.0f;
    bool weaponCycleIncludeMelee = false;
    // Target selection weights (<0 = no override).
    float targetStickiness = -1.0f;      // bonus for keeping the current target
    float targetSwitchThreshold = -1.0f; // required score margin to switch
    float lowHealthTargetBias = -1.0f;   // preference for vulnerable targets
    float threatBias = -1.0f;            // preference for dangerous targets
    float distanceTargetBias = -1.0f;    // preference for closer targets
    // Weapon selection weights (<0 = no override).
    float weaponRangeBias = -1.0f;       // fit between weapon range and distance
    float weaponDamageBias = -1.0f;      // preference for high damage
    float weaponSafetyBias = -1.0f;      // preference for safer/ranged weapons
    float weaponSwitchThreshold = -1.0f; // required score margin to switch
    // Melee NPC decision tuning. Negative values preserve legacy defaults.
    int meleeAttackGapTicks = -1; // legacy fixed interval
    int meleeAttackGapMinTicks = -1;
    int meleeAttackGapMaxTicks = -1;
    float meleeAttackRangeMeters = -1.0f;
    std::unordered_map<std::string, float> meleeMoveWeights;
    // Pursuit after line of sight is lost. String values are documented in JSON.
    std::string pursuitMode = "last_known_position";
    bool continueThroughCover = true;
    bool pursueLastKnownPosition = true;
    std::string afterReachingLastKnown = "look_around";
    int pursuitSearchTicks = 600;      // fixed 60 Hz ticks after reaching memory
    // Target information through cover. String values are documented in JSON.
    std::string informationMode = "memory";
    int radarDelayTicks = 0;
    float radarErrorMeters = 0.0f;
    std::string radarMemoryMode = "normal";
    int radarMemoryTicks = 1800;
    int rememberedPathPoints = 12;
    bool continuePredictedPath = false;
    // ── Movement replanning + commitment (owned here, consumed by the shared
    // NpcNavigator). -1 on the two timers = "no override" so old profiles keep
    // the compiled compatibility defaults (0.9 s / 2.5 m). The commitment
    // fields carry concrete defaults, so a profile that omits the nested
    // `movement_commitment` object still gets a valid committed pursuit.
    float repathIntervalSeconds = -1.0f;      // <0 = no override
    float goalMoveThresholdMeters = -1.0f;    // <0 = no override
    bool commitmentEnabled = true;
    float commitmentDirectionSeconds = 10.0f;
    float commitmentProgressCheckSeconds = 1.0f;
    float commitmentMinimumProgressMeters = 0.5f;
    float commitmentCandidateDistanceMeters = 20.0f;
    bool commitmentAllowReverse = false;
    bool commitmentAvoidRecentPath = true;
    float commitmentRecentPathAvoidRadius = 5.0f;
    bool commitmentVisibleEnemyAllowsCombatMovement = true;
    float commitmentForwardBias = 2.0f;
    float commitmentTargetProgressBias = 4.0f;
    float commitmentOpenDistanceBias = 6.0f;
    float commitmentReversePenalty = 8.0f;
    // Persistent exploration target distance ahead of the actor (Explore goal),
    // and the distance at which it counts as reached. Metres.
    float travelTargetDistanceMeters = 60.0f;
    float travelTargetReachedMeters = 4.0f;

    // ── General group/focus behavior (see npc-group-behavior.md) ─────────
    // A role references this profile; the shared TeamBrain consumes it. All
    // default off so existing profiles keep per-actor behavior unchanged.
    // Fun Counter Strike objective rush: use the known route directly and dash
    // whenever the shared ability is available. Does not change human movement.
    bool objectiveRush = false;
    bool focusEnabled = false;               // participate in TeamFocus
    std::string focusMode = "hostile_team";  // hostile_team | priority_then_hostile
    bool swarm = false;                      // take firing slots around the focus
    float cohesion = 0.0f;                   // pull toward squad anchor [0,1]
    float spreadRadiusMeters = 6.0f;         // distance between slots
    std::string approachStyle = "arc";       // direct | arc | flank | sectors
    // Target-relative sectors: 0/1 disables; 4 = front/right/back/left.
    int approachDirections = 0;
    int approachReassignTicks = 300;
    float approachDistanceMeters = -1.0f;    // <0 = use spreadRadiusMeters
    int maxAttackersPerTarget = 6;           // cap committed to one focus actor
    float rallyDistanceMeters = 8.0f;        // regroup threshold
    float focusReacquireSeconds = 5.0f;      // decay before focus is area-only
    float slotStickiness = 0.8f;             // resistance to slot changes [0,1]

    // ── Ultra-elite knowledge and aggression (TDM opt-in) ─────────────────
    // Default off. These are gameplay-cheat style advantages for NPCs only.
    bool sharedEnemyKnowledge = false;       // publish the team's living enemy set
    bool enemyPositionsThroughWalls = false; // exact positions for target/route
    bool directRush = false;                 // suppress orbit/pacing while closing
    bool dashToTarget = false;               // dash toward the focus/slot when far
    bool stuckRecovery = false;              // stronger no-progress recovery
    bool pacingPenalty = false;              // penalize zero net movement
    bool symmetricAwareness = false;         // if the player sees me, I see them
    float awarenessRadiusMeters = 0.0f;      // guarantee awareness inside this range
    bool fastestKillWeapon = false;          // score weapons by expected DPS

    // Navigation backend for this actor: "custom" | "compare" | "recast".
    // Empty/"custom" preserves the current authoritative custom planner.
    std::string navigationBackend = "custom";

    // Raw techniques overlay from this profile. Resolved against the skill tier
    // and the global fallback when the profile is resolved for an actor.
    nlohmann::json techniquesJson = nlohmann::json::object();
};

// Resolved combat tuning carried by an NPC for its current life. `active` is
// false when no profile resolved, so callers keep their existing defaults.
struct NpcBehaviorTuning
{
    bool active = false;
    std::string skillTier;
    float difficulty = -1.0f;
    float aimErrorDeg = -1.0f;
    float reactionDelay = 0.0f;
    float fireCadenceMultiplier = 1.0f;
    int fireIntervalTicks = -1;
    float dashChance = -1.0f;
    int dashCooldownTicks = -1;
    int formationSlots = -1;
    float formationRadiusMeters = -1.0f;
    float separationMeters = -1.0f;
    float aggression = -1.0f;
    float preferredRange = -1.0f;
    float turnSpeedDegPerSec = -1.0f;
    float aimLeadSeconds = -1.0f;
    float predictionSeconds = -1.0f;
    float predictionErrorMeters = -1.0f;
    std::vector<std::string> weaponCycle;
    std::unordered_map<std::string, int> weaponVisitShots;
    int weaponVisitJitterShots = 0;
    float weaponSwitchDelayMin = -1.0f;
    float weaponSwitchDelayMax = -1.0f;
    bool weaponCycleIncludeMelee = false;
    // Target selection (neutral defaults reproduce nearest-target behavior).
    float targetStickiness = 0.0f;
    float targetSwitchThreshold = 0.0f;
    float lowHealthTargetBias = 0.0f;
    float threatBias = 0.0f;
    float distanceTargetBias = 1.0f;
    // Weapon selection.
    float weaponRangeBias = 1.0f;
    float weaponDamageBias = 0.0f;
    float weaponSafetyBias = 0.0f;
    float weaponSwitchThreshold = 0.0f;
    std::string pursuitMode = "last_known_position";
    bool continueThroughCover = true;
    bool pursueLastKnownPosition = true;
    std::string afterReachingLastKnown = "look_around";
    int pursuitSearchTicks = 600;
    std::string informationMode = "memory";
    int radarDelayTicks = 0;
    float radarErrorMeters = 0.0f;
    std::string radarMemoryMode = "normal";
    int radarMemoryTicks = 1800;
    int rememberedPathPoints = 12;
    bool continuePredictedPath = false;
    // Movement replanning + commitment, resolved to concrete values. Older
    // profiles resolve to the compatibility defaults (0.9 s / 2.5 m).
    float repathIntervalSeconds = 0.9f;
    float goalMoveThresholdMeters = 2.5f;
    bool commitmentEnabled = true;
    float commitmentDirectionSeconds = 10.0f;
    float commitmentProgressCheckSeconds = 1.0f;
    float commitmentMinimumProgressMeters = 0.5f;
    float commitmentCandidateDistanceMeters = 20.0f;
    bool commitmentAllowReverse = false;
    bool commitmentAvoidRecentPath = true;
    float commitmentRecentPathAvoidRadius = 5.0f;
    bool commitmentVisibleEnemyAllowsCombatMovement = true;
    float commitmentForwardBias = 2.0f;
    float commitmentTargetProgressBias = 4.0f;
    float commitmentOpenDistanceBias = 6.0f;
    float commitmentReversePenalty = 8.0f;
    float travelTargetDistanceMeters = 60.0f;
    float travelTargetReachedMeters = 4.0f;

    // General group/focus behavior (see npc-group-behavior.md). Default off.
    bool objectiveRush = false;
    bool focusEnabled = false;
    std::string focusMode = "hostile_team";
    bool swarm = false;
    float cohesion = 0.0f;
    float spreadRadiusMeters = 6.0f;
    std::string approachStyle = "arc";
    int approachDirections = 0;
    int approachReassignTicks = 300;
    float approachDistanceMeters = -1.0f;
    int maxAttackersPerTarget = 6;
    float rallyDistanceMeters = 8.0f;
    float focusReacquireSeconds = 5.0f;
    float slotStickiness = 0.8f;
    // Ultra-elite knowledge and aggression. Default off; TDM opts in.
    bool sharedEnemyKnowledge = false;
    bool enemyPositionsThroughWalls = false;
    bool directRush = false;
    bool dashToTarget = false;
    bool stuckRecovery = false;
    bool pacingPenalty = false;
    bool symmetricAwareness = false;
    float awarenessRadiusMeters = 0.0f;
    bool fastestKillWeapon = false;
    // Navigation backend for this actor: "custom" | "compare" | "recast".
    std::string navigationBackend = "custom";
    // Resolved movement-technique numbers for this profile. C++ reads these;
    // the JSON profiles own the values.
    NpcTechniqueTuning techniques;
};

class BehaviorProfileRegistry
{
public:
    static BehaviorProfileRegistry& instance();

    bool load(const std::string& path = "config/behavior-profiles.json");
    bool pollReload();
    uint64_t revision() const { return mRevision; }

    const BehaviorProfileDefinition* get(const std::string& id) const;
    const BehaviorProfileDefinition* getSkillTier(const std::string& id) const;
    const std::vector<BehaviorProfileDefinition>& all() const { return mProfiles; }

private:
    BehaviorProfileRegistry() = default;

    std::vector<BehaviorProfileDefinition> mProfiles;
    std::unordered_map<std::string, int> mIndexById;
    std::unordered_map<std::string, BehaviorProfileDefinition> mSkillTiers;
    std::string mPath = "config/behavior-profiles.json";
    std::filesystem::file_time_type mLastWrite{};
    uint64_t mRevision = 0;
    bool mWatchLogged = false;
};

// Resolve a profile id to a value struct. Unknown/empty id -> active=false.
NpcBehaviorTuning resolveNpcBehavior(const std::string& id);

// World-independent selftest for behavior-profile parsing: defaults when the
// movement/commitment fields are omitted, clamping with a validation warning,
// and the compatibility defaults (repath 0.9 s / goal threshold 2.5 m).
bool behaviorProfileSelfTest(std::string& report);
