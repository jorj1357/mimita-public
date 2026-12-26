// 08 09 2026, 14 30
/* purpose
* Declares the Npc type, its difficulty tuning, sensor context, and the
* NpcSystem container that updates all NPCs. Holds per-NPC facing-mode state
* (aim-at-target vs face-movement) and the smoothed gun facing used by combat.
* Does NOT implement AI decisions, state machine, movement, or firing logic.
* Does NOT own server-side NPC simulation (see src/network/server-npcs.cpp).
*/

// Layout/ABI-visible header refresh (2026-12-19): any change here must
// invalidate every dependent object before linking a game DLL.
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "debug/debug-visuals.h"
#include "entities/player.h"
#include "physics/movement/actor-final-pose-state.h"
#include "input/input-state.h"
#include "input/input-frame.h"
#include "npc/npc-brain.h"
#include "npc/npc-state-machine.h"
#include "npc/npc-navigator.h"
#include "npc/npc-traversal.h"
#include "npc/npc-behavior.h"
#include "npc/npc-perception.h"
#include "npc/npc-utility.h"
#include "npc/npc-movement-context.h"
#include "combat/area-effect.h"

class Camera;
struct World;

struct NpcDifficultyTuning {
    float reactionDelay = 0.45f;
    float actionInterval = 0.55f;
    float aggression = 0.35f;
    float dodgeChance = 0.10f;
    float aimErrorRadians = 0.35f;
    float movementPrecision = 0.45f;
    float awarenessRange = 18.0f;
    float prediction = 0.15f;
    float turnSpeed = 720.0f;  // degrees per second (0:180, 10:1080)
};

struct NpcSensorContext {
    bool hasTarget = false;
    glm::vec3 targetPos{0.0f};
    glm::vec3 targetVel{0.0f};
    glm::vec3 toTarget{0.0f};
    glm::vec3 predictedTarget{0.0f};
    float targetDistance = 0.0f;
    glm::vec3 selfVel{0.0f};
    bool touchFloor = false;
    float time = 0.0f;
};

class Npc : public NpcBrainState {
public:
    std::uint32_t id = 0;
    // Lifecycle counter: increments once per respawn so clients can detect a
    // new life (same pattern as player transformEpoch). Starts at 1 so the
    // first snapshot is a nonzero epoch; wrapped in respawnServerNpc so it
    // never hits 0 (clients ignore epoch 0).
    uint16_t transformEpoch = 1;
    std::string avatarName;
    // The constructor may choose a generic per-life avatar for local/sandbox
    // NPCs. A mode policy replaces that placeholder before the first broadcast.
    bool avatarIsPlaceholder = true;
    float difficulty = 1.0f;
    NpcDifficultyTuning tuning;
    Player body;
    // Role-resolved loadout override. Empty = use NpcDifficultyConfig's global
    // weaponLoadout/startingWeapon/forceWeapon. Non-empty = role set is
    // authoritative for spawning and AI weapon switching.
    std::vector<std::string> loadoutOverride;
    std::string startingWeaponOverride;
    // Role movement preset for this life; empty = legacy/NpcDifficultyConfig.
    std::string movementProfileId;
    // Actor preset owning this life's movement policy; empty = legacy brain.
    // The policy is re-resolved from MatchRoleRegistry each tick so editing the
    // preset hot-reloads living NPCs without a respawn.
    std::string actorPresetId;
    // Resolved role behavior profile for this life (combat tuning).
    std::string behaviorProfileId;
    NpcBehaviorTuning behavior;
    // Revision of behavior-profiles.json used to resolve `behavior`.
    // Changed profile values apply to living NPCs on the next simulation tick.
    uint64_t behaviorRevision = 0;
    // Revision of npc-difficulty.json used for the global technique fallback.
    uint64_t techniqueConfigRevision = 0;
    // Target-acquisition edge tracking for the reaction-delay gate.
    bool prevHadTarget = false;
    // Server-selected current target id (persisted for stickiness/scoring).
    uint32_t serverTargetId = 0;
    bool hasTargetScanSnapshot = false;
    bool hasCachedServerTarget = false;
    bool cachedServerTargetIsNpc = false;
    glm::vec3 cachedServerTargetPos{0.0f};
    glm::vec3 cachedServerTargetVel{0.0f};
    float cachedServerTargetYaw = 0.0f;
    int cachedServerTargetHp = 0;
    int cachedServerTargetTeam = -1;
    std::string cachedServerTargetName;
    float pendingThinkingDt = 0.0f;
    bool hasSenseSnapshot = false;
    // Diagnostics: last emitted navigation goal, so npc.goal-changed fires on
    // real transitions only (never per tick).
    int lastNavGoalKind = -1;
    uint32_t lastNavGoalActor = 0;
    // Diagnostics edge state for movement events (change-edge, never per tick).
    int lastJumpReason = 0;              // NpcJumpReason as int; 0 = None
    // Remaining fixed ticks of an elite objective-travel bhop hold. The held
    // shared jump input lets the movement preset's auto-bhop chain.
    int eliteBhopTicks = 0;
    glm::vec3 lastWallAvoidDir{0.0f};    // last adjusted wall-avoid direction
    bool wasStuck = false;               // previous isStuck result
    float movementDecisionTimer = 0.0f;  // once-per-second snapshot cadence
    float lastDecisionGoalDistance = 0.0f;   // previous snapshot distance to goal
    bool hasDecisionGoalDistance = false;    // net-progress baseline valid
    // Bounded movement diagnosis: aggregate a stuck episode instead of
    // writing every probe or recovery tick to events.jsonl.
    bool movementStuckEpisodeActive = false;
    float movementStuckClearTimer = 0.0f;
    uint32_t movementStuckWallAvoidCount = 0;
    uint32_t movementStuckRecoveryCount = 0;
    uint32_t movementStuckJumpCount = 0;
    glm::vec3 movementStuckEpisodeStartPos{0.0f};
    // Bounded per-life movement measurement. Raw distances are stored in
    // world units; the emitted metric also reports calibrated metres using the
    // shared provisional scale (see kNpcMetersPerWorldUnit in npc.cpp).
    bool movementMetricsInitialized = false;
    glm::vec3 movementMetricsLifeStartPos{0.0f};
    glm::vec3 movementMetricsPreviousPos{0.0f};
    glm::vec3 movementMetricsLocalAnchor{0.0f};
    float movementMetricsLifeSeconds = 0.0f;
    float movementMetricsDistanceM = 0.0f;
    float movementMetricsPlanarDistanceM = 0.0f;
    float movementMetricsLocalDwellSeconds = 0.0f;
    float movementMetricsMaxLocalDwellSeconds = 0.0f;
    float movementMetricsIntentSeconds = 0.0f;
    float movementMetricsBlockedMotionSeconds = 0.0f;
    float movementMetricsWallAvoidSeconds = 0.0f;
    float movementMetricsWallContactSeconds = 0.0f;
    float movementMetricsAirSeconds = 0.0f;
    float movementMetricsAirMoveSeconds = 0.0f;
    float movementMetricsMaxPlanarSpeedUnits = 0.0f;
    float movementMetricsSampleSeconds = 0.0f;
    uint32_t movementMetricsPoseContactSamples = 0;
    uint32_t movementMetricsWallAvoidSamples = 0;
    uint32_t movementMetricsWallContactSamples = 0;
    uint32_t movementMetricsJumpCount = 0;
    uint32_t movementMetricsBhopCount = 0;
    uint32_t movementMetricsDashCount = 0;
    uint32_t movementMetricsAirDashCount = 0;
    uint32_t movementMetricsDownDashCount = 0;
    uint32_t movementMetricsFreezeCount = 0;
    bool movementMetricsJumpHeldLast = false;
    bool movementMetricsWasAirborne = false;
    // Ultra-elite TDM: the actor that most recently damaged this NPC. The NPC
    // turns and fights that attacker immediately, independent of squad focus.
    // Cleared when the attacker dies/leaves or the window expires.
    uint32_t retaliationTargetId = 0;
    uint32_t retaliationUntilTick = 0;
    ActorFinalPoseState finalPose;
    uint64_t finalPoseLastPenetrationLogTick = 0;
    uint64_t finalPoseLastPushoutLogTick = 0;
    bool finalPosePenetrating = false;
    // Set by spawn finalization; the first authoritative tick validates the
    // final animated body/weapon pose before AI movement or combat begins.
    bool spawnPosePending = false;
    uint32_t lastNavFailureTick = 0;
    int lastNavFailureGoalKind = -1;
    std::string lastNavFailureReason;
    int lastObjectiveContextKey = -1;
    // Diagnostics: decision edges only; these are not gameplay state.
    bool hasLoggedUtilityDecision = false;
    int lastLoggedUtilityGoal = -1;
    int lastLoggedUtilityAction = -1;
    bool hasLoggedPursuitState = false;
    // One bounded dash record per life for runtime evidence.
    uint32_t lastLoggedPursuitTarget = 0;
    bool lastLoggedPursuitVisible = false;
    bool lastLoggedPursuitRemembered = false;
    bool grenadeAvailabilityLogged = false;
    std::string lastLoggedGrenadeWeapon;
    NpcSensorContext sensors;
    // Hot actor-state boundary result. The module owns the decision when it
    // returns outUseModule; these fields are applied on the same fixed tick.
    bool moduleDecisionActive = false;
    bool moduleJump = false;
    bool moduleDash = false;
    bool moduleAttack = false;
    glm::vec3 moduleMoveDir{0.0f};
    // Human-like perception: the last observation, the belief, and the memory.
    // sightRange/FOV/reaction/memory are resolved per life from the difficulty
    // config; the belief feeds target acquisition and combat aim.
    PerceptionSnapshot perception;
    BeliefState belief;
    MemoryRecord targetMemory;
    // Target identity used to discard a previous target's position history
    // when server target selection switches actors.
    uint32_t perceptionTargetId = 0;
    // Utility goal/action selection driven by perception + objective context.
    // The legacy state machine remains the executor until parity is proven.
    UtilityState utility;
    UtilityContext utilityContext;
    NpcStateMachine stateMachine;
    // Goal -> navigation -> movement pipeline (cached local route).
    NpcNavigator navigator;
    // Optional authored goal from a world script. The shared update decrements
    // this counter and uses the goal until it reaches zero, then resumes the
    // behavior owner's normal goal selection.
    NpcGoal scriptGoal;
    int scriptGoalTicks = 0;
    // Capability-aware traversal chosen from the navigator's waypoint info.
    NpcTraversalExecutor traversal;
    // The shared movement executor this actor ran last tick (resolved from the
    // actor-preset movement_executor). Diagnostics/tests only.
    NpcMovementExecutor lastMovementExecutor = NpcMovementExecutor::SandboxShared;

    float dashCooldown = 0.0f;
    float downDashCooldown = 0.0f;
    // Optional-technique gates. Required traversal dashes bypass these; the
    // arbiter uses them to keep one technique from dominating.
    float optionalDashCooldown = 0.0f;
    float slopeDashCooldown = 0.0f;
    float downDashChainCooldown = 0.0f;
    float airTime = 0.0f;
    // Bounds recovery hopping. Without this an actor pinned against geometry
    // jumped almost every tick, which hid the real navigation failure and
    // produced tens of thousands of jump events.
    float jumpCooldown = 0.0f;
    bool dashCommandConsumed = false;
    float attackCooldown = 0.0f;
    float weaponSwitchCooldown = 0.0f;
    // Vertical traversal: a rocket-jump self-launch is requested by the
    // traversal layer for one tick, and the cooldown keeps it from spending
    // health every tick. Aim/damage/knockback stay in the shared rocket path.
    bool rocketJumpRequested = false;
    float rocketJumpCooldown = 0.0f;
    // Early-use grenade policy. Prevents repeated utility throws and lets the
    // brain pick a grenade as soon as a safe opportunity exists.
    float grenadeOpportunityCooldown = 0.0f;
    // Weapon visit cycle (elite profiles only). Visits count accepted shots.
    std::string cycleWeapon;
    int cycleVisitShotsRemaining = 0;
    float cycleVisitMeleeTimer = 0.0f;
    int cycleVisitShotsTotal = 0;
    uint32_t cycleVisitSerial = 0;
    bool cycleVisitComplete = false;
    float lastTargetLogDistance = -1.0f;
    glm::vec3 previousPosition{0.0f};
    glm::vec2 lastMoveInput{0.0f};
    glm::vec3 lastAcceleration{0.0f};
    float lastGravityDelta = 0.0f;
    float lastFrictionDelta = 0.0f;
    float lastFinalSpeed = 0.0f;
    float hitReactionTimer = 0.0f;
    float wakeupTimer = 0.0f;  // JSON-controlled fixed-tick spawn delay

    // ── Scenario replay control ──────────────────────────────────────
    // A replay-controlled actor is a temporary authoritative target proxy. It
    // is driven from a recorded track instead of AI/physics, but still uses the
    // normal collision, melee, and damage paths.
    struct ReplayBodyPart {
        std::string name;
        glm::vec3 center{0.0f};
        glm::vec3 half{0.0f};
    };
    bool replayControlled = false;
    uint32_t replayTrackId = 0;
    std::vector<ReplayBodyPart> replayBodyParts;
    bool hasReplayWeaponShape = false;
    glm::vec3 replayBladePreviousA{0.0f};
    glm::vec3 replayBladePreviousB{0.0f};
    glm::vec3 replayBladeCurrentA{0.0f};
    glm::vec3 replayBladeCurrentB{0.0f};
    float replayBladeRadius = 0.0f;

    // Canonical scenario capture/replay. The accepted intent is the same
    // InputState the shared movement kernel consumed this fixed tick.
    bool hasLastAcceptedInput = false;
    InputState lastAcceptedInput;
    NpcNavResult staggeredNavResult;
    bool hasStaggeredNavResult = false;
    bool replayUseRecordedIntent = false;
    bool hasReplayInput = false;
    InputState replayInput;
    // Last final-pose containment result, retained as scenario evidence.
    bool lastRootInsideClosedSolid = false;
    bool lastContainmentKnown = false;
    float lastFinalPenetration = 0.0f;
    std::string lastContainmentStage;
    struct FinalPoseContactSnapshot {
        std::string actorPart;
        uint32_t worldTriangle = 0;
        uint32_t solidId = 0;
        glm::vec3 point{0.0f};
        glm::vec3 normal{0.0f};
        glm::vec3 surfaceNormal{0.0f};
        float penetration = 0.0f;
    };
    std::vector<FinalPoseContactSnapshot> lastFinalPoseContacts;

    // Bomb tag behavior flags
    bool bombTagActive = false;
    bool bombTagHasBomb = false;
    glm::vec3 bombTagChaseTarget{0.0f};
    glm::vec3 bombTagFleeFrom{0.0f};

    // Position history for difficulty-based reaction delay
    struct PositionSample { glm::vec3 pos{0.0f}; glm::vec3 vel{0.0f}; float time = 0.0f; };
    static constexpr int MAX_HISTORY_SAMPLES = 120;
    PositionSample posRing[MAX_HISTORY_SAMPLES]{};
    int posRingHead = 0;
    int posRingCount = 0;

    // Aim timing
    float aimTimer = 0.0f;
    float reactionTimer = 0.0f;

    // Micro-movement noise
    float moveNoiseTimer = 0.0f;
    glm::vec2 moveOffset{0.0f};

    // Firing behavior (human-like variability)
    float fireRhythmOffset = 0.0f;
    float fireAggressionBias = 0.0f;
    float timeSinceLastShot = 0.0f;
    static constexpr float MAX_FIRE_DELAY = 0.5f;

    // Training mode: 0=idle, 1=flee, 2=attack (normal AI)
    int trainingMode = 2;

    // Cached line-of-sight result updated each frame in updateOneNpc
    bool cachedLoSBlocked = false;
    int losTickCounter = 0;

    // Smoothed facing and its aim/face-movement mode live in NpcBrainState.

    // Mirror movement state
    float mirrorCycleTimer = 0.0f;
    bool mirrorPhaseActive = false; // true = replay phase, false = normal phase

    // The actual fired shot from the last successful tryFire. The server
    // broadcast reads these so the remote tracer goes exactly where the damage
    // ray went (look direction == shoot direction == bullet endpoint).
    glm::vec3 lastShotOrigin{0.0f};
    glm::vec3 lastShotEnd{0.0f};
    glm::vec3 lastShotNormal{0.0f, 0.0f, 1.0f};
    bool hasLastShot = false;
    bool lastShotHitWorld = false;

    // Set true on the tick this NPC actually fired, so the server broadcasts
    // the shot exactly once (no per-frame shot/sound spam).
    bool justFired = false;

    // Per-pellet data for multi-pellet weapons (shotgun).
    // Stored after tryFire so broadcastNpcFiring can send PelletBlastEventPacket.
    struct PelletData {
        glm::vec3 hitPos{0.0f};
        glm::vec3 hitNormal{0.0f, 0.0f, 1.0f};
        bool hitEntity = false;
        bool hitWorld = false;
    };
    static constexpr int MAX_NPC_PELLETS = 16;
    PelletData pelletResults[MAX_NPC_PELLETS]{};
    int pelletResultCount = 0;
    uint32_t pelletSpreadSeed = 0;
    uint32_t shotSerialCounter = 1;  // unique per-shot serial for pellet blast dedup

    Npc(std::uint32_t id, float difficulty, glm::vec3 spawn,
        const std::string& weaponId = "revolver",
        const std::string& customName = "");
};

struct CombatSoundEvent {
    glm::vec3 position{0.0f};
    float time = 0.0f;
    float intensity = 1.0f;
};

struct PlayerMovementEvent {
    float time = 0.0f;
    glm::vec2 moveDir{0.0f};
    bool jumped = false;
    bool dashed = false;
    bool downDashed = false;
    bool froze = false;
};

// Enables and resets the server-side optional NPC animation/presentation
// budget once per simulation tick. Movement and collision still run every tick;
// procedural animation and NPC aim/pose are rate-limited when it is exhausted.
// Local/client NPC simulation does not call this and keeps 60 Hz animation.
void npcBeginSimulationTick(std::uint32_t tick);
void npcExhaustPresentationBudget();

class NpcSystem {
public:
    void spawnPrototypeScene();
    void clear();
    void destroySelected(const std::vector<std::uint32_t>& ids);
    void destroyAll();
    void update(const World& world, Player& player, float dt, const InputFrame& frame);
    // Authored goal request from a script/owner. Bounded by ticks; the shared
    // executor still owns steering, pathing, and physics.
    bool requestGoal(std::uint32_t npcId, const NpcGoal& goal, int ticks);
    void clearGoal(std::uint32_t npcId);
    // Server hook: simulate a single NPC against a specific player target so
    // each online NPC can target its own nearest live player (instead of a
    // single shared mirror). Advances that NPC's AI, movement, and firing.
    void updateOneWithTarget(uint32_t npcId, const World& world, Player& player, float dt,
                             bool staggerThinking = false,
                             bool thinkingDue = true);

    // Server-owned grenade hazard snapshot consumed by perception/utility.
    // One copy per fixed tick; never rebuilt per NPC.
    void setHazardEffects(const std::vector<AreaEffect>& effects);
    // Live frag projectiles are rebuilt each tick and merged with area hazards
    // by perception/utility. They may explode before the next area-effect tick.
    void setProjectileHazards(const std::vector<AreaEffect>& effects);

    // The one shared NPC movement executor. Mode-specific code builds the
    // context (selected target + objective + optional goal) and calls this;
    // Sandbox and Counter-Strike both reach exactly this function.
    void updateOneNpc(Npc& npc, const World& world, const NpcMovementContext& context, float dt);
    void render(const Camera& camera, int localTeam = -1) const;
    void drawDebug(const Camera& camera) const;
    std::vector<DebugVis::NpcDebugInfo> debugInfo() const;
    const std::vector<Npc>& all() const { return npcs; }
    std::vector<Npc>& all() { return npcs; }

    void spawnNpc(float difficulty);
    void spawnNpc(uint32_t id, float difficulty, glm::vec3 spawnPos,
                  const std::string& customName = "");
    uint32_t nextNpcId() { return nextId++; }

    void setGlobalDifficulty(float d);
    void refreshDifficultyTuning();
    float globalDifficulty() const { return globalDifficulty_; }

    // Register a combat sound for NPC hearing system
    void notifyCombatSound(glm::vec3 position, float intensity = 1.0f);

    // Query most recent combat sound near a position
    bool recentCombatSoundNear(glm::vec3 pos, float maxAge, float maxDist, glm::vec3& outSource) const;

    // NPC communication: check if another NPC is near a position (avoids clustering)
    bool isNpcNear(glm::vec3 pos, float radius, uint32_t excludeId) const;

    // NPC communication: find nearest other NPC to a position
    float nearestOtherNpc(glm::vec3 pos, uint32_t excludeId, glm::vec3& outPos) const;

    // NPC communication: count how many NPCs are targeting the same position
    int npcCountNear(glm::vec3 pos, float radius) const;

    // Player movement recording for mirror mode
    void recordPlayerInput(const InputFrame& frame, float time);
    const PlayerMovementEvent* findPlayerEvent(float targetTime) const;

private:
    std::vector<Npc> npcs;
    std::vector<AreaEffect> mHazardEffects;
    std::vector<AreaEffect> mProjectileHazards;
    uint32_t nextId = 100;
    float globalDifficulty_ = -1.0f;
    float currentTime = 0.0f;

    // Ring buffer of recent combat sounds for NPC hearing
    static constexpr int MAX_HEARD_SOUNDS = 16;
    CombatSoundEvent heardSounds[MAX_HEARD_SOUNDS]{};
    int heardSoundHead = 0;
    int heardSoundCount = 0;

    // Player movement history for mirror mode (shared by all NPCs)
    static constexpr int MAX_PLAYER_HISTORY = 360; // ~6 seconds at 60fps
    PlayerMovementEvent playerHistory[MAX_PLAYER_HISTORY]{};
    int playerHistoryHead = 0;
    int playerHistoryCount = 0;
};
