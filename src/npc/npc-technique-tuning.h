// 12 03 2026
/* purpose
* Typed NPC movement-technique tuning. This is the C++ reader for the JSON
* numbers; it does not decide when a technique runs.
* Per-profile values live in config/behavior-profiles.json (skill_tiers and
* techniques). config/npc-difficulty.json supplies the global fallback.
* Applies nested JSON over an existing struct, so a profile can override only
* the fields it names.
* Does NOT own movement physics, collision, navigation, or combat state.
*/
#pragma once

#include <string>

#include <nlohmann/json_fwd.hpp>

struct NpcTechniqueTuning
{
    struct Dash
    {
        bool enabled = true;
        float optionalChance = 0.15f;
        float optionalCooldownSeconds = 6.0f;
        float abilityCooldownMaxSeconds = 0.80f;
        float abilityCooldownMinSeconds = 0.18f;
        float minDistanceM = 10.0f;
        float closeRangeM = 8.0f;
        float lowHealthFraction = 0.35f;
        float lowHealthChance = 0.7f;
        float closeRangeChance = 0.6f;
        float targetVisibleBase = 0.15f;
        float targetVisibleScale = 0.25f;
        float defaultBase = 0.05f;
        float defaultScale = 0.15f;
    };

    struct Bhop
    {
        bool enabled = true;
        float startChancePerTick = 0.02f;
        int holdTicksMin = 45;
        int holdTicksMax = 120;
        bool requiresNoTarget = true;
        bool requiresLiveRoute = true;
    };

    struct AirStrafe
    {
        bool enabled = true;
        float strength = 0.6f;
        float frequencyRadPerSec = 12.0f;
        float minAirSeconds = 0.1f;
    };

    struct SlopeLaunch
    {
        bool enabled = true;
        float minSpeed = 6.0f;
        float minNormalZ = 0.08f;
        float maxNormalZ = 0.996f;
        float minUpDot = 0.5f;
        bool dashOnRamp = true;
        float dashCooldownSeconds = 4.0f;
        float probeDistanceM = 0.9f;
        float probeHeightOffsetM = 0.35f;
    };

    struct DownDash
    {
        bool enabled = true;
        float chance = 0.8f;
        float cooldownSeconds = 0.5f;
        float minTargetHeightM = 3.0f;
        bool slopeOnly = true;
        bool slopeChain = true;
    };

    struct RocketJump
    {
        bool enabled = true;
        float minHealth = 45.0f;
        float cooldownSeconds = 3.0f;
        float optionalChance = 0.0f;
        float requiredRiseM = 5.0f;
    };

    struct Navigation
    {
        float goalArrivalVerticalM = 2.0f;
        float levelMismatchM = 2.0f;
        float maxClimbStepRiseM = 2.5f;
        float maxDropStepM = 30.0f;
        float verticalStepSearchRadiusM = 20.0f;
        float planRadiusM = 12.5f;
        float cellSizeM = 2.5f;
        float upProbeM = 4.0f;
        float probeDepthM = 12.0f;
        float stepUpM = 0.65f;
        float reachXzM = 1.5f;
        float reachAboveM = 1.5f;
        float repathIntervalSeconds = 1.5f;
        float blockedRetryIntervalSeconds = 2.0f;
        float goalMoveThresholdM = 2.5f;
        float planBudgetMsPerTick = 6.0f;
        float planTokenReserveMs = 1.0f;
        int maxSurfacesPerColumn = 4;
        int maxPlanExpansions = 12000;
    };

    struct Traversal
    {
        float arriveXzM = 1.1f;
        float arriveZM = 1.4f;
        float retargetDistanceM = 1.6f;
        float stepUpM = 0.25f;
        float dropThresholdM = 2.0f;
        float walkableSlope = 0.75f;
        float jumpTakeoffDistanceM = 3.0f;
        float dashMinDistanceM = 8.0f;
        int stuckTicks = 75;
        int timeoutTicks = 360;
        float progressEpsilonM = 0.02f;
        float failCooldownSeconds = 0.7f;
        float dashBanSeconds = 1.5f;
        float dashJumpExtraRiseM = 2.5f;
    };

    Dash dash;
    Bhop bhop;
    AirStrafe airStrafe;
    SlopeLaunch slopeLaunch;
    DownDash downDash;
    RocketJump rocketJump;
    Navigation navigation;
    Traversal traversal;
};

// Apply only the fields present in `j` over `out`. Nested objects are optional.
// Invalid types are ignored; numeric values are clamped to safe ranges.
void applyNpcTechniqueJson(const nlohmann::json& j, NpcTechniqueTuning& out);

// World-independent self-test for defaults, partial overrides, clamping, and
// the nested object shape.
bool npcTechniqueTuningSelfTest(std::string& report);
