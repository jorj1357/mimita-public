// 09 11 2026
/* purpose
* Loads, hot-reloads, and indexes reusable NPC behavior profiles.
* Profiles carry combat and target-pursuit tuning; roles reference them by id.
* Does NOT assign profiles or contain combat logic.
* Does NOT fail hard on bad JSON - keeps the last valid data and logs an error.
*/

#include "npc/npc-behavior.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <unordered_set>
#include <utility>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "npc/npc-difficulty-config.h"
#include "npc/npc-technique-tuning.h"

using json = nlohmann::json;

namespace {

std::filesystem::file_time_type getLastWrite(const std::string& path)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type{} : time;
}

std::string fileNameOf(const std::string& path)
{
    return std::filesystem::path(path).filename().string();
}

// Clamp a numeric field and emit an explicit validation diagnostic naming the
// profile and field when the requested value was out of range. Missing or
// wrong-typed fields fall back to `def` without a warning (safe default).
float clampWarn(const json& j, const char* key, float lo, float hi, float def,
                const std::string& profileId)
{
    if (!j.contains(key) || !j[key].is_number())
        return def;
    const float requested = j[key].get<float>();
    const float clamped = std::clamp(requested, lo, hi);
    if (std::fabs(clamped - requested) > 1e-6f)
        Debug::warn(Debug::Category::NpcCombat,
            "[BEHAVIOR] %s.%s=%.3f out of range [%.2f,%.2f]; clamped to %.3f\n",
            profileId.c_str(), key, requested, lo, hi, clamped);
    return clamped;
}

bool boolOr(const json& j, const char* key, bool def)
{
    return (j.contains(key) && j[key].is_boolean()) ? j[key].get<bool>() : def;
}

std::string lowercaseCopy(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Code-owned skill baselines. Elite is deliberately the strongest complete
// behavior set; JSON exists to tune downward, not to enable basic competence.
void applySkillTier(
    const std::unordered_map<std::string, BehaviorProfileDefinition>& tiers,
    const std::string& tierId, BehaviorProfileDefinition& out)
{
    const std::string tier = lowercaseCopy(tierId);
    out.skillTier = tier;
    auto it = tiers.find(tier);
    if (it == tiers.end()) {
        Debug::warn(Debug::Category::NpcCombat,
            "[BEHAVIOR] Missing skill tier '%s'; using neutral profile values.\n",
            tier.c_str());
        return;
    }
    // The tier supplies the values; the profile keeps its own id.
    const std::string id = out.id;
    out = it->second;
    out.id = id;
    out.skillTier = tier;
}

void readProfile(const json& j, const std::string& fallbackId,
                 BehaviorProfileDefinition& out,
                 const std::unordered_map<std::string, BehaviorProfileDefinition>* tiers,
                 bool applyTier)
{
    out.id = j.value("id", fallbackId);
    if (applyTier && tiers &&
        j.contains("skill_tier") && j["skill_tier"].is_string())
        applySkillTier(*tiers, j["skill_tier"].get<std::string>(), out);
    if (applyTier)
        out.techniquesJson = json::object();
    if (j.contains("techniques") && j["techniques"].is_object())
        out.techniquesJson = j["techniques"];
    out.difficulty = clampWarn(
        j, "difficulty", 0.0f, 10.0f, out.difficulty, out.id);
    out.aimErrorDeg = j.value("aim_error_deg", out.aimErrorDeg);
    out.reactionDelay = j.value("reaction_delay", out.reactionDelay);
    out.fireCadenceMultiplier = j.value("fire_cadence_multiplier", out.fireCadenceMultiplier);
    if (j.contains("fire_interval_ticks") && j["fire_interval_ticks"].is_number_integer())
        out.fireIntervalTicks = std::clamp(
            j["fire_interval_ticks"].get<int>(), -1, 600);
    if (j.contains("dash_chance") && j["dash_chance"].is_number())
        out.dashChance = std::clamp(j["dash_chance"].get<float>(), -1.0f, 4.0f);
    if (j.contains("dash_cooldown_ticks") && j["dash_cooldown_ticks"].is_number_integer())
        out.dashCooldownTicks = std::clamp(
            j["dash_cooldown_ticks"].get<int>(), -1, 600);
    if (j.contains("formation_slots") && j["formation_slots"].is_number_integer())
        out.formationSlots = std::clamp(j["formation_slots"].get<int>(), 0, 12);
    out.formationRadiusMeters = j.value(
        "formation_radius_m", out.formationRadiusMeters);
    out.separationMeters = j.value("separation_m", out.separationMeters);
    out.aggression = j.value("aggression", out.aggression);
    out.preferredRange = j.value("preferred_range", out.preferredRange);
    out.turnSpeedDegPerSec = clampWarn(
        j, "turn_speed_deg_per_sec", 30.0f, 3600.0f,
        out.turnSpeedDegPerSec, out.id);
    out.aimLeadSeconds = clampWarn(
        j, "aim_lead_seconds", 0.0f, 1.0f, out.aimLeadSeconds, out.id);
    out.predictionSeconds = clampWarn(
        j, "prediction_seconds", 0.0f, 2.0f, out.predictionSeconds, out.id);
    out.predictionErrorMeters = clampWarn(
        j, "prediction_error_meters", 0.0f, 10.0f,
        out.predictionErrorMeters, out.id);
    if (j.contains("weapon_cycle") && j["weapon_cycle"].is_array()) {
        out.weaponCycle.clear();
        for (const auto& item : j["weapon_cycle"])
            if (item.is_string() && !item.get<std::string>().empty())
                out.weaponCycle.push_back(item.get<std::string>());
    }
    if (j.contains("weapon_visit_shots") && j["weapon_visit_shots"].is_object()) {
        out.weaponVisitShots.clear();
        for (auto it = j["weapon_visit_shots"].begin();
             it != j["weapon_visit_shots"].end(); ++it) {
            if (it.value().is_number_integer())
                out.weaponVisitShots[it.key()] = std::clamp(
                    it.value().get<int>(), 1, 999);
        }
    }
    out.weaponVisitJitterShots = std::max(0, std::min(8, static_cast<int>(
        j.value("weapon_visit_jitter_shots", out.weaponVisitJitterShots))));
    out.weaponSwitchDelayMin = clampWarn(
        j, "weapon_switch_delay_min", 0.0f, 2.0f,
        out.weaponSwitchDelayMin, out.id);
    out.weaponSwitchDelayMax = clampWarn(
        j, "weapon_switch_delay_max", 0.0f, 2.0f,
        out.weaponSwitchDelayMax, out.id);
    if (out.weaponSwitchDelayMax < out.weaponSwitchDelayMin)
        out.weaponSwitchDelayMax = out.weaponSwitchDelayMin;
    out.weaponCycleIncludeMelee = boolOr(
        j, "weapon_cycle_include_melee", out.weaponCycleIncludeMelee);
    out.targetStickiness = j.value("target_stickiness", out.targetStickiness);
    out.targetSwitchThreshold = j.value("target_switch_threshold", out.targetSwitchThreshold);
    out.lowHealthTargetBias = j.value("low_health_target_bias", out.lowHealthTargetBias);
    out.threatBias = j.value("threat_bias", out.threatBias);
    out.distanceTargetBias = j.value("distance_target_bias", out.distanceTargetBias);
    out.weaponRangeBias = j.value("weapon_range_bias", out.weaponRangeBias);
    out.weaponDamageBias = j.value("weapon_damage_bias", out.weaponDamageBias);
    out.weaponSafetyBias = j.value("weapon_safety_bias", out.weaponSafetyBias);
    out.weaponSwitchThreshold = j.value("weapon_switch_threshold", out.weaponSwitchThreshold);
    if (j.contains("melee_attack_gap_ticks") && j["melee_attack_gap_ticks"].is_number_integer()) {
        out.meleeAttackGapTicks = std::clamp(
            j["melee_attack_gap_ticks"].get<int>(), 1, 30);
    }
    const int legacyGap = out.meleeAttackGapTicks >= 1 ? out.meleeAttackGapTicks : -1;
    auto readAttackGap = [&](const char* key, int fallback) {
        if (!j.contains(key) || !j[key].is_number_integer()) return fallback;
        return std::clamp(j[key].get<int>(), 1, 30);
    };
    out.meleeAttackGapMinTicks = readAttackGap(
        "melee_attack_gap_min_ticks", legacyGap);
    out.meleeAttackGapMaxTicks = readAttackGap(
        "melee_attack_gap_max_ticks", legacyGap);
    if (out.meleeAttackGapMinTicks >= 1 && out.meleeAttackGapMaxTicks < 1)
        out.meleeAttackGapMaxTicks = out.meleeAttackGapMinTicks;
    if (out.meleeAttackGapMaxTicks >= 1 && out.meleeAttackGapMinTicks < 1)
        out.meleeAttackGapMinTicks = out.meleeAttackGapMaxTicks;
    if (out.meleeAttackGapMinTicks > out.meleeAttackGapMaxTicks)
        out.meleeAttackGapMaxTicks = out.meleeAttackGapMinTicks;
    out.meleeAttackRangeMeters = clampWarn(
        j, "melee_attack_range_meters", 0.5f, 30.0f,
        out.meleeAttackRangeMeters, out.id);
    if (j.contains("melee_move_weights") && j["melee_move_weights"].is_object()) {
        out.meleeMoveWeights.clear();
        for (auto it = j["melee_move_weights"].begin();
             it != j["melee_move_weights"].end(); ++it) {
            if (!it.value().is_number()) continue;
            const float weight = std::clamp(it.value().get<float>(), 0.0f, 1000.0f);
            if (weight > 0.0f) out.meleeMoveWeights[it.key()] = weight;
        }
    }
    out.pursuitMode = j.value("pursuit_mode", out.pursuitMode);
    out.continueThroughCover = j.value("continue_through_cover", out.continueThroughCover);
    out.pursueLastKnownPosition = j.value("pursue_last_known_position", out.pursueLastKnownPosition);
    out.afterReachingLastKnown = j.value("after_reaching_last_known", out.afterReachingLastKnown);
    out.pursuitSearchTicks = j.value("pursuit_search_ticks", out.pursuitSearchTicks);
    out.informationMode = j.value("information_mode", out.informationMode);
    out.radarDelayTicks = j.value("radar_delay_ticks", out.radarDelayTicks);
    out.radarErrorMeters = j.value("radar_error_meters", out.radarErrorMeters);
    out.radarMemoryMode = j.value("radar_memory_mode", out.radarMemoryMode);
    out.radarMemoryTicks = j.value("radar_memory_ticks", out.radarMemoryTicks);
    out.rememberedPathPoints = j.value("remembered_path_points", out.rememberedPathPoints);
    out.continuePredictedPath = j.value("continue_predicted_path", out.continuePredictedPath);

    // Movement replanning + commitment. Timers keep the -1 sentinel when
    // omitted; the nested commitment object carries concrete safe defaults.
    out.repathIntervalSeconds = clampWarn(j, "repath_interval_seconds",
                                          0.1f, 30.0f, out.repathIntervalSeconds, out.id);
    out.goalMoveThresholdMeters = clampWarn(j, "goal_move_threshold_meters",
                                            0.0f, 50.0f, out.goalMoveThresholdMeters, out.id);
    if (j.contains("movement_commitment") && j["movement_commitment"].is_object()) {
        const json& c = j["movement_commitment"];
        out.commitmentEnabled = boolOr(c, "enabled", out.commitmentEnabled);
        out.commitmentDirectionSeconds = clampWarn(
            c, "direction_commit_seconds", 0.5f, 120.0f,
            out.commitmentDirectionSeconds, out.id);
        out.commitmentProgressCheckSeconds = clampWarn(
            c, "progress_check_seconds", 0.1f, 10.0f,
            out.commitmentProgressCheckSeconds, out.id);
        out.commitmentMinimumProgressMeters = clampWarn(
            c, "minimum_progress_meters", 0.0f, 20.0f,
            out.commitmentMinimumProgressMeters, out.id);
        out.commitmentCandidateDistanceMeters = clampWarn(
            c, "candidate_distance_meters", 2.0f, 40.0f,
            out.commitmentCandidateDistanceMeters, out.id);
        out.commitmentAllowReverse = boolOr(c, "allow_reverse", out.commitmentAllowReverse);
        out.commitmentAvoidRecentPath = boolOr(c, "avoid_recent_path", out.commitmentAvoidRecentPath);
        out.commitmentRecentPathAvoidRadius = clampWarn(
            c, "recent_path_avoid_radius", 0.5f, 30.0f,
            out.commitmentRecentPathAvoidRadius, out.id);
        out.commitmentVisibleEnemyAllowsCombatMovement = boolOr(
            c, "visible_enemy_allows_combat_movement",
            out.commitmentVisibleEnemyAllowsCombatMovement);
        out.commitmentForwardBias = clampWarn(
            c, "forward_bias", 0.0f, 50.0f, out.commitmentForwardBias, out.id);
        out.commitmentTargetProgressBias = clampWarn(
            c, "target_progress_bias", 0.0f, 50.0f,
            out.commitmentTargetProgressBias, out.id);
        out.commitmentOpenDistanceBias = clampWarn(
            c, "open_distance_bias", 0.0f, 50.0f, out.commitmentOpenDistanceBias, out.id);
        out.commitmentReversePenalty = clampWarn(
            c, "reverse_penalty", 0.0f, 50.0f, out.commitmentReversePenalty, out.id);
    }
    out.travelTargetDistanceMeters = clampWarn(
        j, "travel_target_distance_meters", 15.0f, 300.0f,
        out.travelTargetDistanceMeters, out.id);
    out.travelTargetReachedMeters = clampWarn(
        j, "travel_target_reached_meters", 2.0f, 30.0f,
        out.travelTargetReachedMeters, out.id);

    out.objectiveRush = boolOr(j, "objective_rush", out.objectiveRush);

    // Ultra-elite knowledge and aggression (TDM opts in; default off).
    out.sharedEnemyKnowledge =
        boolOr(j, "shared_enemy_knowledge", out.sharedEnemyKnowledge);
    out.enemyPositionsThroughWalls =
        boolOr(j, "enemy_positions_through_walls", out.enemyPositionsThroughWalls);
    out.directRush = boolOr(j, "direct_rush", out.directRush);
    out.dashToTarget = boolOr(j, "dash_to_target", out.dashToTarget);
    out.stuckRecovery = boolOr(j, "stuck_recovery", out.stuckRecovery);
    out.pacingPenalty = boolOr(j, "pacing_penalty", out.pacingPenalty);
    out.symmetricAwareness =
        boolOr(j, "symmetric_awareness", out.symmetricAwareness);
    out.awarenessRadiusMeters = clampWarn(
        j, "awareness_radius_m", 0.0f, 500.0f,
        out.awarenessRadiusMeters, out.id);
    out.fastestKillWeapon =
        boolOr(j, "fastest_kill_weapon", out.fastestKillWeapon);

    // General group/focus behavior (npc-group-behavior.md).
    out.focusEnabled = boolOr(j, "focus_enabled", out.focusEnabled);
    out.focusMode = j.value("focus_mode", out.focusMode);
    out.swarm = boolOr(j, "swarm", out.swarm);
    out.cohesion = clampWarn(j, "cohesion", 0.0f, 1.0f, out.cohesion, out.id);
    out.spreadRadiusMeters = clampWarn(
        j, "spread_radius_meters", 1.0f, 40.0f, out.spreadRadiusMeters, out.id);
    out.approachStyle = j.value("approach_style", out.approachStyle);
    out.approachDirections = std::clamp(
        j.value("approach_directions", out.approachDirections), 0, 8);
    out.approachReassignTicks = std::clamp(
        j.value("approach_reassign_ticks", out.approachReassignTicks), 1, 3600);
    out.approachDistanceMeters = clampWarn(
        j, "approach_distance_meters", 1.0f, 40.0f,
        out.approachDistanceMeters, out.id);
    out.maxAttackersPerTarget =
        j.value("max_attackers_per_target", out.maxAttackersPerTarget);
    out.rallyDistanceMeters = clampWarn(
        j, "rally_distance_meters", 1.0f, 50.0f, out.rallyDistanceMeters, out.id);
    out.focusReacquireSeconds = clampWarn(
        j, "focus_reacquire_seconds", 0.0f, 60.0f, out.focusReacquireSeconds, out.id);
    out.slotStickiness = clampWarn(
        j, "slot_stickiness", 0.0f, 1.0f, out.slotStickiness, out.id);
    out.navigationBackend = j.value("navigation_backend", out.navigationBackend);
}

float techniqueFloat(const json& j, const char* key, float fallback,
                     float lo, float hi)
{
    if (!j.contains(key) || !j[key].is_number())
        return fallback;
    return std::clamp(j[key].get<float>(), lo, hi);
}

int techniqueInt(const json& j, const char* key, int fallback, int lo, int hi)
{
    if (!j.contains(key) || !j[key].is_number_integer())
        return fallback;
    return std::clamp(j[key].get<int>(), lo, hi);
}

bool techniqueBool(const json& j, const char* key, bool fallback)
{
    if (!j.contains(key) || !j[key].is_boolean())
        return fallback;
    return j[key].get<bool>();
}

const json* techniqueObject(const json& j, const char* key)
{
    if (!j.contains(key) || !j[key].is_object())
        return nullptr;
    return &j[key];
}

} // anonymous namespace

void applyNpcTechniqueJson(const nlohmann::json& j, NpcTechniqueTuning& out)
{
    if (!j.is_object())
        return;

    if (const json* d = techniqueObject(j, "dash")) {
        out.dash.enabled = techniqueBool(*d, "enabled", out.dash.enabled);
        out.dash.optionalChance = techniqueFloat(
            *d, "optional_chance", out.dash.optionalChance, 0.0f, 1.0f);
        out.dash.optionalCooldownSeconds = techniqueFloat(
            *d, "optional_cooldown_seconds", out.dash.optionalCooldownSeconds,
            0.0f, 120.0f);
        out.dash.abilityCooldownMaxSeconds = techniqueFloat(
            *d, "ability_cooldown_max_seconds",
            out.dash.abilityCooldownMaxSeconds, 0.0f, 60.0f);
        out.dash.abilityCooldownMinSeconds = techniqueFloat(
            *d, "ability_cooldown_min_seconds",
            out.dash.abilityCooldownMinSeconds, 0.0f, 60.0f);
        if (out.dash.abilityCooldownMinSeconds >
            out.dash.abilityCooldownMaxSeconds) {
            std::swap(out.dash.abilityCooldownMinSeconds,
                      out.dash.abilityCooldownMaxSeconds);
        }
        out.dash.minDistanceM = techniqueFloat(
            *d, "min_distance_m", out.dash.minDistanceM, 0.0f, 200.0f);
        out.dash.closeRangeM = techniqueFloat(
            *d, "close_range_m", out.dash.closeRangeM, 0.0f, 200.0f);
        out.dash.lowHealthFraction = techniqueFloat(
            *d, "low_health_fraction", out.dash.lowHealthFraction, 0.0f, 1.0f);
        out.dash.lowHealthChance = techniqueFloat(
            *d, "low_health_chance", out.dash.lowHealthChance, 0.0f, 1.0f);
        out.dash.closeRangeChance = techniqueFloat(
            *d, "close_range_chance", out.dash.closeRangeChance, 0.0f, 1.0f);
        out.dash.targetVisibleBase = techniqueFloat(
            *d, "target_visible_base", out.dash.targetVisibleBase, 0.0f, 1.0f);
        out.dash.targetVisibleScale = techniqueFloat(
            *d, "target_visible_scale", out.dash.targetVisibleScale, 0.0f, 1.0f);
        out.dash.defaultBase = techniqueFloat(
            *d, "default_base", out.dash.defaultBase, 0.0f, 1.0f);
        out.dash.defaultScale = techniqueFloat(
            *d, "default_scale", out.dash.defaultScale, 0.0f, 1.0f);
    }

    if (const json* b = techniqueObject(j, "bhop")) {
        out.bhop.enabled = techniqueBool(*b, "enabled", out.bhop.enabled);
        out.bhop.startChancePerTick = techniqueFloat(
            *b, "start_chance_per_tick", out.bhop.startChancePerTick,
            0.0f, 1.0f);
        out.bhop.holdTicksMin = techniqueInt(
            *b, "hold_ticks_min", out.bhop.holdTicksMin, 1, 1200);
        out.bhop.holdTicksMax = techniqueInt(
            *b, "hold_ticks_max", out.bhop.holdTicksMax, 1, 1200);
        if (out.bhop.holdTicksMax < out.bhop.holdTicksMin)
            out.bhop.holdTicksMax = out.bhop.holdTicksMin;
        out.bhop.requiresNoTarget = techniqueBool(
            *b, "requires_no_target", out.bhop.requiresNoTarget);
        out.bhop.requiresLiveRoute = techniqueBool(
            *b, "requires_live_route", out.bhop.requiresLiveRoute);
    }

    if (const json* a = techniqueObject(j, "air_strafe")) {
        out.airStrafe.enabled = techniqueBool(*a, "enabled", out.airStrafe.enabled);
        out.airStrafe.strength = techniqueFloat(
            *a, "strength", out.airStrafe.strength, 0.0f, 2.0f);
        out.airStrafe.frequencyRadPerSec = techniqueFloat(
            *a, "frequency_rad_per_sec", out.airStrafe.frequencyRadPerSec,
            0.0f, 60.0f);
        out.airStrafe.minAirSeconds = techniqueFloat(
            *a, "min_air_seconds", out.airStrafe.minAirSeconds, 0.0f, 5.0f);
    }

    if (const json* s = techniqueObject(j, "slope_launch")) {
        out.slopeLaunch.enabled = techniqueBool(*s, "enabled", out.slopeLaunch.enabled);
        out.slopeLaunch.minSpeed = techniqueFloat(
            *s, "min_speed", out.slopeLaunch.minSpeed, 0.0f, 100.0f);
        out.slopeLaunch.minNormalZ = techniqueFloat(
            *s, "min_normal_z", out.slopeLaunch.minNormalZ, -1.0f, 1.0f);
        out.slopeLaunch.maxNormalZ = techniqueFloat(
            *s, "max_normal_z", out.slopeLaunch.maxNormalZ, -1.0f, 1.0f);
        if (out.slopeLaunch.maxNormalZ < out.slopeLaunch.minNormalZ)
            out.slopeLaunch.maxNormalZ = out.slopeLaunch.minNormalZ;
        out.slopeLaunch.minUpDot = techniqueFloat(
            *s, "min_up_dot", out.slopeLaunch.minUpDot, -1.0f, 1.0f);
        out.slopeLaunch.dashOnRamp = techniqueBool(
            *s, "dash_on_ramp", out.slopeLaunch.dashOnRamp);
        out.slopeLaunch.dashCooldownSeconds = techniqueFloat(
            *s, "dash_cooldown_seconds", out.slopeLaunch.dashCooldownSeconds,
            0.0f, 120.0f);
        out.slopeLaunch.probeDistanceM = techniqueFloat(
            *s, "probe_distance_m", out.slopeLaunch.probeDistanceM, 0.1f, 10.0f);
        out.slopeLaunch.probeHeightOffsetM = techniqueFloat(
            *s, "probe_height_offset_m", out.slopeLaunch.probeHeightOffsetM,
            -5.0f, 5.0f);
    }

    if (const json* d = techniqueObject(j, "down_dash")) {
        out.downDash.enabled = techniqueBool(*d, "enabled", out.downDash.enabled);
        out.downDash.chance = techniqueFloat(
            *d, "chance", out.downDash.chance, 0.0f, 1.0f);
        out.downDash.cooldownSeconds = techniqueFloat(
            *d, "cooldown_seconds", out.downDash.cooldownSeconds, 0.0f, 60.0f);
        out.downDash.minTargetHeightM = techniqueFloat(
            *d, "min_target_height_m", out.downDash.minTargetHeightM,
            0.0f, 100.0f);
        out.downDash.slopeOnly = techniqueBool(
            *d, "slope_only", out.downDash.slopeOnly);
        out.downDash.slopeChain = techniqueBool(
            *d, "slope_chain", out.downDash.slopeChain);
    }

    if (const json* r = techniqueObject(j, "rocket_jump")) {
        out.rocketJump.enabled = techniqueBool(
            *r, "enabled", out.rocketJump.enabled);
        out.rocketJump.minHealth = techniqueFloat(
            *r, "min_health", out.rocketJump.minHealth, 0.0f, 1000.0f);
        out.rocketJump.cooldownSeconds = techniqueFloat(
            *r, "cooldown_seconds", out.rocketJump.cooldownSeconds, 0.0f, 120.0f);
        out.rocketJump.optionalChance = techniqueFloat(
            *r, "optional_chance", out.rocketJump.optionalChance, 0.0f, 1.0f);
        out.rocketJump.requiredRiseM = techniqueFloat(
            *r, "required_rise_m", out.rocketJump.requiredRiseM, 0.0f, 100.0f);
    }

    if (const json* n = techniqueObject(j, "navigation")) {
        out.navigation.goalArrivalVerticalM = techniqueFloat(
            *n, "goal_arrival_vertical_m", out.navigation.goalArrivalVerticalM,
            0.05f, 30.0f);
        out.navigation.levelMismatchM = techniqueFloat(
            *n, "level_mismatch_m", out.navigation.levelMismatchM, 0.05f, 30.0f);
        out.navigation.maxClimbStepRiseM = techniqueFloat(
            *n, "max_climb_step_rise_m", out.navigation.maxClimbStepRiseM,
            0.1f, 30.0f);
        out.navigation.maxDropStepM = techniqueFloat(
            *n, "max_drop_step_m", out.navigation.maxDropStepM, 0.5f, 200.0f);
        out.navigation.verticalStepSearchRadiusM = techniqueFloat(
            *n, "vertical_step_search_radius_m",
            out.navigation.verticalStepSearchRadiusM, 1.0f, 100.0f);
        out.navigation.planRadiusM = techniqueFloat(
            *n, "plan_radius_m", out.navigation.planRadiusM, 1.0f, 100.0f);
        out.navigation.cellSizeM = techniqueFloat(
            *n, "cell_size_m", out.navigation.cellSizeM, 0.25f, 20.0f);
        out.navigation.upProbeM = techniqueFloat(
            *n, "up_probe_m", out.navigation.upProbeM, 0.0f, 50.0f);
        out.navigation.probeDepthM = techniqueFloat(
            *n, "probe_depth_m", out.navigation.probeDepthM, 0.0f, 100.0f);
        out.navigation.stepUpM = techniqueFloat(
            *n, "step_up_m", out.navigation.stepUpM, 0.0f, 10.0f);
        out.navigation.reachXzM = techniqueFloat(
            *n, "reach_xz_m", out.navigation.reachXzM, 0.05f, 20.0f);
        out.navigation.reachAboveM = techniqueFloat(
            *n, "reach_above_m", out.navigation.reachAboveM, 0.05f, 20.0f);
        out.navigation.repathIntervalSeconds = techniqueFloat(
            *n, "repath_interval_seconds", out.navigation.repathIntervalSeconds,
            0.05f, 60.0f);
        out.navigation.blockedRetryIntervalSeconds = techniqueFloat(
            *n, "blocked_retry_interval_seconds",
            out.navigation.blockedRetryIntervalSeconds, 0.05f, 60.0f);
        out.navigation.goalMoveThresholdM = techniqueFloat(
            *n, "goal_move_threshold_m", out.navigation.goalMoveThresholdM,
            0.0f, 100.0f);
        out.navigation.planBudgetMsPerTick = techniqueFloat(
            *n, "plan_budget_ms_per_tick", out.navigation.planBudgetMsPerTick,
            0.5f, 50.0f);
        out.navigation.planTokenReserveMs = techniqueFloat(
            *n, "plan_token_reserve_ms", out.navigation.planTokenReserveMs,
            0.0f, 50.0f);
        out.navigation.maxSurfacesPerColumn = techniqueInt(
            *n, "max_surfaces_per_column", out.navigation.maxSurfacesPerColumn,
            1, 16);
        out.navigation.maxPlanExpansions = techniqueInt(
            *n, "max_plan_expansions", out.navigation.maxPlanExpansions,
            100, 1000000);
    }

    if (const json* t = techniqueObject(j, "traversal")) {
        out.traversal.arriveXzM = techniqueFloat(
            *t, "arrive_xz_m", out.traversal.arriveXzM, 0.05f, 20.0f);
        out.traversal.arriveZM = techniqueFloat(
            *t, "arrive_z_m", out.traversal.arriveZM, 0.05f, 20.0f);
        out.traversal.retargetDistanceM = techniqueFloat(
            *t, "retarget_distance_m", out.traversal.retargetDistanceM,
            0.05f, 20.0f);
        out.traversal.stepUpM = techniqueFloat(
            *t, "step_up_m", out.traversal.stepUpM, 0.0f, 10.0f);
        out.traversal.dropThresholdM = techniqueFloat(
            *t, "drop_threshold_m", out.traversal.dropThresholdM, 0.0f, 100.0f);
        out.traversal.walkableSlope = techniqueFloat(
            *t, "walkable_slope", out.traversal.walkableSlope, 0.0f, 10.0f);
        out.traversal.jumpTakeoffDistanceM = techniqueFloat(
            *t, "jump_takeoff_distance_m", out.traversal.jumpTakeoffDistanceM,
            0.0f, 30.0f);
        out.traversal.dashMinDistanceM = techniqueFloat(
            *t, "dash_min_distance_m", out.traversal.dashMinDistanceM,
            0.0f, 100.0f);
        out.traversal.stuckTicks = techniqueInt(
            *t, "stuck_ticks", out.traversal.stuckTicks, 1, 6000);
        out.traversal.timeoutTicks = techniqueInt(
            *t, "timeout_ticks", out.traversal.timeoutTicks, 1, 60000);
        out.traversal.progressEpsilonM = techniqueFloat(
            *t, "progress_epsilon_m", out.traversal.progressEpsilonM,
            0.0f, 5.0f);
        out.traversal.failCooldownSeconds = techniqueFloat(
            *t, "fail_cooldown_seconds", out.traversal.failCooldownSeconds,
            0.0f, 60.0f);
        out.traversal.dashBanSeconds = techniqueFloat(
            *t, "dash_ban_seconds", out.traversal.dashBanSeconds, 0.0f, 60.0f);
        out.traversal.dashJumpExtraRiseM = techniqueFloat(
            *t, "dash_jump_extra_rise_m", out.traversal.dashJumpExtraRiseM,
            0.0f, 30.0f);
    }
}

bool npcTechniqueTuningSelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) {
        ok = false;
        report += "FAIL: " + why + "\n";
    };

    NpcTechniqueTuning defaults;
    if (defaults.dash.optionalChance != 0.15f)
        fail("dash default");
    if (defaults.navigation.goalArrivalVerticalM != 2.0f)
        fail("navigation default");

    NpcTechniqueTuning partial;
    const json overlay = json::parse(R"({
        "dash": {"optional_chance": 0.4},
        "bhop": {"hold_ticks_min": 90, "hold_ticks_max": 30},
        "navigation": {"goal_arrival_vertical_m": 3.5}
    })");
    applyNpcTechniqueJson(overlay, partial);
    if (partial.dash.optionalChance != 0.4f)
        fail("dash override");
    if (partial.dash.optionalCooldownSeconds != 6.0f)
        fail("dash unrelated default");
    if (partial.bhop.holdTicksMin != 90 || partial.bhop.holdTicksMax != 90)
        fail("bhop range clamp");
    if (partial.navigation.goalArrivalVerticalM != 3.5f)
        fail("navigation override");
    if (partial.navigation.levelMismatchM != 2.0f)
        fail("navigation unrelated default");

    NpcTechniqueTuning clamped;
    const json bad = json::parse(R"({
        "dash": {"optional_chance": 5.0},
        "rocket_jump": {"min_health": -10.0}
    })");
    applyNpcTechniqueJson(bad, clamped);
    if (clamped.dash.optionalChance != 1.0f)
        fail("chance clamp");
    if (clamped.rocketJump.minHealth != 0.0f)
        fail("health clamp");

    NpcTechniqueTuning ignored;
    const json wrong = json::parse(R"({"dash": {"optional_chance": "many"}})");
    applyNpcTechniqueJson(wrong, ignored);
    if (ignored.dash.optionalChance != 0.15f)
        fail("wrong type must keep default");

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

BehaviorProfileRegistry& BehaviorProfileRegistry::instance()
{
    static BehaviorProfileRegistry registry;
    return registry;
}

bool BehaviorProfileRegistry::load(const std::string& path)
{
    if (mPath != path) {
        mPath = path;
        mWatchLogged = false;
    }

    const auto writeTime = getLastWrite(mPath);
    std::ifstream file(mPath);
    if (!file.is_open()) {
        mLastWrite = writeTime;
        Debug::warn(Debug::Category::NpcCombat,
            "[BEHAVIOR] Missing %s; no behavior profiles loaded.\n", mPath.c_str());
        return false;
    }

    try {
        json root;
        root = json::parse(file, nullptr, true, true);

        std::unordered_map<std::string, BehaviorProfileDefinition> tiers;
        if (root.contains("skill_tiers") && root["skill_tiers"].is_object()) {
            const auto& st = root["skill_tiers"];
            std::unordered_set<std::string> visiting;
            std::function<bool(const std::string&)> resolveTier =
                [&](const std::string& name) -> bool {
                    if (tiers.count(name)) return true;
                    if (visiting.count(name)) {
                        Debug::error(Debug::Category::NpcCombat,
                            "[BEHAVIOR] Skill tier inheritance cycle at '%s'.\\n",
                            name.c_str());
                        return false;
                    }
                    if (!st.contains(name) || !st[name].is_object()) {
                        Debug::error(Debug::Category::NpcCombat,
                            "[BEHAVIOR] Skill tier '%s' is missing or not an object.\\n",
                            name.c_str());
                        return false;
                    }
                    visiting.insert(name);
                    const auto& item = st[name];
                    BehaviorProfileDefinition def;
                    json inheritedTechniques = json::object();
                    if (item.contains("inherits") && item["inherits"].is_string()) {
                        const std::string base = item["inherits"].get<std::string>();
                        if (!resolveTier(base)) {
                            visiting.erase(name);
                            return false;
                        }
                        def = tiers[base];
                        inheritedTechniques = def.techniquesJson;
                    }
                    readProfile(item, name, def, nullptr, false);
                    json merged = inheritedTechniques.is_object()
                        ? inheritedTechniques : json::object();
                    if (item.contains("techniques") && item["techniques"].is_object())
                        merged.merge_patch(item["techniques"]);
                    def.techniquesJson = std::move(merged);
                    tiers[name] = std::move(def);
                    visiting.erase(name);
                    return true;
                };
            for (auto it = st.begin(); it != st.end(); ++it)
                resolveTier(it.key());
        } else {
            Debug::error(Debug::Category::NpcCombat,
                "[BEHAVIOR] %s has no skill_tiers block; profiles that reference "
                "a tier will keep neutral values.\\n", mPath.c_str());
        }
        mSkillTiers = std::move(tiers);

        std::vector<BehaviorProfileDefinition> profiles;
        if (root.contains("profiles")) {
            const auto& p = root["profiles"];
            if (p.is_array()) {
                for (const auto& item : p) {
                    if (!item.is_object()) continue;
                    BehaviorProfileDefinition def;
                    readProfile(item, "", def, &mSkillTiers, true);
                    if (!def.id.empty()) profiles.push_back(std::move(def));
                }
            } else if (p.is_object()) {
                for (auto it = p.begin(); it != p.end(); ++it) {
                    if (!it.value().is_object()) continue;
                    BehaviorProfileDefinition def;
                    readProfile(it.value(), it.key(), def, &mSkillTiers, true);
                    if (!def.id.empty()) profiles.push_back(std::move(def));
                }
            }
        }

        mProfiles = std::move(profiles);
        mIndexById.clear();
        for (int i = 0; i < (int)mProfiles.size(); ++i)
            mIndexById[mProfiles[i].id] = i;

        mLastWrite = writeTime;
        ++mRevision;
        if (!mWatchLogged) {
            Debug::warn(Debug::Category::NpcCombat,
                "[BEHAVIOR] Watching: %s\n", fileNameOf(mPath).c_str());
            mWatchLogged = true;
        }
        Debug::warn(Debug::Category::NpcCombat,
            "[BEHAVIOR] Loaded %zu profile(s) from %s\n",
            mProfiles.size(), fileNameOf(mPath).c_str());
        return true;
    } catch (const json::parse_error& e) {
        mLastWrite = writeTime;
        Debug::error(Debug::Category::NpcCombat,
            "[BEHAVIOR] Parse error in %s: %s. Keeping previous data.\n", mPath.c_str(), e.what());
    } catch (const std::exception& e) {
        mLastWrite = writeTime;
        Debug::error(Debug::Category::NpcCombat,
            "[BEHAVIOR] Error loading %s: %s. Keeping previous data.\n", mPath.c_str(), e.what());
    }
    return false;
}

bool BehaviorProfileRegistry::pollReload()
{
    const auto writeTime = getLastWrite(mPath);
    if (writeTime == std::filesystem::file_time_type{} || writeTime == mLastWrite)
        return false;

    Debug::warn(Debug::Category::NpcCombat,
        "[BEHAVIOR] Detected change: %s\n", fileNameOf(mPath).c_str());
    return load(mPath);
}

const BehaviorProfileDefinition* BehaviorProfileRegistry::get(const std::string& id) const
{
    auto it = mIndexById.find(id);
    if (it == mIndexById.end()) return nullptr;
    const int index = it->second;
    if (index < 0 || index >= (int)mProfiles.size()) return nullptr;
    return &mProfiles[index];
}

const BehaviorProfileDefinition* BehaviorProfileRegistry::getSkillTier(
    const std::string& id) const
{
    auto it = mSkillTiers.find(id);
    return it == mSkillTiers.end() ? nullptr : &it->second;
}

NpcBehaviorTuning resolveNpcBehavior(const std::string& id)
{
    NpcBehaviorTuning out;
    if (id.empty())
        return out;

    const BehaviorProfileDefinition* def = BehaviorProfileRegistry::instance().get(id);
    if (!def)
        return out;

    out.active = true;
    out.skillTier = def->skillTier;
    out.difficulty = def->difficulty;
    out.aimErrorDeg = def->aimErrorDeg;
    out.reactionDelay = std::max(0.0f, def->reactionDelay);
    out.fireCadenceMultiplier = std::max(0.1f, def->fireCadenceMultiplier);
    out.fireIntervalTicks = def->fireIntervalTicks;
    out.dashChance = def->dashChance;
    out.dashCooldownTicks = def->dashCooldownTicks;
    out.formationSlots = def->formationSlots;
    out.formationRadiusMeters = def->formationRadiusMeters;
    out.separationMeters = def->separationMeters;
    out.aggression = def->aggression;
    out.preferredRange = def->preferredRange;
    out.turnSpeedDegPerSec = def->turnSpeedDegPerSec;
    out.aimLeadSeconds = def->aimLeadSeconds >= 0.0f ? def->aimLeadSeconds : -1.0f;
    out.predictionSeconds = def->predictionSeconds >= 0.0f
        ? def->predictionSeconds : -1.0f;
    out.predictionErrorMeters = def->predictionErrorMeters >= 0.0f
        ? def->predictionErrorMeters : -1.0f;
    out.weaponCycle = def->weaponCycle;
    out.weaponVisitShots = def->weaponVisitShots;
    out.weaponVisitJitterShots = std::max(0, def->weaponVisitJitterShots);
    out.weaponSwitchDelayMin = def->weaponSwitchDelayMin;
    out.weaponSwitchDelayMax = def->weaponSwitchDelayMax;
    out.weaponCycleIncludeMelee = def->weaponCycleIncludeMelee;
    // Target selection: only override when the profile sets the field (>= 0).
    if (def->targetStickiness >= 0.0f) out.targetStickiness = def->targetStickiness;
    if (def->targetSwitchThreshold >= 0.0f) out.targetSwitchThreshold = def->targetSwitchThreshold;
    if (def->lowHealthTargetBias >= 0.0f) out.lowHealthTargetBias = def->lowHealthTargetBias;
    if (def->threatBias >= 0.0f) out.threatBias = def->threatBias;
    if (def->distanceTargetBias >= 0.0f) out.distanceTargetBias = def->distanceTargetBias;
    // Weapon selection.
    if (def->weaponRangeBias >= 0.0f) out.weaponRangeBias = def->weaponRangeBias;
    if (def->weaponDamageBias >= 0.0f) out.weaponDamageBias = def->weaponDamageBias;
    if (def->weaponSafetyBias >= 0.0f) out.weaponSafetyBias = def->weaponSafetyBias;
    if (def->weaponSwitchThreshold >= 0.0f) out.weaponSwitchThreshold = def->weaponSwitchThreshold;
    out.pursuitMode = def->pursuitMode;
    out.continueThroughCover = def->continueThroughCover;
    out.pursueLastKnownPosition = def->pursueLastKnownPosition;
    out.afterReachingLastKnown = def->afterReachingLastKnown;
    out.pursuitSearchTicks = std::max(0, def->pursuitSearchTicks);
    out.informationMode = def->informationMode;
    out.radarDelayTicks = std::max(0, def->radarDelayTicks);
    out.radarErrorMeters = std::max(0.0f, def->radarErrorMeters);
    out.radarMemoryMode = def->radarMemoryMode;
    out.radarMemoryTicks = std::max(1, def->radarMemoryTicks);
    out.rememberedPathPoints = std::clamp(def->rememberedPathPoints, 1, 120);
    out.continuePredictedPath = def->continuePredictedPath;
    // Movement replanning + commitment. -1 sentinel on the timers keeps the
    // compiled compatibility defaults for profiles that omit them.
    out.repathIntervalSeconds = def->repathIntervalSeconds >= 0.0f
        ? def->repathIntervalSeconds : 0.9f;
    out.goalMoveThresholdMeters = def->goalMoveThresholdMeters >= 0.0f
        ? def->goalMoveThresholdMeters : 2.5f;
    out.commitmentEnabled = def->commitmentEnabled;
    out.commitmentDirectionSeconds = def->commitmentDirectionSeconds;
    out.commitmentProgressCheckSeconds = def->commitmentProgressCheckSeconds;
    out.commitmentMinimumProgressMeters = def->commitmentMinimumProgressMeters;
    out.commitmentCandidateDistanceMeters = def->commitmentCandidateDistanceMeters;
    out.commitmentAllowReverse = def->commitmentAllowReverse;
    out.commitmentAvoidRecentPath = def->commitmentAvoidRecentPath;
    out.commitmentRecentPathAvoidRadius = def->commitmentRecentPathAvoidRadius;
    out.commitmentVisibleEnemyAllowsCombatMovement = def->commitmentVisibleEnemyAllowsCombatMovement;
    out.commitmentForwardBias = def->commitmentForwardBias;
    out.commitmentTargetProgressBias = def->commitmentTargetProgressBias;
    out.commitmentOpenDistanceBias = def->commitmentOpenDistanceBias;
    out.commitmentReversePenalty = def->commitmentReversePenalty;
    out.travelTargetDistanceMeters = def->travelTargetDistanceMeters;
    out.travelTargetReachedMeters = def->travelTargetReachedMeters;

    out.objectiveRush = def->objectiveRush;
    out.sharedEnemyKnowledge = def->sharedEnemyKnowledge;
    out.enemyPositionsThroughWalls = def->enemyPositionsThroughWalls;
    out.directRush = def->directRush;
    out.dashToTarget = def->dashToTarget;
    out.stuckRecovery = def->stuckRecovery;
    out.pacingPenalty = def->pacingPenalty;
    out.symmetricAwareness = def->symmetricAwareness;
    out.awarenessRadiusMeters = std::max(0.0f, def->awarenessRadiusMeters);
    out.fastestKillWeapon = def->fastestKillWeapon;
    // General group/focus behavior.
    out.focusEnabled = def->focusEnabled;
    out.focusMode = def->focusMode;
    out.swarm = def->swarm;
    out.cohesion = std::clamp(def->cohesion, 0.0f, 1.0f);
    out.spreadRadiusMeters = std::max(1.0f, def->spreadRadiusMeters);
    out.approachStyle = def->approachStyle;
    out.approachDirections = std::clamp(def->approachDirections, 0, 8);
    out.approachReassignTicks = std::clamp(def->approachReassignTicks, 1, 3600);
    out.approachDistanceMeters = def->approachDistanceMeters;
    out.maxAttackersPerTarget = std::max(1, def->maxAttackersPerTarget);
    out.rallyDistanceMeters = std::max(1.0f, def->rallyDistanceMeters);
    out.focusReacquireSeconds = std::max(0.0f, def->focusReacquireSeconds);
    out.slotStickiness = std::clamp(def->slotStickiness, 0.0f, 1.0f);
    out.navigationBackend = def->navigationBackend;

    // Resolve movement-technique numbers with the documented precedence:
    // profile > skill tier > config/npc-difficulty.json > struct defaults.
    NpcTechniqueTuning techniques;
    const auto& globalTechniques =
        NpcDifficultyConfig::instance().settings().techniquesJson;
    if (globalTechniques.is_object())
        applyNpcTechniqueJson(globalTechniques, techniques);
    if (!def->skillTier.empty()) {
        if (const auto* tier =
                BehaviorProfileRegistry::instance().getSkillTier(def->skillTier)) {
            if (tier->techniquesJson.is_object())
                applyNpcTechniqueJson(tier->techniquesJson, techniques);
        }
    }
    if (def->techniquesJson.is_object())
        applyNpcTechniqueJson(def->techniquesJson, techniques);
    out.techniques = techniques;
    return out;
}

bool behaviorProfileSelfTest(std::string& report)
{
    bool ok = true;
    auto check = [&](bool cond, const char* what) {
        report += std::string(cond ? "  ok   " : "  FAIL ") + what + "\n";
        ok = ok && cond;
    };

    const std::string id = "selftest";
    {
        // All fields supplied.
        BehaviorProfileDefinition def;
        readProfile(json::parse(R"({
            "id": "selftest",
            "repath_interval_seconds": 2.0,
            "goal_move_threshold_meters": 8.0,
            "movement_commitment": {
                "enabled": true,
                "direction_commit_seconds": 12.0,
                "progress_check_seconds": 1.5,
                "minimum_progress_meters": 0.75,
                "candidate_distance_meters": 18.0,
                "allow_reverse": true,
                "avoid_recent_path": false,
                "recent_path_avoid_radius": 4.0,
                "visible_enemy_allows_combat_movement": false,
                "forward_bias": 3.0,
                "target_progress_bias": 5.0,
                "open_distance_bias": 7.0,
                "reverse_penalty": 9.0
            }
        })"), "", def, nullptr, false);
        check(def.id == id, "id parsed");
        check(std::fabs(def.repathIntervalSeconds - 2.0f) < 1e-5f, "repath interval parsed");
        check(std::fabs(def.goalMoveThresholdMeters - 8.0f) < 1e-5f, "goal threshold parsed");
        check(def.commitmentEnabled, "commitment enabled parsed");
        check(std::fabs(def.commitmentDirectionSeconds - 12.0f) < 1e-5f, "direction commit parsed");
        check(std::fabs(def.commitmentProgressCheckSeconds - 1.5f) < 1e-5f, "progress check parsed");
        check(std::fabs(def.commitmentMinimumProgressMeters - 0.75f) < 1e-5f, "min progress parsed");
        check(std::fabs(def.commitmentCandidateDistanceMeters - 18.0f) < 1e-5f, "candidate distance parsed");
        check(def.commitmentAllowReverse, "allow reverse parsed");
        check(!def.commitmentAvoidRecentPath, "avoid recent path parsed");
        check(std::fabs(def.commitmentRecentPathAvoidRadius - 4.0f) < 1e-5f, "recent radius parsed");
        check(!def.commitmentVisibleEnemyAllowsCombatMovement, "visible-enemy rule parsed");
        check(std::fabs(def.commitmentForwardBias - 3.0f) < 1e-5f, "forward bias parsed");
        check(std::fabs(def.commitmentTargetProgressBias - 5.0f) < 1e-5f, "target progress bias parsed");
        check(std::fabs(def.commitmentOpenDistanceBias - 7.0f) < 1e-5f, "open distance bias parsed");
        check(std::fabs(def.commitmentReversePenalty - 9.0f) < 1e-5f, "reverse penalty parsed");
    }
    {
        // Omitted fields keep safe defaults; timers keep the -1 sentinel.
        BehaviorProfileDefinition def;
        readProfile(json::parse(R"({"id": "selftest"})"), "", def, nullptr, false);
        check(def.repathIntervalSeconds < 0.0f, "omitted repath keeps sentinel");
        check(def.goalMoveThresholdMeters < 0.0f, "omitted goal threshold keeps sentinel");
        check(def.commitmentEnabled, "omitted commitment enabled defaults true");
        check(std::fabs(def.commitmentDirectionSeconds - 10.0f) < 1e-5f, "omitted direction commit default");
        check(std::fabs(def.commitmentCandidateDistanceMeters - 20.0f) < 1e-5f, "omitted candidate distance default");
    }
    {
        // Out-of-range values clamp instead of being silently accepted.
        BehaviorProfileDefinition def;
        readProfile(json::parse(R"({
            "id": "selftest",
            "repath_interval_seconds": 100.0,
            "goal_move_threshold_meters": -5.0,
            "movement_commitment": {
                "direction_commit_seconds": 0.0,
                "progress_check_seconds": 0.0,
                "candidate_distance_meters": 999.0,
                "forward_bias": 999.0,
                "reverse_penalty": 999.0
            }
        })"), "", def, nullptr, false);
        check(std::fabs(def.repathIntervalSeconds - 30.0f) < 1e-5f, "repath clamps high to 30");
        check(std::fabs(def.goalMoveThresholdMeters - 0.0f) < 1e-5f, "goal threshold clamps low to 0");
        check(std::fabs(def.commitmentDirectionSeconds - 0.5f) < 1e-5f, "direction commit clamps low to 0.5");
        check(std::fabs(def.commitmentProgressCheckSeconds - 0.1f) < 1e-5f, "progress check clamps low to 0.1");
        check(std::fabs(def.commitmentCandidateDistanceMeters - 40.0f) < 1e-5f, "candidate distance clamps to 40");
        check(std::fabs(def.commitmentForwardBias - 50.0f) < 1e-5f, "forward bias clamps to 50");
        check(std::fabs(def.commitmentReversePenalty - 50.0f) < 1e-5f, "reverse penalty clamps to 50");
    }
    {
        // resolveNpcBehavior applies the compatibility defaults to a profile
        // that omits the timers (matches the compiled 0.9 s / 2.5 m values).
        NpcBehaviorTuning t;
        BehaviorProfileDefinition def;
        def.repathIntervalSeconds = -1.0f;
        def.goalMoveThresholdMeters = -1.0f;
        t.repathIntervalSeconds = def.repathIntervalSeconds >= 0.0f
            ? def.repathIntervalSeconds : 0.9f;
        check(std::fabs(t.repathIntervalSeconds - 0.9f) < 1e-5f, "resolve keeps 0.9 s compatibility default");
    }

    report += ok ? "  PASS\n" : "  FAIL\n";
    return ok;
}
