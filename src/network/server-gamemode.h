// 09 01 2026, 00 00
/* purpose
* Declares the authoritative JSON-defined gamemode state and tick entry points.
* Runs shared waiting, intermission, countdown, active, results, and rematch lifecycle.
* Supports duel, FFA, TDM, Bomb Tag, sandbox, and future gamemode rule sets.
* Does NOT simulate players, apply damage, or render anything.
* Does NOT own the client queue/matchmaking or the coordinator protocol.
* Does NOT create team spawns - it reads them from the loaded headless world.
*/

#pragma once

#include <cstddef>
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "network/server.h"
#include "network/schema/packet-gamemode.h"
#include "network/actor-match.h"
#include "game/objective-state.h"
#include "combat/area-effect.h"
#include "npc/team-brain.h"
#include "procedural/procedural-world.h"
#include "gamemode/action-graph.h"
#include "gamemode/disaster-runtime.h"
#include "gamemode/disaster-primitives.h"

inline constexpr std::uint32_t kServerGamemodeSchemaVersion = 1u;
#include "gamemode/gamemode.h"
#include "gamemode/payload-runtime.h"

namespace MimitaNet {

// R-STATE-LAYOUT-ABI-01: resident-object layout signature.
//
// ServerGamemodeState lives in a host-owned resident block: the host allocates
// it once and every translation unit of the current generation reads it through
// serverGamemodeState(). If one generation links objects built against two
// different versions of this header, a member read lands at the wrong offset.
// That happened on 2026-12-10 (run 20261210_223230): a stale server-packets.o
// read matchMode 0x68 bytes early, straight over the empty
// std::vector<KillRewardRecord>, and the json log copied {data=nullptr,size=0}
// as a std::string -> ACCESS_VIOLATION reading 0x0, four times, on the first
// equip intent after spawn.
//
// This template is parameterised by the *calling* unit's sizeof/offsetof, so a
// mixed-layout DLL fails to link instead of shipping, and the accessor below
// reports the mismatch at runtime.
template <std::size_t StructSize, std::size_t MatchModeOffset>
struct ServerGamemodeStateLayout
{
    static constexpr std::size_t structSize = StructSize;
    static constexpr std::size_t matchModeOffset = MatchModeOffset;
};

enum class ServerMode { Sandbox, Duel, TeamDeathmatch, FreeForAll };

struct ServerGamemodeKillEvent
{
    uint32_t killerId = 0;
    uint32_t victimId = 0;
    uint8_t killerEntityType = ENTITY_PLAYER;
    uint8_t victimEntityType = ENTITY_PLAYER;
    std::string killerName;
    std::string victimName;
    std::string weaponId;
    std::string weaponDisplayName;
    glm::vec3 killerPos{0.0f};
    glm::vec3 victimPos{0.0f};
    uint32_t eventId = 0;
    uint64_t correlationId = 0;
    uint32_t serverTick = 0;
};

struct ServerGamemodeState
{
    // Bumped when the resident state layout changes. A candidate that reads a
    // different version migrates before the swap is accepted.
    std::uint32_t schemaVersion = 1;
    bool enabled = false;
    ServerMode mode = ServerMode::Sandbox;
    bool mapOnly = false;
    std::string communityMode = "sandbox";
    int communityWeaponSetId = 1;
    int appliedCommunityWeaponSetId = 0;
    bool communityWeaponSetExplicit = false;
    std::unordered_map<uint32_t, int> communityScores;
    std::unordered_map<uint32_t, int> communityTeams;
    int communityTeamScore[2] = {0, 0};
    bool communityRoundOver = false;
    uint64_t communityRoundResetMs = 0;
    // DuelStatePhase (packets.h)
    uint8_t phase = DUEL_PHASE_WAITING;
    bool matchOver = false;
    int scoreA = 0;
    int scoreB = 0;
    int goalValue = 20;
    float countdown = 0.0f;
    float countdownSeconds = 3.0f;
    float goSeconds = 1.0f;
    float rematchLeft = 0.0f;
    float rematchSeconds = 5.0f;
    std::string teamAName = "RED";
    std::string teamBName = "BLUE";
    uint32_t playerAId = 0;
    uint32_t playerBId = 0;
    uint32_t winnerPlayerId = 0;
    // The single match anchor: both teams always spawn near this one point
    // (picked from the map's spawn points, fixed for the whole match), with a
    // fresh random XY offset on every spawn/respawn. Floating on purpose.
    glm::vec3 spawnA{0.0f};
    glm::vec3 spawnB{0.0f};
    // The original random map anchor, kept separate from spawnA/spawnB (which
    // are overwritten by the CT/T cluster fronts). Used as the neutral fallback
    // for an actor whose team cannot be resolved, so an unknown team never
    // silently spawns on the CT cluster.
    glm::vec3 sharedAnchor{0.0f};
    // Per-team spawn clusters resolved from the active mode's map-node filters
    // (with legacy CT/T tag support). Empty means shared-anchor fallback.
    std::vector<glm::vec3> teamSpawnPoints[2];
    bool teamSpawnsResolved = false;
    // Random XY offset radius around the anchor (meters).
    float spawnOffsetRadius = 5.0f;
    bool spawnsAssigned = false;
    // The last DuelStatePacket sent, to avoid re-broadcasting identical state.
    bool stateSent = false;
    // Pending kill deferred from applyServerDamage (no socket there). Processed
    // at the next serverGamemodeTick, which has the socket + packet counters.
    bool hasPendingKill = false;
    uint32_t pendingKillerId = 0;
    uint32_t pendingVictimId = 0;
    bool pendingKillerIsNpc = false;
    bool pendingVictimIsNpc = false;
    std::deque<ServerGamemodeKillEvent> pendingKillEvents;
    // The kill promoted from pendingKillEvents this tick. Carries names and
    // positions so scoring, persistence, and the killfeed share one event.
    ServerGamemodeKillEvent currentKill;
    // Periodic DuelState broadcast cadence so clients can detect a dead server.
    uint32_t lastBroadcastTick = 0;
    // Forces the first authoritative community-match state to reach clients
    // immediately after modestart/modestartnow changes the runtime mode.
    bool stateBroadcastPending = false;
    // Live map rotation (auto on rematch) + manual changemap request.
    std::vector<std::string> mapPool;
    bool rotateMaps = false;
    bool autoMapRotation = false;
    uint32_t mapRotationMinutes = 15;
    uint64_t nextMapRotationMs = 0;
    uint64_t mapChangeCountdownStartMs = 0;
    std::string pendingAutomaticMap;
    bool hasPendingManualMap = false;
    std::string pendingManualMap;
    // Maps already used this rotation cycle (so each new duel picks a map we
    // weren't just on, and never repeats until the whole pool is used).
    std::unordered_set<std::string> usedMaps;
    // Server's current loaded map (name only, for HUD/logging).
    std::string mapId;
    // Pristine GLB-only headless world. Live authored edits rebuild from this
    // snapshot so repeated saves cannot append duplicate authored geometry.
    HeadlessWorld authoredBaseWorld;
    std::shared_ptr<const HeadlessWorld> authoredBaseWorldShared;
    std::shared_ptr<const HeadlessWorld> authoredCacheWorldShared;
    std::shared_ptr<const HeadlessWorld> authoredCacheWorldPreviousShared;
    // Last finalized authored world before destructible state is re-applied.
    // Keyed by the exact authored signature so undo/restore and repeated saves
    // avoid the expensive decimation/union/finalize pass.
    HeadlessWorld authoredCacheWorld;
    HeadlessWorld authoredCacheWorldPrevious;
    uint64_t authoredCacheSignature = 0;
    uint64_t authoredCacheSignaturePrevious = 0;
    bool authoredCacheReady = false;
    bool authoredCachePreviousReady = false;
    std::string authoredBaseMapId;
    bool authoredBaseWorldReady = false;
    uint64_t appliedGeometrySignature = 0;
    uint32_t geometryRevision = 0;
    bool geometryRebuildPending = false;
    uint64_t pendingGeometrySignature = 0;
    bool authoredRebuildInFlight = false;
    uint64_t authoredRebuildInFlightSignature = 0;
    uint32_t authoredRebuildInFlightMapVersion = 0;
    uint64_t authoredRebuildGeneration = 0;
    uint64_t authoredRebuildResultGeneration = 0;
    uint32_t duelId = 0;
    uint32_t mapVersion = 0;
    uint32_t spawnAnchorVersion = 0;
    uint32_t respawnSequence = 0;
    uint32_t stateVersion = 0;
    uint32_t spawnAnchorIndex = 0;

    // R-REWARD-SHARE-01: server-confirmed player damage per NPC victim for one
    // life. Keyed by victim entity id; transformEpoch changes on respawn, so a
    // stale ledger is discarded instead of paying the previous life's damage.
    struct NpcDamageShare
    {
        uint32_t transformEpoch = 0;
        // One reward decision per victim life. A second kill call for the same
        // life (duplicate lethal path) must not pay again.
        bool paid = false;
        std::unordered_map<uint32_t, int64_t> byPlayer;
    };
    std::unordered_map<uint32_t, NpcDamageShare> npcDamageShare;

    // Luau `reward.on_kill` feed: one record per authoritative kill decision.
    // The script host drains it each tick; bounded so a missing consumer cannot
    // grow memory. This is a read-only projection of the reward owner's
    // decision, not a second reward state.
    struct KillRewardRecord
    {
        uint32_t victimId = 0;
        uint8_t victimType = 0;
        uint32_t killerId = 0;
        uint8_t killerType = 0;
        uint64_t killEventId = 0;
        int64_t totalDamage = 0;
        int32_t rewardGold = 0;
        int32_t rewardXp = 0;
        bool duplicate = false;
        bool awarded = false;
        uint32_t shareCount = 0;
        uint32_t tick = 0;
    };
    std::vector<KillRewardRecord> pendingKillRewards;

    // Luau `combat.on_hit` feed: one record per server-confirmed damage result.
    // Presentation-only projection; damage authority stays in the damage owner.
    struct ConfirmedHitRecord
    {
        uint32_t attackerId = 0;
        uint8_t attackerType = 0;
        uint32_t victimId = 0;
        uint8_t victimType = 0;
        int32_t damage = 0;
        int32_t healthBefore = 0;
        int32_t healthAfter = 0;
        bool killed = false;
        uint8_t bodyPart = 0;
        float hitX = 0.0f;
        float hitY = 0.0f;
        float hitZ = 0.0f;
        uint32_t tick = 0;
    };
    std::deque<ConfirmedHitRecord> pendingConfirmedHits;

    // ── FFA/TDM match mode fields ──────────────────────────────────
    // Match mode: "duel", "ffa", "tdm"
    std::string matchMode = "duel";
    // Host-only runtime actor-preset override. Empty means the gamemode's
    // actor_preset/role assignment remains authoritative.
    std::string actorPresetOverrideId;

    // Authoritative tick references for countdown/start/end
    uint32_t countdownStartTick = 0;
    // Monotonic wall-clock deadline for the visible countdown. Server tick
    // stalls must not extend the requested countdown duration.
    uint64_t countdownDeadlineMs = 0;
    uint32_t matchStartTick = 0;
    uint32_t matchTimeLimitTick = 0;  // matchStartTick + timeLimitTicks
    uint32_t currentServerTick = 0;

    // Intermission/results phase timers
    float phaseTimer = 0.0f;
    // Luau-owned TDM match policy handoff. The script commits phase, scores,
    // timer, round, winner and respawn policy; native code validates and
    // applies the physical spawn/freeze state and replication.
    bool luauMatchControlled = false;
    std::uint32_t luauCommitSerial = 0;
    std::uint32_t luauAppliedSerial = 0;
    std::string luauPhase;
    int luauRedScore = 0;
    int luauBlueScore = 0;
    std::uint32_t luauRound = 0;
    float luauPhaseTimer = 0.0f;
    int luauWinnerTeam = -1;
    bool luauMatchOver = false;
    float luauRespawnSeconds = 0.01f;
    // Luau-owned TDM team capacity and explicit actor assignments. Native
    // roster/spawn primitives use these values while Luau controls the match.
    int luauTeamCapacity[2] = {0, 0};
    std::unordered_map<std::uint32_t, int> luauTeamAssignments;
    // Luau-owned map voting: script opens/finishes a vote and chooses the
    // selected map; native validates candidates, records one vote per player,
    // tallies and replicates state through LUAU_SNAPSHOT_KIND_MAP_VOTE.
    bool luauMapVoteActive = false;
    bool luauMapVoteExpired = false;
    std::vector<std::string> luauMapVoteCandidates;
    std::unordered_map<std::uint32_t, std::string> luauMapVoteVotes;
    float luauMapVoteRemaining = 0.0f;
    std::string luauMapVoteSelectedMap;
    std::string luauMapVoteSelectedReason;
    std::uint64_t luauMapVoteRevision = 0;
    std::uint64_t luauMapVoteBroadcastRevision = 0;
    bool startCountdownImmediately = false;
    float intermissionSeconds = 15.0f;
    float resultsSeconds = 8.0f;
    int timeLimitSeconds = 300;
    bool timeLimitStartsAtGo = false;
    GamemodeAftermath aftermath;
    // ── Loss aftermath state (shared owner) ────────────────────────
    // One presentation effect per targeted human survivor. The server owns
    // timing and damage; the client renders its own effect against the local
    // frozen body.
    struct AftermathEffect {
        uint32_t targetActorId = 0;
        glm::vec3 startPos{0.0f};
        glm::vec3 endPos{0.0f};
        glm::vec3 moverPos{0.0f};
        uint32_t startTick = 0;
        uint32_t durationTicks = 0;
        bool reached = false;
    };
    bool aftermathActive = false;
    uint8_t aftermathStage = 0;  // 1=approach, 2=scare sequence, 3=done
    uint32_t aftermathStartTick = 0;
    uint32_t aftermathSoundStartTick = 0;
    uint32_t aftermathFinishTick = 0;
    uint32_t aftermathSoundSerial = 0;
    uint8_t aftermathSoundIndex = 0xFF;
    uint32_t aftermathMoverActorId = 0;
    uint32_t aftermathRngState = 1;
    std::vector<AftermathEffect> aftermathEffects;

    // FFA scoring: per-player kills/deaths
    std::unordered_map<uint32_t, int> ffaKills;
    std::unordered_map<uint32_t, int> ffaDeaths;

    // TDM scoring
    int redTeamKills = 0;
    int blueTeamKills = 0;

    // Team assignments (persistent per match, 0=red, 1=blue)
    std::unordered_map<uint32_t, int> matchTeams;

    // Ultra-elite retaliation handoff. Damage paths may not have the real Npc
    // body, so they queue the attacker here; the next NPC tick applies it.
    struct PendingNpcRetaliation
    {
        uint32_t attackerId = 0;
        uint32_t untilTick = 0;
    };
    std::unordered_map<uint32_t, PendingNpcRetaliation> pendingNpcRetaliation;

    // The single authoritative match identity for every participant (human or
    // NPC), keyed by actor id. Assigned by assignMatchParticipants and updated
    // as actor state changes. Replicated (team/role/state) via DuelStatePacket.
    std::unordered_map<uint32_t, ActorMatchDescriptor> matchActors;
    // Host-assigned presets outlive match roster rebuilds but are removed when
    // the server actor leaves. Player IDs are server-session unique.
    std::unordered_map<uint32_t, std::string> actorPresetOverridesByActorId;
    // Preset currently applied to this life; a new assignment stays pending
    // until the next authoritative spawn/respawn boundary.
    std::unordered_map<uint32_t, std::string> actorPresetAppliedByActorId;

    // All participating player IDs (FFA/TDM can have >2 players)
    std::vector<uint32_t> participants;
    std::unordered_map<uint32_t, std::string> participantNames;

    // Victory info
    int victoryType = 0;  // 0=ScoreLimit, 1=TimeLimit
    int winnerTeam = -1;  // for TDM: 0=red, 1=blue

    // ── Authoritative match-rule values (from Gamemode JSON) ────────
    // respawnSeconds: <0 = unset (legacy instant 0.01s), 0 = one-life (no
    // respawn; dead actors become Spectating), >0 = respawn delay.
    float respawnSeconds = -1.0f;
    bool killHeals = true;
    float teamRespawnSeconds[2] = {-1.0f, -1.0f};
    float teamKillHealPercent[2] = {-1.0f, -1.0f};
    int timeLimitWinnerTeam = -1;
    // Active gamemode policy: false means same-team actors cannot damage one
    // another. Loaded from Gamemode::friendlyFire at mode start.
    bool friendlyFireEnabled = false;
    std::string winCondition;

    // ── Round-based match lifecycle (Counter-Strike and future modes) ──
    // Active only when victoryCondition == "rounds". Owns the ordered
    // round chain, per-team round wins, and the round/version identity used
    // to reject stale packets from a previous round.
    bool objectiveRounds = false;
    std::string victoryCondition;      // "rounds" enables the round chain
    uint32_t roundNumber = 0;          // 1-based current round
    uint32_t roundVersion = 0;         // bumped every round start/end; stale guard
    int roundWins[2] = {0, 0};         // per-team round wins (indexed by team)
    int roundsToWin = 0;               // first to this many rounds wins the match
    int maxRounds = 0;                 // configured round ceiling (JSON-controlled)
    bool endlessRounds = false;        // results always advance to the next round
    float roundSeconds = 0.0f;         // active round time limit
    uint32_t roundEndTick = 0;         // tick the active round times out
    int roundWinnerTeam = -1;          // -1 = no round decided yet
    int roundEndReason = 0;            // 0=none,1=elim,2=objective,3=time
    float freezeSeconds = 0.0f;        // freeze time before each round
    bool rosterLocked = false;         // true once team selection closes
    uint32_t roundNextNpcId = 0;       // next id for roster NPC mirror entries
    // Roster NPC ids owned by the objective roster. Tracked so a rebuild can
    // retire exactly its own actors without touching startup/map NPCs.
    std::unordered_set<uint32_t> objectiveRosterNpcIds;
    // Warmup: during a round mode's intermission the roster is spawned and
    // actors move/fight freely with infinite lives. Warmup ends at countdown.
    bool warmup = false;
    // Countdown freeze: the human cannot move during COUNTDOWN; released at GO.
    // NPCs are held by their own wakeupTimer for the same window.
    bool roundCountdownFreeze = false;
    // ── Mode objective item (bomb; future payload/capture/escort) ──
    // Server-owned. The gamemode JSON declares the kind/carrier team; the
    // runtime owns carrier/drop/pickup state. Never stored in an actor preset.
    ObjectiveInstance objective;
    // Mode-authored objective timers. Non-zero values are authoritative over
    // the map's compatibility fallback timers.
    float objectivePlantSeconds = 0.0f;
    float objectiveDefuseSeconds = 0.0f;
    uint32_t objectiveNextCarrierScanTick = 0;
    uint32_t objectivePickupCounter = 0;
    uint32_t objectiveDropCounter = 0;
    // Debug-only deterministic assignment requested through a server command.
    bool hasPendingObjectiveGive = false;
    uint32_t pendingObjectiveGiveRequesterId = 0;
    uint32_t pendingObjectiveGiveActorId = 0;
    // ── Payload mode (attack/defend cart) ───────────────────────────
    // The server owns the cart rules; map data supplies the route/box.
    bool payloadMode = false;
    MimitaGamemode::PayloadRuntime payloadRuntime;
    std::string payloadRuntimeMapId;
    uint32_t payloadCartEntityId = 0;
    int payloadSessionWins[2] = {0, 0};
    std::unordered_map<uint32_t, int> payloadSessionKills;
    // Active-phase team changes are cooldown-gated for Payload.
    std::unordered_map<uint32_t, uint32_t> teamChangeCooldownUntil;
    int payloadLastCartState = -1;
    int payloadSpawnProtectionTicks = 60;
    // ── Generic area effects (fire/smoke/dark-bang grenades) ────────
    // Server-authoritative; ticked at fixed 60 Hz. Damage is applied through
    // the shared damage path via the returned damage events.
    std::vector<AreaEffect> areaEffects;
    uint32_t nextAreaEffectId = 1;
    uint32_t areaEffectSpawnCounter = 0;
    // ── Team-level tactical brains (one per fixed team) ─────────────
    // Own assignments, shared enemy reports, and objective targeting. They
    // never teleport or override physics.
    TeamBrain teamBrainA{0};
    TeamBrain teamBrainB{1};

    bool npcWaves = false;
    bool persistentNpcSpawns = false;
    // persistent_zones: the authored monster-zone pool is the only NPC spawn
    // source. Suppresses the generic one-per-interval fallback that would
    // otherwise add unknown-role actors whenever no zone activated this tick.
    bool zoneOnlyNpcSpawns = false;
    std::vector<uint32_t> teamRosterNpcIds; // mode-owned fillers for configured team capacities
    // Set when a human joins a live team-roster match; the next fixed tick
    // repairs the actor identity and reconciles one replaced roster NPC.
    bool teamRosterJoinDirty = false;
    uint32_t waveNumber = 0;
    int waveStartCount = 1;
    int waveIncrement = 1;
    int waveNpcsPerWave = 0;
    int waveLives = 3;
    int waveLivesRemaining = 3;
    // Generic per-actor lives. Enabled by mode data; a matching actor respawns
    // only while it still has lives. Melee and Vs Jason share this owner.
    bool livesEnabled = false;
    std::string livesTeam;
    int actorLivesDefault = 3;
    std::unordered_map<uint32_t, int> actorLives;
    // Melee spawn protection: server tick until which the actor is protected.
    std::unordered_map<uint32_t, uint32_t> meleeSpawnProtectionUntilTick;
    uint32_t waveHighest = 0;
    float waveBannerSeconds = 3.0f;
    bool waveStaggerEnabled = true;
    int waveNpcsPerTick = 10;
    uint32_t waveNpcTarget = 0;
    uint32_t waveNpcSpawned = 0;
    uint32_t waveNextNpcId = 100000;
    uint32_t waveBannerUntilTick = 0;
    bool waveBannerVisible = false;
    bool waveRunOver = false;
    int npcSpawnMax = 0;
    int npcSpawnIntervalTicks = 60;
    int npcSpawnPerInterval = 1;
    uint32_t npcSpawnNextTick = 0;
    uint32_t npcSpawnSequence = 0;

    // ── Authored map-entity run state (Zombie Tower checkpoints / boss) ──
    // Owned here so checkpoint, run attempts, boss triggers, and respawn all
    // read the same authoritative source. Consumed by mapEntityRuntimeTick.
    int runAttemptsTotal = 3;
    int runAttemptsRemaining = 3;
    uint32_t runCheckpointCount = 0;
    std::string currentCheckpointId;
    glm::vec3 currentCheckpointPos{0.0f};
    bool hasCheckpointSpawn = false;
    std::unordered_set<std::string> activatedCheckpoints;
    // boss_trigger latches, the active encounter, and its spawned NPC owner.
    std::unordered_set<std::string> activatedBossTriggers;
    // Per authored damage-volume cadence: entity id -> next tick allowed to hit.
    std::unordered_map<std::string, uint32_t> damageVolumeNextTick;
    // Per authored healing-volume summary cadence: entity id -> next tick
    // allowed to write the 1 Hz aggregate journal event.
    std::unordered_map<std::string, uint32_t> healingPoolNextTick;
    bool bossEncounterActive = false;
    std::string activeBossId;
    std::string activeBossName;
    int activeBossCurrentHp = 0;
    int activeBossMaxHp = 0;
    uint32_t activeBossNpcId = 0;
    bool progressionLocked = false;
    bool partyWipePending = false;

    // ── Zombie Tower first-playable run state ────────────────────────
    bool zombieTower = false;
    bool ztAttemptResult = false;      // 5s attempt overlay (not final)
    bool ztFinalResult = false;        // 5s final win/loss overlay
    bool ztRunWon = false;
    bool ztResumingFromCheckpoint = false;
    bool ztTowerEndReached = false;
    bool ztBossDefeated = false;
    bool ztHadBossTrigger = false;
    uint32_t ztRunStartTick = 0;
    uint32_t ztRunElapsedTicks = 0;
    uint32_t ztCheckpointSerial = 0;
    std::string ztCheckpointName;
    uint32_t ztMusicSerial = 0;
    uint32_t ztMusicStartedTick = 0;
    std::string ztMusicTrack;
    bool ztMusicPlaying = false;
    bool ztFog = false;
    bool ztRain = false;
    bool ztTorchLighting = false;
    struct ZtActorStats
    {
        uint64_t damageDealt = 0;
        uint64_t healingDone = 0;
        float topSpeed = 0.0f;
        std::string name;
    };
    std::unordered_map<uint32_t, ZtActorStats> ztStats;

    // Match event counter for KillEvent IDs
    uint32_t killEventCounter = 0;

    // ── Bomb Tag fields ─────────────────────────────────────────────
    // Server-authoritative bomb ownership, timer, and inactive state.
    // Only active when matchMode == "bombtag".
    uint8_t bombOwnerType = 0;          // BombTagOwnerType (0=none, 1=player, 2=npc)
    uint32_t bombOwnerPlayerId = 0;     // Player ID if owner is player
    uint32_t bombOwnerNpcIndex = 0;     // NPC index if owner is NPC
    uint32_t bombTimerTicks = 0;        // Remaining ticks until explosion
    uint32_t bombInactiveTicks = 0;     // Ticks remaining in inactive grace
    uint32_t bombTimerTicksMax = 900;   // Config: ticks per bomb cycle (15s * 60)
    uint32_t bombInactiveTicksMax = 60; // Config: inactive grace ticks after pass
    uint32_t bombBlinkTicks = 30;       // Config: ticks per color blink phase
    float bombMaxPassSanityDist = 3.0f; // Config: hard rejection distance (meters)
    bool bombTagActive = false;         // True when bomb tag match is running
    bool hasBombFeature = false;        // True when gamemode declares bomb_holder_text feature
    bool pendingModeSwitch = false;
    bool pendingModeSwitchCountdown = false;
    std::string pendingGamemodeId;
    bool pendingJuggernautSkip = false;
    uint32_t bombPassCounter = 0;       // Total passes this session (for logging)
    uint32_t bombExplosionCounter = 0;  // Total explosions this session
    // ── Gamemode visual overrides ───────────────────────────────────
    float cameraFov = 0.0f;         // 0 = no override
    bool forceFirstPerson = false;
    bool hideHealthbars = false;
    bool ragdollExplicit = false;   // true if gamemode defines ragdoll_enabled
    bool ragdollEnabled = false;    // value when ragdollExplicit is true
    bool bloodExplicit = false;     // true if gamemode defines blood_enabled
    bool bloodEnabled = false;      // value when bloodExplicit is true
    // ── Generic disaster runtime (JSON mode packs) ──────────────────
    // Data-driven: a mode pack declares capabilities/disasters and the server
    // resolves them into an action graph before the match. No mode-name branch.
    uint32_t matchSeed = 0;                       // replicated round seed
    MimitaGamemode::ActionGraph disasterGraph;    // resolved capability schedule
    MimitaGamemode::DisasterState disaster;       // active disaster state
    MimitaGamemode::DisasterPrimitiveState disasterPrimitives; // runtime hazards
    uint32_t disasterPhaseStartTick = 0;          // tick the active phase began
    // Survive-the-disasters per-server loop state. The disaster number is the
    // 1-based round index; the counter store persists it across restarts.
    uint32_t surviveDisasterNumber = 0;
    uint32_t surviveSelectedNumber = 0;           // last number announced
    std::string lastDisasterId;                   // no-immediate-repeat guard
    bool surviveRoundResolved = false;            // one result edge per round
    std::unordered_map<std::string, uint32_t> surviveShopPadNextTick;

    // ── Procedural world (Infinite Dungeon Slayer) ──────────────────
    // Server-owned room lifecycle state, replicated via DuelStatePacket.
    MimitaProcedural::ProceduralWorldState procedural;
    // Requests queued by server commands and applied on the next server tick,
    // which owns the world, npcWorld, and npcSystem. Kept outside
    // `procedural` so a start/stop reset cannot clobber a same-tick request.
    struct PendingProceduralRequest
    {
        bool start = false;
        std::string modeId;
        uint32_t seed = 0;
        uint32_t requesterId = 0;
        bool stop = false;
        bool generateNext = false;
        bool teleportHighest = false;
        uint32_t teleportRequesterId = 0;
    } pendingProcedural;
};

// Singleton gamemode state for the current server process.
//
// The single definition of this signature lives in server-gamemode.cpp and
// carries the owner's numbers. Every unit that calls serverGamemodeState()
// odr-uses the symbol with its own numbers, so objects compiled against
// different layouts cannot be linked into one generation.
//
// offsetof on a type with non-trivial members is conditionally supported (it is
// exact here for every supported toolchain), so the one use is local to this
// constant and the diagnostic is silenced once instead of in 38 dependents.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif
inline constexpr std::size_t kServerGamemodeStateMatchModeOffset =
    offsetof(ServerGamemodeState, matchMode);
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

extern const ServerGamemodeStateLayout<
    sizeof(ServerGamemodeState),
    kServerGamemodeStateMatchModeOffset>
    kServerGamemodeStateLayoutSignature;

ServerGamemodeState& resolveServerGamemodeState(
    std::uint32_t callerStructSize, std::uint32_t callerMatchModeOffset,
    const char* callerFile);

inline ServerGamemodeState& serverGamemodeState()
{
    (void)&kServerGamemodeStateLayoutSignature;
    return resolveServerGamemodeState(
        static_cast<std::uint32_t>(sizeof(ServerGamemodeState)),
        static_cast<std::uint32_t>(kServerGamemodeStateMatchModeOffset),
        __FILE__);
}

// ── Payload NPC observation telemetry (npc-behavior §19,
// R-NPC-TELEMETRY-02/03). Read-only helpers so the batched npc.window writer in
// server-npcs.cpp reuses the payload route projection and return latch instead
// of duplicating them. routeTotal receives PayloadRuntime::totalDistance;
// returns the route distance at the nearest authored route point, or -1 when
// the active mode has no payload route.
float serverPayloadRouteDistance(const glm::vec3& position, float& routeTotal);
bool serverPayloadReturnActive(uint32_t actorId);

// Select the active mode's spawn for a newly joining actor when its map
// spawns are assigned. Returns false until mode spawn setup is ready so the
// caller can use the generic world spawn picker during startup.
bool serverGamemodeSpawnPointForNewActor(std::uint32_t actorId,
                                         glm::vec3* outPosition);

// Authoritative match lifecycle-rule queries. These read the active
// ServerGamemodeState so damage/respawn/NPC code has one source of truth.
// serverMatchRespawnsEnabled: false => one-life; dead actors become Spectating.
bool serverMatchRespawnsEnabled();
bool serverPlayerRespawnsEnabled(uint32_t playerId);
bool serverActorRespawnsEnabled(uint32_t actorId);
bool serverFriendlyFireEnabled();
bool serverFriendlyFireBlocks(
    uint32_t attackerId, bool attackerNpc,
    uint32_t victimId, bool victimNpc,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    const char* path, uint32_t tick);
void serverConsumeNpcWaveLife(uint32_t playerId);
// Generic per-actor lives policy plus shared melee spawn protection. Actors on
// the mode's lives team respawn only while lives remain.
bool serverMeleeActorProtected(uint32_t actorId);
void serverActorNoteSpawn(uint32_t actorId, uint32_t protectionTicks);
bool serverActorConsumeLife(uint32_t actorId);
bool serverActorHasLives(uint32_t actorId);
bool serverActorLivesApplyToTeam(int team);
bool serverAftermathActive();
// Effective respawn delay in seconds (unset falls back to the legacy 0.01s).
float serverMatchRespawnSeconds();
float serverActorRespawnSeconds(uint32_t actorId);

// Role-resolved spawn data for one authoritative actor. Values are 0/empty when
// the actor has no role or the role does not override that field, so callers
// keep their legacy/default behavior. Weapon list comes from the referenced
// weapon set (no weapon definitions are duplicated inside roles).
struct ActorSpawnProfile
{
    bool hasRole = false;
    std::string roleId;
    int health = 0;                       // 0 = no override
    int weaponSetId = 0;                  // 0 = no override
    std::string startingWeapon;
    std::string avatarName;
    bool avatarForced = false;
    bool allowAvatarLiveChange = true;
    std::vector<std::string> allowedAvatars;
    std::vector<std::string> deniedAvatars;
    std::vector<std::string> weapons;     // resolved role loadout (may be empty)
    std::string movementPreset;           // resolved/validated role movement preset
    std::string behaviorProfileId;        // resolved/validated role behavior profile
    std::string actorPresetId;            // resolved actor preset owning the movement policy
    std::unordered_map<std::string, std::pair<int, int>> weaponAmmo; // magazine, reserve
};
ActorSpawnProfile serverResolveActorSpawnProfile(uint32_t actorId);
bool serverSetActorPreset(uint32_t actorId, const std::string& presetId);
void serverClearActorPreset(uint32_t actorId);
void serverMarkActorPresetApplied(uint32_t actorId, const std::string& presetId);
bool serverActivateActorPreset(const std::string& presetId);
void serverResetActorPreset();

// Start the shared server runtime with the given mode rules. Duel, FFA, TDM,
// and sandbox all use this same lifecycle owner.
void serverStartMode(const ServerGamemodeState& rules);

// Compatibility entry point for existing duel callers.
void serverGamemodeStart(const ServerGamemodeState& rules);

// Capture the pristine GLB-only world before authored geometry is applied.
// Called from both dedicated and listen-server startup, and on every map swap.
void serverCaptureAuthoredBaseWorld(const HeadlessWorld& glbWorld,
                                    const std::string& mapId);

// Publish the current config/geometry identity after an authoritative load or
// rebuild. Lives on the server tick so remote clients can apply the same view.
void serverMarkAuthoredGeometryApplied();
void serverSeedAuthoredCache(const HeadlessWorld& authoredWorld);

bool serverQueueAuthoredGeometryRebuild(
    ServerGamemodeState& d, const HeadlessWorld& world,
    const std::string& mapId, uint64_t signature, uint32_t tick);
bool serverDrainAuthoredGeometryRebuild(
    SOCKET sock, ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    HeadlessWorld& world, World& npcWorld, uint32_t tick,
    uint64_t& totalPacketsOut);
void serverCancelAuthoredGeometryRebuild();

// Reliable chunked server→client map config snapshot. The host client keeps
// local file authority and is deliberately excluded from broadcasts.
void serverBroadcastMapConfigSnapshot(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint64_t& totalPacketsOut);
void serverSendMapConfigSnapshotToPlayer(SOCKET sock, ServerPlayer& player,
                                         uint64_t& totalPacketsOut);

// R-LUAU-PROMPT-01 / R-LUAU-REMOTE-01: chunked reliable Luau snapshots
// (PACKET_LUAU_SNAPSHOT). The host client keeps local project authority
// and is excluded, mirroring the map-config sender above.
void serverSendLuauSnapshotToPlayer(SOCKET sock, ServerPlayer& player,
                                    uint8_t snapshotKind,
                                    const std::string& json,
                                    uint64_t revision, uint32_t tick,
                                    uint64_t& totalPacketsOut);
void serverSendLuauClientProjectToPlayer(SOCKET sock, ServerPlayer& player,
                                         uint32_t tick,
                                         uint64_t& totalPacketsOut);
void serverSendLuauInteractionsToPlayer(SOCKET sock, ServerPlayer& player,
                                        uint32_t tick,
                                        uint64_t& totalPacketsOut);
// A session authority: queue one reliable bounded result to the requester.
void serverSendLuauSessionResultToPlayer(
    SOCKET sock, ServerPlayer& player, uint32_t requestId, bool accepted,
    const std::string& reason, const std::string& resultJson,
    uint64_t revision, uint32_t tick, uint64_t& totalPacketsOut);
void serverTickLuauSnapshots(
    SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick, uint64_t& totalPacketsOut);

// Called every server tick while the server runs a managed gamemode.
// `npcs`/`npcSystem`/`npcIdsAlive` let the engine drop the practice NPC(s)
// the moment the real duel starts (both players active).
void serverGamemodeTick(SOCKET sock,
                    std::unordered_map<uint32_t, ServerPlayer>& players,
                    HeadlessWorld& world,
                    World& npcWorld,
                    std::unordered_map<uint32_t, ServerNpc>& npcs,
                    NpcSystem& npcSystem,
                    std::unordered_set<uint32_t>& npcIdsAlive,
                    uint32_t tick,
                    uint64_t& totalPacketsOut);

// R-REWARD-SHARE-01: record one server-confirmed player hit on an NPC victim.
// One owner for the contribution ledger; every existing NPC damage sink calls
// this with the damage it actually applied. Non-player attackers are ignored.
void serverRecordNpcDamageContribution(uint32_t victimNpcId,
                                       uint32_t victimTransformEpoch,
                                       uint32_t attackerPlayerId,
                                       int64_t damage);

// Read-only reward-ledger view for the Luau `reward.get_share` capability.
// The ledger itself stays owned by this file; a script cannot change it.
struct ServerNpcRewardShareView
{
    bool found = false;        // a ledger entry exists for this victim life
    bool paid = false;         // the reward for this victim life was decided
    int64_t damage = 0;        // this player's confirmed damage
    int64_t totalDamage = 0;   // all confirmed player damage on this victim
};
ServerNpcRewardShareView serverNpcRewardShare(uint32_t victimNpcId,
                                              uint32_t playerId);

// Drain the bounded `reward.on_kill` feed. Returns the records recorded since
// the previous drain and clears the queue.
std::vector<ServerGamemodeState::KillRewardRecord>
serverTakeKillRewardRecords();

// Record/drain the bounded `combat.on_hit` feed. The damage owner calls the
// recorder; the script host drains it on the next server tick.
void serverRecordConfirmedHit(const ServerGamemodeState::ConfirmedHitRecord& hit);
std::vector<ServerGamemodeState::ConfirmedHitRecord>
serverTakeConfirmedHits();

// R-UPGRADE-EXPLOSIVE-01: apply the authored explosive-shotgun radial blast at
// an accepted pellet impact. The helper resolves upgrade ownership from the
// server-accepted session profile and pays nearby enemies only, excluding the
// direct victim so one pellet never double-dips. No-op without the item.
void serverApplyExplosiveShotgunBlast(
    uint32_t ownerPlayerId, const glm::vec3& point,
    uint32_t directVictimId, uint8_t directVictimType,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs, uint32_t tick,
    SOCKET sock, uint64_t& totalPacketsOut);

// Single authoritative kill owner. Every lethal path calls this once. It
// heals and credits a player killer, broadcasts exactly one reliable
// KillEventPacket to every client (killer, victim, and observers), and queues
// one ServerGamemodeKillEvent for scoring, respawn, and persistence on the next
// serverGamemodeTick. `npcs` may be null when the caller only has players.
void serverGamemodeRecordKill(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>* npcs,
    uint32_t killerId, uint8_t killerEntityType,
    uint32_t victimId, uint8_t victimEntityType,
    const std::string& weaponId,
    const std::string& weaponDisplayName,
    uint64_t correlationId,
    const glm::vec3& killerPos,
    const glm::vec3& victimPos,
    uint32_t tick,
    uint64_t& totalPacketsOut);

// Spawn a generic area effect (fire/smoke/dark-bang) at a world position.
// Server-authoritative; the effect is ticked at fixed 60 Hz. Returns the id.
uint32_t serverSpawnAreaEffect(AreaEffectKind kind, uint32_t ownerActorId,
                               int ownerTeam, const glm::vec3& position,
                               float radius, float height, int durationTicks,
                               int damagePerTick, int damageIntervalTicks,
                               bool damagesEnemiesOnly);

// Spawn the area effect a grenade leaves behind, if its definition has one.
// Returns 0 for direct-explosion grenades (e.g. frag) or unknown ids.
uint32_t serverSpawnGrenadeAreaEffect(const std::string& grenadeId,
                                      uint32_t ownerActorId, int ownerTeam,
                                      const glm::vec3& position);

// A player pressed Space on the win/lose screen: skip the rematch timer and
// start the next managed match immediately (next tick).
void serverGamemodeRematchNow();

// Host-only changemap command: reload the given map live on the next tick.
void serverGamemodeRequestMapChange(const std::string& mapId);

// R-TDM-LUAU-LIFECYCLE-01: Luau-owned map voting. The script opens and closes
// the vote and chooses the authoritative selected map; native validates the
// candidate list, records one vote per connected player, tallies and
// replicates the state to clients.
struct ServerMapVoteView
{
    bool active = false;
    bool expired = false;
    std::vector<std::string> candidates;
    std::vector<std::pair<std::string, int>> tally;
    int totalVotes = 0;
    float remainingSeconds = 0.0f;
    std::string selectedMap;
    std::string selectedReason;
    std::uint64_t revision = 0;
};
ServerMapVoteView serverGamemodeMapVoteView();
bool serverGamemodeStartMapVote(const std::vector<std::string>& candidates,
                                float durationSeconds, std::string& error);
bool serverGamemodeFinishMapVote(const std::string& selectedMap,
                                 const std::string& reason,
                                 std::string& error);
bool serverGamemodeRecordMapVote(std::uint32_t playerId,
                                 const std::string& mapId);
void serverGamemodeSendLuauMapVoteToPlayer(
    SOCKET sock, ServerPlayer& player, uint32_t tick,
    uint64_t& totalPacketsOut);
void serverGamemodeSendLuauWeaponDefinitionsToPlayer(
    SOCKET sock, ServerPlayer& player, uint32_t tick,
    uint64_t& totalPacketsOut);
// Debug-only: assign the objective carrier on the next authoritative tick.
// targetActorId 0 means the requester.
void serverGamemodeRequestObjectiveGive(uint32_t requesterActorId,
                                        uint32_t targetActorId);
std::string serverActiveTeamList();
bool serverRequestTeamChange(uint32_t playerId, int requestedTeam,
                             SOCKET sock,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             std::unordered_map<uint32_t, ServerNpc>& npcs,
                             uint32_t tick, uint64_t& totalPacketsOut,
                             std::string& message);
void serverRespawnAllActors(SOCKET sock,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t tick, uint64_t& totalPacketsOut);

// Focused, world-independent selftest for the round-based match lifecycle.
// Validates roster sizing, team ordering, round-win tallying, victory
// threshold, and stale-round versioning without a World/NpcSystem. Returns
// true on success and fills `report` with a human-readable summary.
bool serverCounterStrikeRoundSelfTest(std::string& report);

// Selftest for map spawn-tag classification (spawnpoint.CT / spawnpoint.T).
bool serverSpawnTagSelfTest(std::string& report);

// Starts the shared community map runtime without enabling match scoring.
void serverCommunityMapStart(const std::vector<std::string>& mapPool,
                             const std::string& mapId,
                             bool autoRotation,
                             uint32_t rotationMinutes,
                             int weaponSetId);
void serverCommunitySetMode(const std::string& modeId);
void serverCommunitySetWeaponSet(int weaponSetId);
bool serverCommunityWeaponAllowed(const std::string& weaponId);
bool serverCommunityWeaponAllowed(const ServerPlayer& player,
                                 const std::string& weaponId);
int serverCommunityWeaponNativeSlot(int logicalSlot);
int serverCommunityWeaponLogicalSlot(const std::string& weaponId);
int serverCommunityWeaponNativeSlot(const ServerPlayer& player, int logicalSlot);
int serverCommunityWeaponLogicalSlot(const ServerPlayer& player, const std::string& weaponId);
void serverCommunityStartMatch(bool skipIntermission = false,
                               const std::string& requestedMode = {});
void serverGamemodeRequestJuggernautSkip();

// ── Procedural world (Infinite Dungeon Slayer) server API ─────────────
// Starts the mode: loads the room recipe once, appends lobby + room 1
// collision geometry to the headless worlds, spawns room 1's encounter, locks
// its exit, and leaves replication to the match-state broadcast. Call
// serverProceduralWorldStop first when restarting.
bool serverProceduralWorldStart(const std::string& modeId, uint32_t seed,
                                HeadlessWorld& world, World& npcWorld,
                                std::unordered_map<uint32_t, ServerNpc>& npcs);

// Advances the encounter each server tick. Returns true when the replicated
// state changed (room completed / next room generated / door unlocked).
bool serverProceduralWorldTick(SOCKET sock,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               HeadlessWorld& world,
                               World& npcWorld,
                               std::unordered_map<uint32_t, ServerNpc>& npcs,
                               NpcSystem& npcSystem,
                               uint32_t tick);

// Disables procedural mode and removes only procedural rooms, encounter NPCs,
// and barriers. Unrelated sandbox/map/NPC state is left untouched.
void serverProceduralWorldStop(HeadlessWorld& world, World& npcWorld,
                               std::unordered_map<uint32_t, ServerNpc>& npcs,
                               NpcSystem& npcSystem);

// True when the id belongs to the active procedural encounter. Used to disable
// normal NPC respawn for procedural actors.
bool serverProceduralWorldOwnsNpc(uint32_t entityId);

// World-space entrance of the highest accessible room. False when no procedural
// mode is active.
bool serverProceduralWorldTeleportTarget(glm::vec3& outPosition);

// ── Bomb Tag server tick ──────────────────────────────────────────────
// Called every server tick when matchMode == "bombtag".
// Handles bomb timer countdown, physical contact validation with rewind,
// bomb transfer, explosion, shuffle-bag holder selection, and state replication.
void serverBombTagTick(SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       HeadlessWorld& world,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       NpcSystem& npcSystem,
                       uint32_t tick,
                       uint64_t& totalPacketsOut);

// ── Bomb Tag match start ──────────────────────────────────────────────
// Transitions community mode into bomb tag. Initializes shuffle bag,
// selects first bomb holder, sets timer.
void serverBombTagStartMatch(bool skipIntermission = false);

} // namespace MimitaNet
