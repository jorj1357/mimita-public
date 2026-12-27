// 09 01 2026, 13 25
/* purpose
* Owns client-side replicated state for the community FFA and TDM modes.
* Accepts generic match snapshots and exposes phase, score, timer, and leaderboard data.
* Feeds confirmed score changes to the community match HUD.
* Does not own Duel matchmaking or the authoritative server simulation.
* Does not decide win conditions or mutate player health.
* Does not render UI directly.
*/
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include "network/schema/packet-snapshot.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-player.h"
#include "network/schema/packet-gamemode.h"
#include "gui/hud/match-leaderboard.h"
#include "physics/movement/movement-config-types.h"
#include <glm/glm.hpp>

struct MatchRoleDefinition;

namespace MimitaNet {

class CommunityMatchClient
{
public:
    static CommunityMatchClient& instance();
    // Clears all replicated community-match state before leaving or replacing
    // a server session. Presentation caches are cleared through the same
    // session boundary so an old countdown cannot survive reconnect.
    void reset();
    void onState(const DuelStatePacket& packet);
    void onBombTagState(const BombTagStatePacket& packet);
    void onDisasterState(const DisasterStatePacket& packet);
    bool active() const { return !mMode.empty() && mMode != "duel" && mMode != "sandbox"; }
    bool isBombTag() const { return mMode == "bomb_tag"; }
    const std::string& mode() const { return mMode; }
    uint8_t phase() const { return mPhase; }
    float phaseTimer() const { return mPhaseTimer; }
    float countdownSecondsLeft() const;
    bool countdownElapsed() const;
    uint32_t matchStartTick() const { return mMatchStartTick; }
    // Last authoritative server tick seen, extrapolated forward at the fixed
    // 60 Hz simulation rate for tick-based match values. Countdown presentation
    // uses its separate monotonic wall-clock deadline.
    uint32_t serverTick() const;
    // True while the GO! overlay should be visible. It stays true for the
    // server-sent GO window even if the ACTIVE packet arrives before render.
    bool goVisible() const;
    bool waveBannerVisible() const { return mWaveBannerVisible; }
    uint32_t waveNumber() const { return mWaveNumber; }
    int waveLivesRemaining() const { return mWaveLivesRemaining; }
    uint32_t waveHighest() const { return mWaveHighest; }
    bool matchOver() const { return mMatchOver; }
    int timeLimitSeconds() const { return mTimeLimitSeconds; }
    int goal() const { return mGoal; }
    int redScore() const { return mRedScore; }
    int blueScore() const { return mBlueScore; }
    // Authoritative arena score pair from DuelStatePacket (blue, orange).
    // Separate from the TDM kill counters above.
    int arenaScoreA() const { return mArenaScoreA; }
    int arenaScoreB() const { return mArenaScoreB; }
    // ── Lua-owned Vehicle Match HUD (server-committed state) ────────
    bool modeOvertime() const { return mModeOvertime; }
    float modeRegulationSecondsLeft() const { return mModeRegulationSecondsLeft; }
    float modeOvertimeSeconds() const { return mModeOvertimeSeconds; }
    float modeAnnouncementTimer() const { return mModeAnnouncementTimer; }
    uint32_t modeEpoch() const { return mModeEpoch; }
    int8_t modeLocalTeam() const { return mModeLocalTeam; }
    const std::string& modePhaseLabel() const { return mModePhaseLabel; }
    const std::string& modeAnnouncement() const { return mModeAnnouncement; }
    float cameraFov() const { return mCameraFov; }
    bool forceFirstPerson() const { return mForceFirstPerson; }
    // ── Round-based match fields ────────────────────────────────────
    uint32_t roundVersion() const { return mRoundVersion; }
    uint32_t roundNumber() const { return mRoundNumber; }
    int roundWins(int team) const { return (team >= 0 && team < 2) ? mRoundWins[team] : 0; }
    int winnerTeam() const { return mWinnerTeam; }
    uint8_t roundEndReason() const { return mRoundEndReason; }
    float roundSeconds() const { return mRoundSeconds; }
    float roundTimerLeft() const { return mRoundTimerLeft; }
    // Team display names in the mode's fixed order (from the gamemode JSON).
    std::string teamName(int team) const;

    // ── Generic objective item (bomb; future payload/capture) ───────
    struct ReplicatedObjective
    {
        bool active = false;
        uint8_t kind = 0;       // ObjectiveKind
        uint8_t state = 0;      // ObjectiveState
        uint8_t team = 0xFF;    // allowed carrier team
        uint32_t carrierId = 0;
        uint32_t interactorId = 0; // active planter/defuser
        glm::vec3 position{0.0f};
        std::string id;
        std::string site;
        float progress = 0.0f;      // 0..1 plant or defuse progress
        uint16_t requiredTicks = 0; // active interaction duration
        uint16_t tapTicks = 0;      // progress per repeated tap
        float timerLeft = 0.0f;     // seconds to explosion when planted
        float interactionRange = 3.0f; // plant/defuse prompt + eligibility range
        uint8_t progressKind = 0;   // 0=none, 1=plant, 2=defuse
        uint8_t interactionMode = 0; // ObjectiveInteractionMode
    };
    const ReplicatedObjective& objective() const { return mObjective; }

    // ── Payload HUD ─────────────────────────────────────────────────
    struct ReplicatedPayloadHud
    {
        bool active = false;
        bool overtime = false;
        bool advancing = false;
        bool blocked = false;
        bool rollingBack = false;
        uint8_t attackers = 0;
        uint8_t defenders = 0;
        uint32_t overtimeTicksLeft = 0;
        uint32_t overtimeTicksMax = 0;
        float distance = 0.0f;
        float totalDistance = 0.0f;
        float progress = 0.0f;
        glm::vec3 cartPosition{0.0f};
    };
    const ReplicatedPayloadHud& payloadHud() const { return mPayload; }
    bool applyActorPreset(const MatchRoleDefinition& preset);
    void refreshActorPreset();
    void resetActorPreset();
    const std::string& actorPresetId() const { return mActorPresetId; }

    // ── Bomb Tag state (replicated from server) ──────────────────────
    uint8_t bombOwnerType() const { return mBombOwnerType; }
    uint32_t bombOwnerPlayerId() const { return mBombOwnerPlayerId; }
    uint32_t bombOwnerNpcIndex() const { return mBombOwnerNpcIndex; }
    uint32_t bombTimerTicks() const { return mBombTimerTicks; }
    uint32_t bombInactiveTicks() const { return mBombInactiveTicks; }
    float bombSecondsRemaining() const { return (float)mBombTimerTicks / 60.0f; }
    bool bombIsActive() const { return mBombInactiveTicks == 0; }
    glm::vec3 bombPosition() const { return mBombPos; }

    // ── Replicated match-actor identity (team / role / state) ────────
    // Mirrors the server's participant identity arrays. Role and preset are
    // 1-based registry indices (0 = none); state is an ActorState.
    struct ReplicatedActorIdentity
    {
        uint32_t actorId = 0;
        uint8_t team = 0xFF;
        uint8_t roleIndex = 0;
        uint8_t state = 0;
        uint8_t actorPresetIndex = 0;
    };
    const std::vector<ReplicatedActorIdentity>& actorIdentities() const { return mActors; }

    // Local player's replicated actor state (ActorState), or 0xFF when the
    // local actor is not present in the current match roster.
    uint8_t localActorState(uint32_t localPlayerId) const;
    // Local player's replicated team, or 0xFF when not present.
    uint8_t localTeam(uint32_t localPlayerId) const;
    // Replicated team for any actor id, or 0xFF when not present.
    uint8_t teamForActor(uint32_t actorId) const;
    // Replicated actor state (ActorState) for any actor id, or 0xFF.
    uint8_t actorState(uint32_t actorId) const;

    bool fighterWeaponChoiceVisible(uint32_t localPlayerId) const;
    bool fighterWeaponChoiceCommitted(uint32_t localPlayerId) const;
    int fighterWeaponChoice() const { return mFighterWeaponChoice; }
    bool selectFighterWeapon(int choice);
    static const char* fighterWeaponId(int choice);
    static const char* fighterWeaponName(int choice);

    // ── ZT run presentation (server-authoritative) ──────────────────
    bool ztAttemptResult() const { return mZtAttemptResult; }
    bool ztFinalResult() const { return mZtFinalResult; }
    bool ztRunWon() const { return mZtRunWon; }
    int ztAttemptsRemaining() const { return mZtAttemptsRemaining; }
    uint32_t ztRunElapsedTicks() const { return mZtRunElapsedTicks; }
    bool ztBossActive() const { return mZtBossActive; }
    const std::string& ztBossName() const { return mZtBossName; }
    int ztBossHp() const { return mZtBossHp; }
    int ztBossMaxHp() const { return mZtBossMaxHp; }
    const std::string& ztMostDamageName() const { return mZtMostDamageName; }
    uint32_t ztMostDamage() const { return mZtMostDamage; }
    const std::string& ztMostHealingName() const { return mZtMostHealingName; }
    uint32_t ztMostHealing() const { return mZtMostHealing; }
    const std::string& ztTopSpeedName() const { return mZtTopSpeedName; }
    float ztTopSpeed() const { return mZtTopSpeed; }
    uint32_t ztCheckpointSerial() const { return mZtCheckpointSerial; }
    const std::string& ztCheckpointName() const { return mZtCheckpointName; }
    uint32_t ztMusicSerial() const { return mZtMusicSerial; }
    const std::string& ztMusicTrack() const { return mZtMusicTrack; }
    bool ztMusicPlaying() const { return mZtMusicPlaying; }
    bool ztFog() const { return mZtFog; }
    bool ztRain() const { return mZtRain; }
    bool ztTorchLighting() const { return mZtTorchLighting; }

    // ── Disaster state (replicated mode-pack disaster) ───────────────
    // Server-authoritative identity, seed, window, and resolved winner. The
    // client only displays this; it never decides disaster outcomes.
    bool disasterConfigured() const { return mDisasterConfigured; }
    bool disasterActive() const { return mDisasterActive; }
    const std::string& disasterId() const { return mDisasterId; }
    const std::string& disasterName() const { return mDisasterName; }
    const std::string& disasterDescription() const { return mDisasterDescription; }
    uint32_t disasterSeed() const { return mDisasterSeed; }
    uint32_t disasterStartTick() const { return mDisasterStartTick; }
    uint32_t disasterDurationTicks() const { return mDisasterDurationTicks; }
    uint32_t disasterWinner() const { return mDisasterWinner; }
    uint8_t disasterResolveSource() const { return mDisasterResolveSource; }

    // ── Loss aftermath (server-authored, per recipient) ─────────────
    bool aftermathActive() const { return mAftermathActive; }
    bool aftermathLocal() const;
    uint8_t aftermathStage() const { return mAftermathStage; }
    uint32_t aftermathTargetActorId() const { return mAftermathTargetActorId; }
    uint32_t aftermathMoverActorId() const { return mAftermathMoverActorId; }
    glm::vec3 aftermathMoverPos() const { return mAftermathMoverPos; }
    uint32_t aftermathSoundSerial() const { return mAftermathSoundSerial; }
    uint8_t aftermathSoundIndex() const { return mAftermathSoundIndex; }
    // Drains one queued scare sound. The queue preserves every replicated
    // serial even when several state packets arrive within one render frame.
    bool takeAftermathSound(uint8_t& outIndex);
    bool aftermathHideHud() const { return mAftermathHideHud; }
    bool aftermathMuteAudio() const { return mAftermathMuteAudio; }
    bool aftermathBlackout() const { return mAftermathBlackout; }
    bool aftermathFreezeLocal() const { return mAftermathFreezeLocal; }
    bool aftermathFatalWindow() const { return mAftermathFatalWindow; }

    // ── Procedural world (Infinite Dungeon Slayer) ───────────────────
    // Server-owned room lifecycle state plus seed and generated-room counts.
    // The client only applies this; it never decides room completion.
    const ProceduralWorldNetworkState& procedural() const { return mProcedural; }

private:
    std::string mMode;
    uint8_t mPhase = DUEL_PHASE_WAITING;
    float mPhaseTimer = 0.0f;
    uint32_t mMatchStartTick = 0;
    uint32_t mServerTick = 0;
    uint64_t mServerTickAnchorMs = 0;  // client steady-clock ms when mServerTick was received
    uint64_t mCountdownDeadlineMs = 0; // local projection of the server wall-clock countdown
    float mCountdownSecondsLeftSnapshot = 0.0f;
    uint64_t mGoVisibleUntilMs = 0;   // local wall deadline for the GO! overlay
    bool mSawGoThisMatch = false;      // true once a GO-phase packet was applied
    bool mWaveBannerVisible = false;
    uint32_t mWaveNumber = 0;
    uint32_t mWaveNpcTarget = 0;
    uint32_t mWaveNpcSpawned = 0;
    int mWaveLivesRemaining = 0;
    uint32_t mWaveHighest = 0;
    bool mMatchOver = false;
    int mTimeLimitSeconds = 0;
    int mGoal = 0;
    int mRedScore = 0;
    int mBlueScore = 0;
    int mArenaScoreA = 0;
    int mArenaScoreB = 0;
    bool mModeOvertime = false;
    float mModeRegulationSecondsLeft = 0.0f;
    float mModeOvertimeSeconds = 0.0f;
    float mModeAnnouncementTimer = 0.0f;
    uint32_t mModeEpoch = 0;
    int8_t mModeLocalTeam = -1;
    std::string mModePhaseLabel;
    std::string mModeAnnouncement;
    int mLocalScore = 0;
    uint32_t mMatchId = 0;
    uint32_t mStateVersion = 0;
    uint32_t mRoundVersion = 0;
    uint32_t mFighterWeaponChoiceRoundVersion = 0;
    int mFighterWeaponChoice = -1;
    bool mFighterWeaponChoiceCommitted = false;
    uint32_t mRoundNumber = 0;
    int mRoundWins[2] = {0, 0};
    int mWinnerTeam = -1;
    uint8_t mRoundEndReason = 0;
    float mRoundSeconds = 0.0f;
    float mRoundTimerLeft = 0.0f;
    ReplicatedObjective mObjective;
    ReplicatedPayloadHud mPayload;

    // ── ZT run presentation ─────────────────────────────────────────
    bool mZtAttemptResult = false;
    bool mZtFinalResult = false;
    bool mZtRunWon = false;
    int mZtAttemptsRemaining = 0;
    uint32_t mZtRunElapsedTicks = 0;
    bool mZtBossActive = false;
    std::string mZtBossName;
    int mZtBossHp = 0;
    int mZtBossMaxHp = 0;
    std::string mZtMostDamageName;
    uint32_t mZtMostDamage = 0;
    std::string mZtMostHealingName;
    uint32_t mZtMostHealing = 0;
    std::string mZtTopSpeedName;
    float mZtTopSpeed = 0.0f;
    uint32_t mZtCheckpointSerial = 0;
    std::string mZtCheckpointName;
    uint32_t mZtMusicSerial = 0;
    std::string mZtMusicTrack;
    bool mZtMusicPlaying = false;
    bool mZtFog = false;
    bool mZtRain = false;
    bool mZtTorchLighting = false;

    // ── Bomb Tag replicated state ────────────────────────────────────
    uint8_t mBombOwnerType = 0;        // 0=none, 1=player, 2=npc
    uint32_t mBombOwnerPlayerId = 0;
    uint32_t mBombOwnerNpcIndex = 0;
    uint32_t mBombTimerTicks = 0;
    uint32_t mBombInactiveTicks = 0;
    glm::vec3 mBombPos{0.0f};

    // ── Disaster replicated state ────────────────────────────────────
    bool mDisasterConfigured = false;
    bool mDisasterActive = false;
    std::string mDisasterId;
    std::string mDisasterName;
    std::string mDisasterDescription;
    uint32_t mDisasterSeed = 0;
    uint32_t mDisasterStartTick = 0;
    uint32_t mDisasterDurationTicks = 0;
    uint32_t mDisasterWinner = 0;
    uint8_t mDisasterResolveSource = 0;

    // ── Gamemode visual overrides ──────────────────────────────────
    float mCameraFov = 0.0f;         // 0 = no override
    float mModePreviousCameraFov = 0.0f;
    bool mModeCameraFovCaptured = false;
    bool mForceFirstPerson = false;
    bool mFirstPersonApplied = false;
    bool mPreviousThirdPerson = true;
    uint8_t mRagdollEnabled = 0;     // 0=no override, 1=disabled, 2=enabled
    uint8_t mBloodEnabled = 0;       // 0=no override, 1=disabled, 2=enabled
    bool mOverridesApplied = false;  // true if backups saved + overrides applied
    bool mActorPresetApplied = false;
    float mActorPresetPreviousFov = 100.0f;
    float mActorPresetPreviousPlayerFov = 100.0f;
    bool mActorPresetPreviousThirdPerson = true;
    std::string mActorPresetPreviousAvatar;
    MovementConfig mActorPresetPreviousMovement;
    std::string mActorPresetPreviousMovementName;
    std::string mActorPresetId;
    // Mode-forced movement profile (e.g. Melee "smash") applied for local
    // prediction; saves the pre-mode preset so it can be restored.
    bool mModeMovementPresetApplied = false;
    MovementConfig mModeMovementPrevious;
    std::string mModeMovementPreviousName;
    std::vector<ReplicatedActorIdentity> mActors;
    std::string mLastLocalIdentityFingerprint;
    uint8_t mLastOutlineLocalTeam = 0xFF;
    uint8_t mLastOutlineParticipantCount = 0;
    std::string mPresentationFingerprint;
    ProceduralWorldNetworkState mProcedural;

    // ── Loss aftermath ───────────────────────────────────────────────
    bool mAftermathActive = false;
    uint8_t mAftermathStage = 0;
    uint32_t mAftermathTargetActorId = 0;
    uint32_t mAftermathMoverActorId = 0;
    glm::vec3 mAftermathMoverPos{0.0f};
    uint32_t mAftermathSoundSerial = 0;
    uint8_t mAftermathSoundIndex = 0xFF;
    std::deque<uint8_t> mAftermathSoundQueue;
    bool mAftermathHideHud = false;
    bool mAftermathMuteAudio = false;
    bool mAftermathBlackout = false;
    bool mAftermathFreezeLocal = false;
    bool mAftermathFatalWindow = false;
};

}
