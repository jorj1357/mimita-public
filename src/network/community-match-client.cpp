// 09 01 2026, 13 25
// Relink aid: see the build-friction issue on stale object-cache entries.
/* purpose
* Implements the client-side replicated state owner for FFA and TDM matches.
* Converts authoritative match packets into HUD-ready values and confirmed score events.
* Keeps community match presentation independent from the DuelQueue lifecycle.
* Does not run server simulation or matchmaking.
* Does not render text or own JSON layout parsing.
* Does not accept client-authored scores or win conditions.
*/
#include "network/community-match-client.h"
#include "entities/player.h"
#include "network/schema/packet-gamemode.h"
#include "network/multiplayer-context.h"
#include "physics/physical-entity.h"
#include "procedural/procedural-world-client.h"
#include "terminal/terminal-state.h"
#include "auth/auth-system.h"
#include "killfeed/killfeed.h"
#include "config/settings-backup.h"
#include "config/ragdoll-death-config.h"
#include "config/impact-decals-config.h"
#include "config/player-visuals-config.h"
#include "config/camera-config.h"
#include "config/gameplay-config.h"
#include "entities/aimbody-config.h"
#include "camera.h"
#include "gamemode/gamemode.h"
#include "gamemode/gamemode-runtime-resolver.h"
#include "gamemode/match-roles.h"
#include "config/player-settings.h"
#include "config/movement-config.h"
#include "motion/motion-policy.h"
#include "combat/actor-preset-weapons.h"
#include "gui/hud/healthbar-config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "avatar/avatar.h"
#include "vehicles/vehicle-system.h"
#include "audio/audio.h"
#include "effects/effect-part.h"
#include "gamemode/map-config.h"
#include "physics/physical-entity.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <nlohmann/json.hpp>

namespace MimitaNet {

namespace {
// Client-side steady clock in milliseconds. It extrapolates server tick-based
// match values and projects the countdown's authoritative wall time locally.
// This local clock is never sent to the server.
uint64_t clientSteadyNowMs()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}
} // namespace

CommunityMatchClient& CommunityMatchClient::instance()
{
    static CommunityMatchClient state;
    return state;
}

uint8_t CommunityMatchClient::localActorState(uint32_t localPlayerId) const
{
    return actorState(localPlayerId);
}

uint8_t CommunityMatchClient::actorState(uint32_t actorId) const
{
    if (actorId == 0) return 0xFF;
    for (const auto& a : mActors)
        if (a.actorId == actorId) return a.state;
    return 0xFF;
}

uint8_t CommunityMatchClient::localTeam(uint32_t localPlayerId) const
{
    return teamForActor(localPlayerId);
}

uint8_t CommunityMatchClient::teamForActor(uint32_t actorId) const
{
    if (actorId == 0) return 0xFF;
    for (const auto& a : mActors)
        if (a.actorId == actorId) return a.team;
    return 0xFF;
}

const char* CommunityMatchClient::fighterWeaponId(int choice)
{
    static const char* ids[] = {"revolver", "shotgun", "spyknife", "rocket_launcher"};
    return choice >= 0 && choice < 4 ? ids[choice] : "";
}

const char* CommunityMatchClient::fighterWeaponName(int choice)
{
    static const char* names[] = {"Revolver", "Shotgun", "Spy Knife", "Rocket Launcher"};
    return choice >= 0 && choice < 4 ? names[choice] : "";
}

bool CommunityMatchClient::fighterWeaponChoiceVisible(uint32_t localPlayerId) const
{
    if (mMode != "juggernaut" || mFighterWeaponChoiceCommitted || localTeam(localPlayerId) != 0)
        return false;
    return mPhase == DUEL_PHASE_INTERMISSION || mPhase == DUEL_PHASE_COUNTDOWN ||
           mPhase == DUEL_PHASE_GO;
}

bool CommunityMatchClient::fighterWeaponChoiceCommitted(uint32_t localPlayerId) const
{
    return mMode == "juggernaut" && localTeam(localPlayerId) == 0 &&
           mFighterWeaponChoiceCommitted;
}

bool CommunityMatchClient::selectFighterWeapon(int choice)
{
    if (choice < 0 || choice >= 4 || mMode != "juggernaut" ||
        mFighterWeaponChoiceCommitted)
        return false;
    mFighterWeaponChoice = choice;
    mFighterWeaponChoiceCommitted = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "weapon.selection.requested", "local-fighter", "juggernaut-popup",
        mServerTick,
        nlohmann::json{{"choice", choice}, {"weapon", fighterWeaponId(choice)},
                       {"round", mRoundNumber}, {"round_version", mRoundVersion}});
    return true;
}

std::string CommunityMatchClient::teamName(int team) const
{
    const Gamemode& gm = GamemodeRegistry::instance().get(mMode);
    if (team >= 0 && team < (int)gm.teams.size())
        return gm.teams[(size_t)team].displayName;
    if (team >= 0 && team < (int)gm.teamNames.size())
        return gm.teamNames[(size_t)team];
    return {};
}

void CommunityMatchClient::reset()
{
    LuauMotionPolicy::clearClient("match_reset");
    GamemodeRuntimeResolver::clearClient();
    resetActorPreset();
    if (mModeMovementPresetApplied) {
        MovementJsonConfig::instance().applyRuntimeConfig(
            mModeMovementPrevious, mModeMovementPreviousName);
        mModeMovementPresetApplied = false;
    }
    // Restore backups if overrides were applied. Camera FOV is memory-only so
    // leaving a mode can never rewrite config/camconfig.json.
    if (mOverridesApplied) {
        SettingsBackup::instance().restoreBackups();
        mOverridesApplied = false;
    }
    if (mModeCameraFovCaptured) {
        auto& data = const_cast<CameraConfigData&>(CamConfig::instance().data());
        data.fov = mModePreviousCameraFov;
        mModeCameraFovCaptured = false;
    }

    mMode.clear();
    mPhase = DUEL_PHASE_WAITING;
    mPhaseTimer = 0.0f;
    mMatchStartTick = 0;
    mServerTick = 0;
    mServerTickAnchorMs = 0;
    mCountdownDeadlineMs = 0;
    mCountdownSecondsLeftSnapshot = 0.0f;
    mGoVisibleUntilMs = 0;
    mSawGoThisMatch = false;
    mWaveBannerVisible = false;
    mWaveNumber = 0;
    mWaveNpcTarget = 0;
    mWaveNpcSpawned = 0;
    mWaveLivesRemaining = 0;
    mWaveHighest = 0;
    mMatchOver = false;
    mTimeLimitSeconds = 0;
    mGoal = 0;
    mRedScore = 0;
    mBlueScore = 0;
    mLocalScore = 0;
    mMatchId = 0;
    mStateVersion = 0;
    mRoundVersion = 0;
    mFighterWeaponChoiceRoundVersion = 0;
    mFighterWeaponChoice = -1;
    mFighterWeaponChoiceCommitted = false;
    mRoundNumber = 0;
    mRoundWins[0] = mRoundWins[1] = 0;
    mWinnerTeam = -1;
    mRoundEndReason = 0;
    mRoundSeconds = 0.0f;
    mRoundTimerLeft = 0.0f;
    mModeOvertime = false;
    mModeRegulationSecondsLeft = 0.0f;
    mModeOvertimeSeconds = 0.0f;
    mModeAnnouncementTimer = 0.0f;
    mModeEpoch = 0;
    mModeLocalTeam = -1;
    mModePhaseLabel.clear();
    mModeAnnouncement.clear();
    mObjective = ReplicatedObjective{};
    mPayload = ReplicatedPayloadHud{};
    mZtAttemptResult = false;
    mZtFinalResult = false;
    mZtRunWon = false;
    mZtAttemptsRemaining = 0;
    mZtRunElapsedTicks = 0;
    mZtBossActive = false;
    mZtBossName.clear();
    mZtBossHp = 0;
    mZtBossMaxHp = 0;
    mZtMostDamageName.clear();
    mZtMostDamage = 0;
    mZtMostHealingName.clear();
    mZtMostHealing = 0;
    mZtTopSpeedName.clear();
    mZtTopSpeed = 0.0f;
    mZtCheckpointSerial = 0;
    mZtCheckpointName.clear();
    mZtMusicSerial = 0;
    mZtMusicTrack.clear();
    mZtMusicPlaying = false;
    mZtFog = false;
    mZtRain = false;
    mZtTorchLighting = false;
    mBombOwnerType = 0;
    mBombOwnerPlayerId = 0;
    mBombOwnerNpcIndex = 0;
    mBombTimerTicks = 0;
    mBombInactiveTicks = 0;
    mBombPos = glm::vec3(0.0f);
    mAftermathActive = false;
    mAftermathStage = 0;
    mAftermathTargetActorId = 0;
    mAftermathMoverActorId = 0;
    mAftermathMoverPos = glm::vec3(0.0f);
    mAftermathSoundSerial = 0;
    mAftermathSoundIndex = 0xFF;
    mAftermathSoundQueue.clear();
    mAftermathHideHud = false;
    mAftermathMuteAudio = false;
    mAftermathBlackout = false;
    mAftermathFreezeLocal = false;
    mAftermathFatalWindow = false;
    mLastOutlineLocalTeam = 0xFF;
    mLastOutlineParticipantCount = 0;
    mPresentationFingerprint.clear();
    mCameraFov = 0.0f;
    mForceFirstPerson = false;
    RagdollDeathConfig::instance().clearRuntimeOverride();
    ImpactDecalsConfig::instance().clearRuntimeBloodOverride();
    if (mFirstPersonApplied) {
        THE_CAMERA.thirdPerson = mPreviousThirdPerson;
        mFirstPersonApplied = false;
    }
    mRagdollEnabled = 0;
    mBloodEnabled = 0;

    mDisasterConfigured = false;
    mDisasterActive = false;
    mDisasterId.clear();
    mDisasterName.clear();
    mDisasterDescription.clear();
    mDisasterSeed = 0;
    mDisasterStartTick = 0;
    mDisasterDurationTicks = 0;
    mDisasterWinner = 0;
    mDisasterResolveSource = 0;

    mActors.clear();
    mLastLocalIdentityFingerprint.clear();
    mProcedural = ProceduralWorldNetworkState{};
    // Forget the client-side door handle so a map change cannot leave it
    // pointing at a reused physical-entity id.
    clientProceduralWorldReset();

    MatchLeaderboard::instance().clear();
    KillfeedManager::instance().clear();
}

bool CommunityMatchClient::applyActorPreset(const MatchRoleDefinition& preset)
{
    if (!mActorPresetApplied) {
        mActorPresetPreviousFov = CamConfig::instance().data().fov;
        mActorPresetPreviousPlayerFov = GetPlayerSettings().fov;
        mActorPresetPreviousThirdPerson = THE_CAMERA.thirdPerson;
        mActorPresetPreviousAvatar = GetPlayerSettings().avatarName;
        mActorPresetPreviousMovement = MovementJsonConfig::instance().config();
        mActorPresetPreviousMovementName = MovementJsonConfig::instance().activePresetName();
    }
    mActorPresetId = preset.id;
    mActorPresetApplied = true;

    if (preset.forceFov && preset.cameraFov > 0.0f) {
        CamConfig::instance().data().fov = preset.cameraFov;
        GetPlayerSettings().fov = preset.cameraFov;
    }
    if (preset.forceFirstPerson)
        THE_CAMERA.thirdPerson = false;
    else if (preset.forceThirdPerson)
        THE_CAMERA.thirdPerson = true;
    if (preset.avatarForced && !preset.avatarName.empty())
        GetPlayerSettings().avatarName = preset.avatarName;
    else if (!preset.allowedAvatars.empty() || !preset.deniedAvatars.empty()) {
        const std::string& currentAvatar = GetPlayerSettings().avatarName;
        if (!isAvatarAllowedByPolicy(currentAvatar, preset.allowedAvatars, preset.deniedAvatars)) {
            const std::string fallback = preset.avatarName;
            if (!fallback.empty() && isAvatarAllowedByPolicy(
                    fallback, preset.allowedAvatars, preset.deniedAvatars))
                GetPlayerSettings().avatarName = fallback;
            else if (!preset.allowedAvatars.empty())
                GetPlayerSettings().avatarName = preset.allowedAvatars.front();
        }
    }
    if (!preset.movementPreset.empty()) {
        MovementConfig movement;
        if (MovementJsonConfig::instance().loadPresetInto(preset.movementPreset, movement))
            MovementJsonConfig::instance().applyRuntimeConfig(movement, preset.movementPreset);
    }

    ActorPresetWeapons::apply(preset);

    Debug::log(Debug::Category::General,
        "[ACTOR PRESET] applied id=%s fov=%.0f forcedFov=%d firstPerson=%d thirdPerson=%d avatar=%s movement=%s weaponSet=%s\n",
        preset.id.c_str(), preset.cameraFov, (int)preset.forceFov,
        (int)preset.forceFirstPerson, (int)preset.forceThirdPerson,
        preset.avatarName.empty() ? "none" : preset.avatarName.c_str(),
        preset.movementPreset.empty() ? "none" : preset.movementPreset.c_str(),
        preset.weaponSet.empty() ? "none" : preset.weaponSet.c_str());
    return true;
}

bool CommunityMatchClient::aftermathLocal() const
{
    return mAftermathActive && mAftermathTargetActorId != 0 &&
        mAftermathTargetActorId == MP_CONTEXT.localPlayerId;
}

bool CommunityMatchClient::takeAftermathSound(uint8_t& outIndex)
{
    if (mAftermathSoundQueue.empty())
        return false;
    outIndex = mAftermathSoundQueue.front();
    mAftermathSoundQueue.pop_front();
    return true;
}

void CommunityMatchClient::refreshActorPreset()
{
    if (!mActorPresetApplied) return;
    const MatchRoleDefinition* preset =
        MatchRoleRegistry::instance().getActorPreset(mActorPresetId);
    if (preset) applyActorPreset(*preset);
}

void CommunityMatchClient::resetActorPreset()
{
    if (!mActorPresetApplied)
        return;
    CamConfig::instance().data().fov = mActorPresetPreviousFov;
    GetPlayerSettings().fov = mActorPresetPreviousPlayerFov;
    THE_CAMERA.thirdPerson = mActorPresetPreviousThirdPerson;
    GetPlayerSettings().avatarName = mActorPresetPreviousAvatar;
    MovementJsonConfig::instance().applyRuntimeConfig(
        mActorPresetPreviousMovement, mActorPresetPreviousMovementName);
    ActorPresetWeapons::clear();
    Debug::log(Debug::Category::General,
        "[ACTOR PRESET] reset id=%s restoredFov=%.0f restoredThirdPerson=%d\n",
        mActorPresetId.c_str(), mActorPresetPreviousFov,
        (int)mActorPresetPreviousThirdPerson);
    mActorPresetApplied = false;
    mActorPresetId.clear();
}

void CommunityMatchClient::onState(const DuelStatePacket& packet)
{
    // Accept all community match modes (FFA, TDM, Bomb Tag, and any future mode).
    // The old character-prefix filter (matchMode[0] == 'f' || 't') is deprecated.
    // State versions order match content. The server-tick anchor is separately
    // constrained to move forward, because a newer state version may be carried
    // by a delayed packet with an older simulation tick.
    if (packet.duelId < mMatchId) return;
    if (packet.duelId == mMatchId) {
        if (packet.stateVersion < mStateVersion) return;
        if (packet.stateVersion == mStateVersion && packet.serverTick < mServerTick) return;
    }

    const uint8_t prevPhase = mPhase;
    const uint32_t prevWaveNumber = mWaveNumber;
    const uint32_t prevWaveSpawned = mWaveNpcSpawned;
    const uint32_t prevMatchId = mMatchId;
    const bool newCountdown = packet.phase == DUEL_PHASE_COUNTDOWN &&
        (prevPhase != DUEL_PHASE_COUNTDOWN || packet.duelId != mMatchId ||
         packet.roundVersion != mRoundVersion || packet.matchStartTick != mMatchStartTick);
    const uint64_t receivedAtMs = clientSteadyNowMs();

    if (packet.phase == DUEL_PHASE_COUNTDOWN) {
        mCountdownSecondsLeftSnapshot = std::max(0.0f, packet.countdownLeft);
        const uint64_t incomingDeadlineMs = receivedAtMs +
            (uint64_t)std::ceil(mCountdownSecondsLeftSnapshot * 1000.0f);
        if (newCountdown || mCountdownDeadlineMs == 0) {
            mCountdownDeadlineMs = incomingDeadlineMs;
        } else {
            // Later snapshots can shorten the estimate, but a delayed or
            // reordered packet can never make the visible countdown increase.
            mCountdownDeadlineMs = std::min(mCountdownDeadlineMs, incomingDeadlineMs);
        }
    }

    // Client-side receipt of an arena score change. The server logs the
    // authoritative arena.goal.detected with its own tick; this records the
    // same change as this client observed it, with the client tick, so a goal
    // has evidence on both sides of the wire. The score itself stays
    // server-authoritative: nothing here decides a goal.
    {
        static uint32_t sSeenScoreA = 0;
        static uint32_t sSeenScoreB = 0;
        static uint32_t sSeenMatchId = 0;
        static bool sFirstOfMatch = false;
        const bool newMatch = packet.duelId != sSeenMatchId;
        if (newMatch)
        {
            // Reset to zero rather than to the packet's score: a client that
            // joins just after the first goal otherwise swallows it (the 1-0
            // aerial goal in run 20261126_193939 was missing for this reason).
            sSeenMatchId = packet.duelId;
            sSeenScoreA = 0;
            sSeenScoreB = 0;
            sFirstOfMatch = true;
        }
        if (packet.scoreA + packet.scoreB > sSeenScoreA + sSeenScoreB)
        {
            const uint32_t clientTick = static_cast<uint32_t>(
                PhysicalEntitySystem::instance().simulationTick());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "arena.goal.received", packet.matchMode,
                "client observed an arena score change", clientTick,
                {{"mode", packet.matchMode},
                 {"score_a", packet.scoreA},
                 {"score_b", packet.scoreB},
                 {"server_tick", packet.serverTick},
                 {"client_tick", clientTick},
                 {"duel_id", packet.duelId},
                 {"first_observation", sFirstOfMatch}});
            // Goal feedback. The score delta says which goal was scored on:
            // a blue point goes into the orange goal. Placeholder assets:
            // assets/sound/vehicle/goal.wav.
            const bool blueScored = packet.scoreA > sSeenScoreA;
            sSeenScoreA = packet.scoreA;
            sSeenScoreB = packet.scoreB;
            sFirstOfMatch = false;
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            glm::vec3 goalCenter(0.0f);
            for (const ArenaGoalConfig& goal : map.arena.goals)
                if (goal.enabled &&
                    goal.team == (blueScored ? "orange" : "blue"))
                {
                    goalCenter = goal.center;
                    break;
                }
            playWorldSound("vehicle/goal", goalCenter, 1.0f, 1.0f, 90.0f);
            if (EffectPart* fx = EffectPartSystem::instance().spawnCustom(
                    goalCenter, glm::vec3(0.45f, 0.85f, 1.0f), 1.4f,
                    "vehicle_goal_fx"))
            {
                fx->scale = 6.0f;
                fx->endScale = 11.0f;
                fx->halfSize = glm::vec3(2.0f);
                fx->alpha = 0.9f;
                fx->endAlpha = 0.0f;
                fx->useEndAlpha = true;
                fx->beam = true;
                fx->endPosition = goalCenter + glm::vec3(0.0f, 0.0f, 12.0f);
            }
        }
    }
    mMatchId = packet.duelId;
    mStateVersion = packet.stateVersion;
    mArenaScoreA = packet.scoreA;
    mArenaScoreB = packet.scoreB;
    mMode = packet.matchMode == "melee" ? "ssbm" : packet.matchMode;
    if (mMode != "juggernaut" || packet.phase == DUEL_PHASE_RESULTS) {
        mFighterWeaponChoiceRoundVersion = packet.roundVersion;
        mFighterWeaponChoice = -1;
        mFighterWeaponChoiceCommitted = false;
    }
    // Server-owned procedural-world state. The client never derives room
    // completion; it stores and renders exactly what the server sent.
    mProcedural = packet.procedural;
    const Gamemode& modeConfig = GamemodeRegistry::instance().get(mMode);
    const std::string previousVehicleProfile =
        VehicleSystem::instance().activeProfileId();
    VehicleSystem::instance().setActiveProfile(modeConfig.vehicleProfile);
    if (!modeConfig.vehicleProfile.empty() &&
        previousVehicleProfile != modeConfig.vehicleProfile) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "client.vehicle.profile.applied", mMode,
            "active gamemode selected a vehicle arcade profile",
            packet.serverTick,
            nlohmann::json{{"mode", mMode},
                           {"profile", modeConfig.vehicleProfile}});
    }
    // The mode's avatar policy applies to the local player too, even when the
    // mode uses gameplay roles without a presentation actor preset.
    if (modeConfig.avatar.configured) {
        if (modeConfig.avatar.forced && !modeConfig.avatar.name.empty()) {
            GetPlayerSettings().avatarName = modeConfig.avatar.name;
        } else if (!modeConfig.avatar.allowed.empty() || !modeConfig.avatar.denied.empty()) {
            const std::string current = GetPlayerSettings().avatarName;
            if (!isAvatarAllowedByPolicy(current, modeConfig.avatar.allowed, modeConfig.avatar.denied)) {
                std::string fallback = modeConfig.avatar.name;
                if (fallback.empty() || !isAvatarAllowedByPolicy(
                        fallback, modeConfig.avatar.allowed, modeConfig.avatar.denied)) {
                    fallback = modeConfig.avatar.allowed.empty()
                        ? std::string() : modeConfig.avatar.allowed.front();
                }
                GetPlayerSettings().avatarName = fallback;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "client.avatar.policy_fallback", current,
                    "local avatar replaced by the active mode allow-list",
                    packet.serverTick,
                    nlohmann::json{{"mode", mMode}, {"rejected", current},
                                   {"selected", fallback}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    std::string replicatedPresetId = packet.actorPresetId;
    if (replicatedPresetId.empty()) replicatedPresetId = modeConfig.actorPresetId;
    const MatchRoleDefinition* actorPreset =
        MatchRoleRegistry::instance().getActorPreset(replicatedPresetId);
    bool sharedPresetIsOverriddenByLocalRole = false;
    for (const auto& actor : mActors) {
        if (actor.actorId != MP_CONTEXT.localPlayerId || actor.roleIndex == 0)
            continue;
        const std::string& roleId =
            MatchRoleRegistry::instance().idForIndex(actor.roleIndex);
        const MatchRoleDefinition* role = MatchRoleRegistry::instance().get(roleId);
        const std::string rolePresetId = role
            ? (role->actorPresetId.empty() && role->actorPreset
                ? role->id : role->actorPresetId)
            : std::string();
        sharedPresetIsOverriddenByLocalRole = !rolePresetId.empty() &&
            mActorPresetId == rolePresetId;
        break;
    }
    if (actorPreset && !sharedPresetIsOverriddenByLocalRole &&
        mActorPresetId != actorPreset->id) {
        applyActorPreset(*actorPreset);
    } else if (!actorPreset && mActorPresetApplied && mActorPresetId == modeConfig.actorPresetId) {
        resetActorPreset();
    }
    // A mode may force one movement profile for every actor (e.g. Melee's
    // "smash"). Apply it for local prediction so the client kernel matches the
    // server-authoritative preset. An actor preset's own movement wins.
    if (modeConfig.movementPreset.empty()) {
        if (mModeMovementPresetApplied) {
            MovementJsonConfig::instance().applyRuntimeConfig(mModeMovementPrevious, mModeMovementPreviousName);
            mModeMovementPresetApplied = false;
        }
    } else if (!actorPreset || actorPreset->movementPreset != modeConfig.movementPreset) {
        MovementConfig movement;
        if (MovementJsonConfig::instance().loadPresetInto(modeConfig.movementPreset, movement)) {
            if (!mModeMovementPresetApplied) {
                mModeMovementPrevious = MovementJsonConfig::instance().config();
                mModeMovementPreviousName = MovementJsonConfig::instance().activePresetName();
            }
            MovementJsonConfig::instance().applyRuntimeConfig(movement, modeConfig.movementPreset);
            mModeMovementPresetApplied = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "client.movement.profile.applied", mMode,
                "applied mode movement preset for local prediction",
                packet.serverTick,
                nlohmann::json{
                    {"mode", mMode},
                    {"preset", modeConfig.movementPreset},
                    {"source_max_speed", movement.sourceMaxSpeed},
                    {"ground_speed", movement.groundSpeed},
                    {"jump_vertical_speed", movement.jumpVerticalSpeed},
                    {"sprint_enabled", movement.sprintEnabled},
                    {"sprint_speed_multiplier", movement.sprintSpeedMultiplier},
                    {"stamina_drain_per_second", movement.staminaDrainPerSecond},
                    {"stamina_recovery_per_second", movement.staminaRecoveryPerSecond}});
        }
    }
    if (mForceFirstPerson && !mFirstPersonApplied) {
        mPreviousThirdPerson = THE_CAMERA.thirdPerson;
        THE_CAMERA.thirdPerson = false;
        mFirstPersonApplied = true;
        Debug::log(Debug::Category::General,
            "[GAMEMODE OVERRIDE] Forced first person for mode=%s\n",
            mMode.c_str());
    } else if (!mForceFirstPerson && mFirstPersonApplied) {
        THE_CAMERA.thirdPerson = mPreviousThirdPerson;
        mFirstPersonApplied = false;
    }
    mPhase = packet.phase;
    mAftermathActive = packet.aftermathActive != 0;
    mAftermathStage = packet.aftermathStage;
    mAftermathTargetActorId = packet.aftermathTargetActorId;
    mAftermathMoverActorId = packet.aftermathMoverActorId;
    mAftermathMoverPos = glm::vec3(packet.aftermathMoverX,
                                   packet.aftermathMoverY,
                                   packet.aftermathMoverZ);
    {
        const uint32_t previousSerial = mAftermathSoundSerial;
        mAftermathSoundSerial = packet.aftermathSoundSerial;
        mAftermathSoundIndex = packet.aftermathSoundIndex;
        if (mAftermathActive && mAftermathStage == 2 &&
            mAftermathSoundSerial != previousSerial) {
            uint32_t count = mAftermathSoundSerial > previousSerial
                ? mAftermathSoundSerial - previousSerial : 1u;
            count = std::min<uint32_t>(count, 8u);
            for (uint32_t i = 0; i < count; ++i)
                mAftermathSoundQueue.push_back(packet.aftermathSoundIndex);
            if (mAftermathSoundSerial <= 2u || (mAftermathSoundSerial % 25u) == 0u) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Audio, StructuredLevel::Important,
                    "horror.aftermath.sound_queued", mMode,
                    "queued replicated scare sound serials", packet.serverTick,
                    nlohmann::json{{"serial", mAftermathSoundSerial},
                                   {"previous_serial", previousSerial},
                                   {"queued", count},
                                   {"queue_size", mAftermathSoundQueue.size()},
                                   {"sound_index", packet.aftermathSoundIndex}});
            }
        }
    }
    mAftermathHideHud = packet.aftermathHideHud != 0;
    mAftermathMuteAudio = packet.aftermathMuteAudio != 0;
    mAftermathBlackout = packet.aftermathBlackout != 0;
    mAftermathFreezeLocal = packet.aftermathFreezeLocal != 0;
    mAftermathFatalWindow = packet.aftermathFatalWindow != 0;
    mPhaseTimer = packet.phaseTimer;
    mMatchStartTick = packet.matchStartTick;
    if (packet.serverTick >= mServerTick) {
        mServerTick = packet.serverTick;
        mServerTickAnchorMs = receivedAtMs;
    }
    mWaveBannerVisible = packet.waveBannerVisible != 0;
    mWaveNumber = packet.waveNumber;
    mWaveNpcTarget = packet.waveNpcTarget;
    mWaveNpcSpawned = packet.waveNpcSpawned;
    mWaveLivesRemaining = packet.waveLivesRemaining;
    mWaveHighest = packet.waveHighest;
    mMatchOver = packet.matchOver != 0;

    if (packet.phase != prevPhase || packet.duelId != prevMatchId)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.mode.start", std::to_string(packet.duelId),
            "client observed authoritative mode phase", packet.serverTick,
            nlohmann::json{
                {"mode", packet.matchMode},
                {"map", std::string(packet.mapId)},
                {"phase", (int)packet.phase},
                {"previous_phase", (int)prevPhase},
                {"stage", packet.phase == DUEL_PHASE_ACTIVE ? "active" :
                          packet.phase == DUEL_PHASE_COUNTDOWN ? "countdown" :
                          packet.phase == DUEL_PHASE_GO ? "go" : "phase"},
                {"duel_id", packet.duelId},
                {"state_version", packet.stateVersion},
                {"server_tick", packet.serverTick},
                {"participant_count", packet.participantCount},
                {"wave_number", packet.waveNumber},
                {"wave_npc_target", packet.waveNpcTarget},
                {"wave_npc_spawned", packet.waveNpcSpawned},
                {"source", "client_packet"},
                {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
        if (packet.phase == DUEL_PHASE_ACTIVE) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.mode.active", std::to_string(packet.duelId),
                "client applied authoritative active mode", packet.serverTick,
                nlohmann::json{
                    {"mode", packet.matchMode},
                    {"map", std::string(packet.mapId)},
                    {"phase", (int)packet.phase},
                    {"stage", "active"},
                    {"duel_id", packet.duelId},
                    {"state_version", packet.stateVersion},
                    {"server_tick", packet.serverTick},
                    {"participant_count", packet.participantCount},
                    {"source", "client_packet"},
                    {"build_id", std::getenv("MIMITA_BUILD_ID")
                        ? std::getenv("MIMITA_BUILD_ID") : ""}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    if (packet.waveNumber != prevWaveNumber ||
        (packet.waveNpcSpawned >= packet.waveNpcTarget && prevWaveSpawned < packet.waveNpcTarget))
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "network.npcwaves.start", std::to_string(packet.duelId),
            "client observed NPC Waves state", packet.serverTick,
            nlohmann::json{
                {"mode", packet.matchMode},
                {"map", std::string(packet.mapId)},
                {"duel_id", packet.duelId},
                {"wave_number", packet.waveNumber},
                {"wave_target", packet.waveNpcTarget},
                {"wave_spawned", packet.waveNpcSpawned},
                {"wave_lives_remaining", packet.waveLivesRemaining},
                {"wave_highest", packet.waveHighest},
                {"phase", (int)packet.phase},
                {"server_tick", packet.serverTick},
                {"stage", packet.waveNpcSpawned >= packet.waveNpcTarget
                    ? "target_reached" : "begin"},
                {"source", "client_packet"},
                {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (packet.phase == DUEL_PHASE_GO)
    {
        // phaseTimer carries the remaining GO wall duration. Project it onto
        // the client's monotonic clock so an old server tick cannot hide GO.
        const uint64_t goMs = packet.phaseTimer > 0.0f
            ? (uint64_t)std::ceil(packet.phaseTimer * 1000.0f) : 1000u;
        mGoVisibleUntilMs = receivedAtMs + goMs;
        mSawGoThisMatch = true;
    }
    else if (packet.phase == DUEL_PHASE_ACTIVE)
    {
        // First round after a join: the client is busy loading and can miss the
        // short GO phase entirely. When ACTIVE starts the match without a GO
        // packet seen, hold GO! for the configured window so it always shows.
        if (!mSawGoThisMatch &&
            (prevPhase == DUEL_PHASE_COUNTDOWN || prevPhase == DUEL_PHASE_GO ||
             countdownElapsed()))
        {
            const uint64_t goMs = packet.goSeconds > 0.0f
                ? (uint64_t)std::ceil(packet.goSeconds * 1000.0f) : 1000u;
            mGoVisibleUntilMs = receivedAtMs + goMs;
        }
    }
    else
    {
        mGoVisibleUntilMs = 0;
        mSawGoThisMatch = false;
    }
    mTimeLimitSeconds = packet.timeLimitSeconds;
    mGoal = packet.goalValue;
    mRedScore = packet.redTeamKills;
    mBlueScore = packet.blueTeamKills;
    mRoundVersion = packet.roundVersion;
    mRoundNumber = packet.roundNumber;
    mRoundWins[0] = packet.roundWins[0];
    mRoundWins[1] = packet.roundWins[1];
    mWinnerTeam = packet.winnerTeam;
    mRoundEndReason = packet.roundEndReason;
    mRoundSeconds = packet.roundSeconds;
    mRoundTimerLeft = packet.roundTimerLeft;
    const bool modeOvertime = mMode == "vehicle_match" && packet.payloadOvertime != 0;
    const int localCode = static_cast<int>(packet.objectiveTeam);
    mModeOvertime = modeOvertime;
    // Vehicle Match reuses roundTimerLeft for the authoritative clock value.
    mModeRegulationSecondsLeft = modeOvertime ? 0.0f : packet.roundTimerLeft;
    mModeOvertimeSeconds = modeOvertime ? packet.roundTimerLeft : 0.0f;
    mModeAnnouncementTimer = packet.phaseTimer;
    mModeEpoch = packet.roundVersion;
    mModeLocalTeam = static_cast<int8_t>(
        mMode == "vehicle_match"
            ? (localCode == 1 ? 1 : (localCode >= 2 ? -1 : 0))
            : -1);
    mModePhaseLabel.clear();
    if (mMode == "vehicle_match") {
        switch (packet.phase) {
            case DUEL_PHASE_INTERMISSION: mModePhaseLabel = "INTERMISSION"; break;
            case DUEL_PHASE_COUNTDOWN: mModePhaseLabel = "KICKOFF"; break;
            case DUEL_PHASE_ACTIVE: mModePhaseLabel = "ACTIVE"; break;
            case DUEL_PHASE_GO: mModePhaseLabel = "GOAL_ANNOUNCEMENT"; break;
            case DUEL_PHASE_RESULTS: mModePhaseLabel = "ROUND_COMPLETE"; break;
            default: break;
        }
    }
    mModeAnnouncement = mMode == "vehicle_match"
        ? std::string(packet.ffaLeaderNames[0])
        : std::string();
    mObjective.active = packet.objectiveActive != 0;
    mObjective.kind = packet.objectiveKind;
    mObjective.state = packet.objectiveState;
    mObjective.team = packet.objectiveTeam;
    mObjective.carrierId = packet.objectiveCarrierId;
    mObjective.interactorId = packet.objectiveInteractorId;
    mObjective.interactionMode = packet.objectiveInteractionMode;
    mObjective.position = glm::vec3(packet.objectiveX, packet.objectiveY, packet.objectiveZ);
    mObjective.id = packet.objectiveId;
    mObjective.site = packet.objectiveSite;
    mObjective.progress = packet.objectiveProgress;
    mObjective.requiredTicks = packet.objectiveRequiredTicks;
    mObjective.tapTicks = packet.objectiveTapTicks;
    mObjective.timerLeft = packet.objectiveTimerLeft;
    mObjective.interactionRange = packet.objectiveInteractionRange;
    mPayload.active = packet.payloadActive != 0;
    mPayload.overtime = packet.payloadOvertime != 0;
    mPayload.advancing = packet.payloadAdvancing != 0;
    mPayload.blocked = packet.payloadBlocked != 0;
    mPayload.rollingBack = packet.payloadRollingBack != 0;
    mPayload.attackers = packet.payloadAttackers;
    mPayload.defenders = packet.payloadDefenders;
    mPayload.overtimeTicksLeft = packet.payloadOvertimeTicksLeft;
    mPayload.overtimeTicksMax = packet.payloadOvertimeTicksMax;
    mPayload.distance = packet.payloadDistance;
    mPayload.totalDistance = packet.payloadTotalDistance;
    mPayload.progress = packet.payloadProgress;
    mPayload.cartPosition = glm::vec3(packet.payloadCartX, packet.payloadCartY,
                                      packet.payloadCartZ);
    mObjective.progressKind = packet.objectiveProgressKind;

    mZtAttemptResult = packet.ztAttemptResult != 0;
    mZtFinalResult = packet.ztFinalResult != 0;
    mZtRunWon = packet.ztRunWon != 0;
    mZtAttemptsRemaining = packet.ztAttemptsRemaining;
    mZtRunElapsedTicks = packet.ztRunElapsedTicks;
    mZtBossActive = packet.ztBossActive != 0;
    mZtBossName = packet.ztBossName;
    mZtBossHp = packet.ztBossHp;
    mZtBossMaxHp = packet.ztBossMaxHp;
    mZtMostDamageName = packet.ztMostDamageName;
    mZtMostDamage = packet.ztMostDamage;
    mZtMostHealingName = packet.ztMostHealingName;
    mZtMostHealing = packet.ztMostHealing;
    mZtTopSpeedName = packet.ztTopSpeedName;
    mZtTopSpeed = packet.ztTopSpeed;
    mZtCheckpointSerial = packet.ztCheckpointSerial;
    mZtCheckpointName = packet.ztCheckpointName;
    mZtMusicSerial = packet.ztMusicSerial;
    mZtMusicTrack = packet.ztMusicTrack;
    mZtMusicPlaying = packet.ztMusicPlaying != 0;
    mZtFog = packet.ztFog != 0;
    mZtRain = packet.ztRain != 0;
    mZtTorchLighting = packet.ztTorchLighting != 0;

    int newLocalScore = 0;
    std::vector<MatchLeaderboardEntry> leaders;
    for (int i = 0; i < 3 && packet.ffaLeaderIds[i] != 0; ++i) {
        MatchLeaderboardEntry entry;
        entry.name = packet.ffaLeaderNames[i];
        entry.score = packet.ffaLeaderScores[i];
        entry.rank = i;
        entry.isLocalPlayer = packet.ffaLeaderIds[i] == MP_CONTEXT.localPlayerId;
        if (entry.isLocalPlayer)
        {
            entry.vipAppearance = AuthSystem::instance().user().vipAppearance;
            entry.vipStyleDetail = AuthSystem::instance().user().vipStyleDetail;
            newLocalScore = entry.score;
        }
        else
        {
            auto it = MP_CONTEXT.remotePlayers.find(packet.ffaLeaderIds[i]);
            if (it != MP_CONTEXT.remotePlayers.end())
            {
                entry.vipAppearance = it->second.vipAppearance();
                entry.vipStyleDetail = it->second.vipStyleDetail();
            }
        }
        leaders.push_back(entry);
    }

    MatchLeaderboard& hud = MatchLeaderboard::instance();
    hud.setMode(mMode, mGoal);
    if (mMode == "ssbm") hud.updateFFA({});
    else if (mMode != "tdm") hud.updateFFA(leaders);
    else if (mMode == "tdm") {
        bool isRed = false;
        for (uint8_t i = 0; i < packet.participantCount; ++i)
            if (packet.participantIds[i] == MP_CONTEXT.localPlayerId)
                isRed = packet.participantTeams[i] == 0;
        newLocalScore = isRed ? mRedScore : mBlueScore;
        hud.updateTDM(mRedScore, mBlueScore, isRed);
    }
    std::string winnerName;
    if (packet.winnerPlayerId != 0) {
        for (int i = 0; i < 3; ++i) {
            if (packet.ffaLeaderIds[i] == packet.winnerPlayerId) {
                winnerName = packet.ffaLeaderNames[i];
                break;
            }
        }
    }
    if (winnerName.empty() && packet.matchOver &&
        packet.phase == DUEL_PHASE_RESULTS && packet.winnerPlayerId == 0 &&
        packet.victoryType == 1 && modeConfig.timeLimitOutcome == "stalemate")
        winnerName = "STALEMATE";
    bool hasWinner = packet.winnerPlayerId != 0;
    if (mMode == "tdm" && packet.matchOver &&
        packet.phase == DUEL_PHASE_RESULTS && packet.winnerTeam >= 0 &&
        packet.winnerTeam < (int)modeConfig.teamNames.size()) {
        winnerName = modeConfig.teamNames[(size_t)packet.winnerTeam] + " WINS";
        hasWinner = true;
    }
    hud.setWinner(winnerName,
        packet.matchOver != 0 && packet.phase == DUEL_PHASE_RESULTS,
        hasWinner);
    if (newLocalScore > mLocalScore) hud.onConfirmedScoreGain();
    mLocalScore = newLocalScore;

    // ── Replicate actor identity (team / role / state) ─────────────
    // The server owns these values; the client only mirrors them for HUD and
    // diagnostics. Role is a 1-based MatchRoleRegistry index (0 = none).
    mActors.clear();
    mActors.reserve(packet.participantCount);
    for (uint8_t i = 0; i < packet.participantCount; ++i) {
        ReplicatedActorIdentity identity;
        identity.actorId = packet.participantIds[i];
        identity.team = packet.participantTeams[i];
        identity.roleIndex = packet.participantRoles[i];
        identity.state = packet.participantStates[i];
        identity.actorPresetIndex = packet.participantActorPresets[i];
        mActors.push_back(identity);
    }
    // Gameplay roles may force different authored avatars for each team even
    // when the mode-wide allow-list contains both names. Apply the server's
    // replicated local role before publishing the local avatar manifest.
    {
        const auto local = std::find_if(mActors.begin(), mActors.end(),
            [](const ReplicatedActorIdentity& actor) {
                return actor.actorId == MP_CONTEXT.localPlayerId;
            });
        if (local != mActors.end() && local->roleIndex != 0) {
            const std::string& roleId =
                MatchRoleRegistry::instance().idForIndex(local->roleIndex);
            const MatchRoleDefinition* role = roleId.empty()
                ? nullptr : MatchRoleRegistry::instance().get(roleId);
            if (role && role->avatarForced && !role->avatarName.empty() &&
                GetPlayerSettings().avatarName != role->avatarName) {
                const std::string previous = GetPlayerSettings().avatarName;
                const bool loaded = AvatarSystem::instance().loadAvatar(role->avatarName);
                const bool applied = loaded &&
                    AvatarSystem::instance().applyToPlayer(THE_PLAYER, true);
                if (applied) GetPlayerSettings().avatarName = role->avatarName;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "client.gamemode.local-role-avatar", std::to_string(local->actorId),
                    applied ? "applied avatar forced by replicated local role"
                            : "failed to apply avatar forced by replicated local role",
                    packet.serverTick,
                    {{"mode", mMode}, {"actor_id", local->actorId},
                     {"team", local->team}, {"role", role->id},
                     {"previous_avatar", previous}, {"selected_avatar", role->avatarName},
                     {"loaded", loaded}, {"applied", applied}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    {
        const auto local = std::find_if(mActors.begin(), mActors.end(),
            [](const ReplicatedActorIdentity& actor) {
                return actor.actorId == MP_CONTEXT.localPlayerId;
            });
        const bool found = local != mActors.end();
        const std::string roleId = found
            ? MatchRoleRegistry::instance().idForIndex(local->roleIndex)
            : std::string();
        const MatchRoleDefinition* role = roleId.empty()
            ? nullptr : MatchRoleRegistry::instance().get(roleId);
        const std::string presetId = role
            ? (role->actorPresetId.empty() && role->actorPreset
                ? role->id : role->actorPresetId)
            : std::string();
        const std::string fingerprint = mMode + ":" +
            std::to_string(MP_CONTEXT.localPlayerId) + ":" +
            (found ? std::to_string(local->team) : "missing") + ":" +
            (found ? std::to_string(local->roleIndex) : "missing") + ":" + presetId;
        if (fingerprint != mLastLocalIdentityFingerprint) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "client.gamemode.local-actor-identity",
                std::to_string(MP_CONTEXT.localPlayerId),
                found ? "resolved local actor identity from the match packet"
                      : "local actor is absent from the match packet identity window",
                packet.serverTick,
                nlohmann::json{{"mode", mMode},
                               {"local_player_id", MP_CONTEXT.localPlayerId},
                               {"participant_count", packet.participantCount},
                               {"found", found},
                               {"team", found ? (int)local->team : -1},
                               {"role_index", found ? (int)local->roleIndex : 0},
                               {"role", role ? role->id : std::string()},
                               {"actor_preset", presetId}},
                __FILE__, __LINE__, __FUNCTION__);
            mLastLocalIdentityFingerprint = fingerprint;
        }
    }

    if (mMode == "juggernaut") {
        const uint8_t resolvedLocalTeam = localTeam(MP_CONTEXT.localPlayerId);
        size_t teamZeroCount = 0;
        size_t teamOneCount = 0;
        for (const auto& actor : mActors) {
            if (actor.team == 0) ++teamZeroCount;
            else if (actor.team == 1) ++teamOneCount;
        }
        if (resolvedLocalTeam != mLastOutlineLocalTeam ||
            packet.participantCount != mLastOutlineParticipantCount) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "client.juggernaut.outline-identity", std::to_string(MP_CONTEXT.localPlayerId),
                "resolved local team for friendly/enemy outline colors", packet.serverTick,
                nlohmann::json{
                    {"local_player_id", MP_CONTEXT.localPlayerId},
                    {"local_team", resolvedLocalTeam == 0xFF ? -1 : (int)resolvedLocalTeam},
                    {"participant_count", packet.participantCount},
                    {"team_zero_count", teamZeroCount},
                    {"team_one_count", teamOneCount},
                    {"local_present", resolvedLocalTeam != 0xFF}});
            mLastOutlineLocalTeam = resolvedLocalTeam;
            mLastOutlineParticipantCount = packet.participantCount;
        }
    }

    // A shared mode preset is only the fallback. The replicated role owns the
    // local actor's presentation and movement in every role-based mode.
    for (const auto& actor : mActors) {
        if (actor.actorId != MP_CONTEXT.localPlayerId || actor.roleIndex == 0)
            continue;
        const std::string& roleId =
            MatchRoleRegistry::instance().idForIndex(actor.roleIndex);
        const MatchRoleDefinition* role = MatchRoleRegistry::instance().get(roleId);
        const std::string rolePresetId = role
            ? (role->actorPresetId.empty() && role->actorPreset
                ? role->id : role->actorPresetId)
            : std::string();
        const MatchRoleDefinition* rolePreset = rolePresetId.empty()
            ? nullptr : MatchRoleRegistry::instance().getActorPreset(rolePresetId);
        if (rolePreset) {
            if (mActorPresetId != rolePreset->id) {
                if (mActorPresetApplied) resetActorPreset();
                applyActorPreset(*rolePreset);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "client.gamemode.local-role-preset", std::to_string(actor.actorId),
                    "applied actor preset referenced by the replicated local role",
                    packet.serverTick,
                    nlohmann::json{{"mode", mMode}, {"team", actor.team},
                                   {"role", role->id},
                                   {"actor_preset", rolePreset->id},
                                   {"fov", rolePreset->cameraFov},
                                   {"force_fov", rolePreset->forceFov},
                                   {"movement_preset", rolePreset->movementPreset}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            actorPreset = rolePreset;
        }
        break;
    }

    // A per-actor server preset takes precedence over the mode's shared preset
    // for the local actor and follows the replicated match identity.
    for (const auto& actor : mActors) {
        if (actor.actorId != MP_CONTEXT.localPlayerId || actor.actorPresetIndex == 0)
            continue;
        const auto presets = MatchRoleRegistry::instance().actorPresets();
        const size_t index = (size_t)actor.actorPresetIndex - 1;
        if (index < presets.size() && mActorPresetId != presets[index]->id) {
            if (mActorPresetApplied) resetActorPreset();
            applyActorPreset(*presets[index]);
            actorPreset = presets[index];
        }
        break;
    }

    // Match-wide config must be applied after local role selection, because
    // applying a role rebuilds the active weapon presentation. One resolver
    // owns every mode value; feature singletons keep only their base JSON.
    GamemodeRuntimeResolver::applyClient(modeConfig);

    const auto& p = modeConfig.presentation;
    const std::string presentationFingerprint = nlohmann::json{
        {"mode", mMode},
        {"hide_healthbars", modeConfig.hideHealthbars},
        {"ragdoll_enabled", modeConfig.ragdollExplicit ? nlohmann::json(modeConfig.ragdollEnabled) : nlohmann::json(nullptr)},
        {"blood_enabled", modeConfig.bloodExplicit ? nlohmann::json(modeConfig.bloodEnabled) : nlohmann::json(nullptr)},
        {"damage_numbers", p.hasDamageNumbers ? nlohmann::json(p.damageNumbers) : nlohmann::json(nullptr)},
        {"hit_effects", p.hasHitEffects ? nlohmann::json(p.hitEffects) : nlohmann::json(nullptr)},
        {"world_impact_effects", p.hasWorldImpactEffects ? nlohmann::json(p.worldImpactEffects) : nlohmann::json(nullptr)},
        {"world_impact_decals", p.hasWorldImpactDecals ? nlohmann::json(p.worldImpactDecals) : nlohmann::json(nullptr)},
        {"world_hit_effects", p.hasWorldHitEffects ? nlohmann::json(p.worldHitEffects) : nlohmann::json(nullptr)},
        {"hit_markers", p.hasHitMarkers ? nlohmann::json(p.hitMarkers) : nlohmann::json(nullptr)},
        {"hit_sounds", p.hasHitSounds ? nlohmann::json(p.hitSounds) : nlohmann::json(nullptr)},
        {"hit_flinch", p.hasHitFlinch ? nlohmann::json(p.hitFlinch) : nlohmann::json(nullptr)},
        {"blood", p.hasBlood ? nlohmann::json(p.blood) : nlohmann::json(nullptr)},
        {"blood_client_feedback", p.hasBloodClientFeedback ? nlohmann::json(p.bloodClientFeedback) : nlohmann::json(nullptr)},
        {"aim_mode", modeConfig.aim.hasMode ? nlohmann::json(modeConfig.aim.mode) : nlohmann::json(nullptr)},
        {"aim_origin", modeConfig.aim.hasOrigin ? nlohmann::json(modeConfig.aim.origin) : nlohmann::json(nullptr)},
        {"aim_body_mode", modeConfig.aim.hasBodyMode ? nlohmann::json(modeConfig.aim.bodyMode) : nlohmann::json(nullptr)},
        {"aim_body_enabled", modeConfig.aim.hasBodyEnabled ? nlohmann::json(modeConfig.aim.bodyEnabled) : nlohmann::json(nullptr)},
        {"effective_aim_mode", GameplayConfig::instance().aimModeName()},
        {"effective_aim_origin", GameplayConfig::instance().aimOriginName()},
        {"effective_aim_body_mode", AimBodyConfig::instance().mode()},
        {"effective_aim_body_enabled", AimBodyConfig::instance().enabled()},
        {"effective_blood_client_feedback", ImpactDecalsConfig::instance().data().blood.clientFeedback.enabled},
        {"blood_scale", p.bloodScale},
        {"blood_lifetime_scale", p.bloodLifetimeScale},
        {"world_impact_decal_scale", p.worldImpactDecalScale},
        {"world_impact_decal_lifetime_scale", p.worldImpactDecalLifetimeScale},
        {"world_impact_decal_alpha_scale", p.worldImpactDecalAlphaScale},
        {"world_hit_effect_scale", p.worldHitEffectScale},
        {"world_hit_effect_lifetime_scale", p.worldHitEffectLifetimeScale},
        {"killfeed", p.hasKillfeed ? nlohmann::json(p.killfeed) : nlohmann::json(nullptr)},
        {"ragdolls", p.hasRagdolls ? nlohmann::json(p.ragdolls) : nlohmann::json(nullptr)},
        {"enemy_healthbars", p.hasEnemyHealthbars ? nlohmann::json(p.enemyHealthbars) : nlohmann::json(nullptr)},
        {"friendly_healthbars", p.hasFriendlyHealthbars ? nlohmann::json(p.friendlyHealthbars) : nlohmann::json(nullptr)},
        {"player_outlines", p.hasPlayerOutlines ? nlohmann::json(p.playerOutlines) : nlohmann::json(nullptr)},
        {"friendly_outlines", p.hasFriendlyOutlines ? nlohmann::json(p.friendlyOutlines) : nlohmann::json(nullptr)},
        {"player_wireframes", p.hasPlayerWireframes ? nlohmann::json(p.playerWireframes) : nlohmann::json(nullptr)},
        {"friendly_wireframes", p.hasFriendlyWireframes ? nlohmann::json(p.friendlyWireframes) : nlohmann::json(nullptr)},
        {"enemy_outline_alpha", p.hasEnemyOutlineAlpha ? nlohmann::json(p.enemyOutlineAlpha) : nlohmann::json(nullptr)},
        {"enemy_trail_enabled", p.hasEnemyTrail ? nlohmann::json(p.enemyTrail.enabled) : nlohmann::json(nullptr)},
        {"enemy_trail_width", p.hasEnemyTrail ? nlohmann::json(p.enemyTrail.width) : nlohmann::json(nullptr)},
        {"enemy_trail_alpha", p.hasEnemyTrail ? nlohmann::json(p.enemyTrail.alpha) : nlohmann::json(nullptr)},
        {"teammate_trail_enabled", p.hasTeammateTrail ? nlohmann::json(p.teammateTrail.enabled) : nlohmann::json(nullptr)},
        {"friendly_outline_color", p.hasTeamOutlineColors ? nlohmann::json::array({p.friendlyOutlineColor.x, p.friendlyOutlineColor.y, p.friendlyOutlineColor.z}) : nlohmann::json(nullptr)},
        {"enemy_outline_color", p.hasTeamOutlineColors ? nlohmann::json::array({p.enemyOutlineColor.x, p.enemyOutlineColor.y, p.enemyOutlineColor.z}) : nlohmann::json(nullptr)},
        {"friendly_wireframe_color", p.hasTeamWireframeColors ? nlohmann::json::array({p.friendlyWireframeColor.x, p.friendlyWireframeColor.y, p.friendlyWireframeColor.z}) : nlohmann::json(nullptr)},
        {"enemy_wireframe_color", p.hasTeamWireframeColors ? nlohmann::json::array({p.enemyWireframeColor.x, p.enemyWireframeColor.y, p.enemyWireframeColor.z}) : nlohmann::json(nullptr)}
    }.dump();
    if (presentationFingerprint != mPresentationFingerprint) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "client.gamemode.presentation.applied", mMode,
            "mode_profile_resolved", packet.serverTick,
            nlohmann::json::parse(presentationFingerprint), __FILE__, __LINE__, __FUNCTION__);
        mPresentationFingerprint = presentationFingerprint;
    }

    // The shared mode packet carries the arcade presentation preset for every
    // client. In Juggernaut mode, the resolved local team preset owns the
    // camera policy, so Fighters can undo the Juggernaut first-person policy.
    if (actorPreset) {
        mForceFirstPerson = actorPreset->forceFirstPerson;
    } else {
        mForceFirstPerson = modeConfig.forceFirstPerson || packet.forceFirstPerson != 0 ||
            (actorPreset && actorPreset->forceFirstPerson);
    }

    // ── Apply gamemode visual overrides ────────────────────────────
    float newFov = packet.cameraFov;
    if (actorPreset && actorPreset->forceFov)
        newFov = actorPreset->cameraFov;
    const uint8_t newRagdoll = packet.ragdollEnabled;
    const uint8_t newBlood = packet.bloodEnabled;

    // Only act if overrides changed or first apply
    if (newFov != mCameraFov || newRagdoll != mRagdollEnabled || newBlood != mBloodEnabled || !mOverridesApplied)
    {
        // Save backups before first override
        if (!mOverridesApplied && (newFov > 0.0f || newRagdoll != 0 || newBlood != 0)) {
            SettingsBackup::instance().saveBackups();
            mOverridesApplied = true;
        }

        // Apply camera FOV override
        if (newFov > 0.0f) {
            auto& camCfg = CamConfig::instance();
            auto& data = const_cast<CameraConfigData&>(camCfg.data());
            if (!mModeCameraFovCaptured) {
                mModePreviousCameraFov = data.fov;
                mModeCameraFovCaptured = true;
            }
            if (data.fov != newFov) {
                data.fov = newFov;
                Debug::log(Debug::Category::General,
                    "[GAMEMODE OVERRIDE] Camera FOV set to %.0f\n", newFov);
            }
        }

        // Apply ragdoll override
        if (newRagdoll != 0) {
            bool desiredEnabled = (newRagdoll == 2);
            RagdollDeathConfig::instance().setRuntimeEnabled(desiredEnabled);
            Debug::log(Debug::Category::General,
                "[GAMEMODE OVERRIDE] Ragdoll death runtime value=%s\n",
                desiredEnabled ? "enabled" : "disabled");
        } else {
            RagdollDeathConfig::instance().clearRuntimeOverride();
        }

        // Apply blood override
        if (newBlood != 0) {
            bool desiredEnabled = (newBlood == 2);
            ImpactDecalsConfig::instance().setRuntimeBloodEnabled(desiredEnabled);
            Debug::log(Debug::Category::General,
                "[GAMEMODE OVERRIDE] Blood visuals runtime value=%s\n",
                desiredEnabled ? "enabled" : "disabled");
        } else {
            ImpactDecalsConfig::instance().clearRuntimeBloodOverride();
        }

        mCameraFov = newFov;
        mRagdollEnabled = newRagdoll;
        mBloodEnabled = newBlood;
    }

    // Focused countdown diagnostics: which phase/number the client believes it
    // should show, and the incoming vs last-applied authoritative tick, so
    // reordering or a stalled countdown is visible in the Network/Duel log.
    if (mMode == "ffa" || mMode == "tdm") {
        const float countdownLeft = countdownSecondsLeft();
        // Networking category is enabled in config/debuglogger.json, so this
        // is written to the network log for countdown/GO diagnosis.
        Debug::log(Debug::Category::Networking,
            "[CountdownSync] mode=%s duelId=%u stateVersion=%u phase=%u "
            "authoritativeTick=%u syncedTick=%u matchStartTick=%u "
            "countdownLeft=%.3f number=%d countdownElapsed=%d goVisible=%d\n",
            mMode.c_str(), packet.duelId, packet.stateVersion, (unsigned)mPhase,
            packet.serverTick, mServerTick, mMatchStartTick, countdownLeft,
            countdownElapsed() ? 0 : std::max(1, (int)std::ceil(countdownLeft)),
            (int)countdownElapsed(),
            (int)(packet.phase == DUEL_PHASE_GO));
    }
}

float CommunityMatchClient::countdownSecondsLeft() const
{
    if (mCountdownDeadlineMs == 0)
        return mCountdownSecondsLeftSnapshot;
    const uint64_t now = clientSteadyNowMs();
    return mCountdownDeadlineMs > now
        ? (float)(mCountdownDeadlineMs - now) / 1000.0f
        : 0.0f;
}

bool CommunityMatchClient::countdownElapsed() const
{
    return mCountdownDeadlineMs != 0 && clientSteadyNowMs() >= mCountdownDeadlineMs;
}

uint32_t CommunityMatchClient::serverTick() const
{
    // Extrapolate the last authoritative server tick at the fixed 60 Hz
    // simulation rate for tick-based match values. The countdown uses its own
    // wall-clock deadline so server stalls cannot lengthen it.
    if (mServerTickAnchorMs == 0)
        return mServerTick;
    const uint64_t now = clientSteadyNowMs();
    const uint64_t elapsed = now >= mServerTickAnchorMs ? now - mServerTickAnchorMs : 0;
    return mServerTick + (uint32_t)(elapsed * 60ull / 1000ull);
}

bool CommunityMatchClient::goVisible() const
{
    const uint64_t now = clientSteadyNowMs();
    if (mPhase == DUEL_PHASE_GO && mGoVisibleUntilMs == 0)
        return true;
    return mGoVisibleUntilMs != 0 && now < mGoVisibleUntilMs;
}

void CommunityMatchClient::onBombTagState(const BombTagStatePacket& packet)
{
    if (packet.duelId < mMatchId ||
        (packet.duelId == mMatchId && packet.stateVersion < mStateVersion)) return;

    mMatchId = packet.duelId;
    mStateVersion = packet.stateVersion;
    mPhase = packet.phase;
    mBombOwnerType = packet.bombOwnerType;
    mBombOwnerPlayerId = packet.bombOwnerPlayerId;
    mBombOwnerNpcIndex = packet.bombOwnerNpcIndex;
    mBombTimerTicks = packet.timerTicksRemaining;
    mBombInactiveTicks = packet.inactiveTicksRemaining;
    if (packet.serverTick >= mServerTick) {
        mServerTick = packet.serverTick;
        mServerTickAnchorMs = clientSteadyNowMs();
    }
    mBombPos = glm::vec3(packet.bombPosX, packet.bombPosY, packet.bombPosZ);

    // Set mode to bombtag if we receive bomb tag state
    if (mMode != "bomb_tag") {
        mMode = "bomb_tag";
        MatchLeaderboard& hud = MatchLeaderboard::instance();
        hud.setMode(mMode, 0);
    }
}

void CommunityMatchClient::onDisasterState(const DisasterStatePacket& packet)
{
    // Same stale-packet guard as the main state: the disaster packet shares the
    // match stateVersion, so an equal version is current and accepted.
    if (packet.duelId < mMatchId ||
        (packet.duelId == mMatchId && packet.stateVersion < mStateVersion)) return;

    mMatchId = packet.duelId;
    mStateVersion = packet.stateVersion;
    mDisasterConfigured = true;
    mDisasterActive = packet.active != 0;
    mDisasterId = packet.disasterId;
    mDisasterName = packet.name;
    mDisasterDescription = packet.description;
    mDisasterSeed = packet.seed;
    mDisasterStartTick = packet.startTick;
    mDisasterDurationTicks = packet.durationTicks;
    mDisasterWinner = packet.winnerActor;
    mDisasterResolveSource = packet.resolveSource;
}

}
