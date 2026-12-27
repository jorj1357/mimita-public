#include "combat/player-weapon-runtime.h"
#include "gui/hud/chat-bubble.h"
#include "engine/engine-tick-replay.h"
#include "engine/engine.h"
#include "engine/fixed-tick-clock.h"
#include "game/job-bridge-module.h"
#include "entities/player-avatar-animations.h"
#include "terminal/terminal-state.h"
#include "mapeditor/map-editor.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/pause-menu.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
#include <filesystem>
#include <algorithm>
#include <GLFW/glfw3.h>
#include "world/world.h"
#include "npc/npc.h"
#include "npc/npc-combat.h"
#include "camera.h"
#include "input/input-frame.h"
#include "input/input-poll.h"
#include "input/input-commands.h"
#include "sim/sim-context.h"
#include "combat/weapon-system.h"
#include "combat/death-system.h"
#include "debug/debug-visuals.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "network/multiplayer-context.h"
#include "devtools/terminal.h"
#include "devtools/dev-overlay.h"
#include "devtools/npc-spawn-commands.h"
#include "devtools/scenario-player.h"
#include "devtools/scenario-recorder.h"
#include "input/scenario-input.h"
#include "replay/replay.h"
#include "replay/replay-capture.h"
#include "replay/replay-editor.h"
#include "render/dynamic-light.h"
#include "vehicles/vehicle-system.h"
#include "gamemode/arena-ball.h"
#include "physics/physical-entity.h"
#include "pobjects/persistent-physics.h"
#include "combat/melee-client.h"
#include "network/community-match-client.h"
#include "gui/hud/match-timer.h"
#include "replay/replay-export.h"
#include "npc/npc-avatar.h"
#include "replay/replay-factory.h"
#include "gui/gui-layout.h"
#include "render/lighting-config.h"
#include "shadow/shadow-config.h"
#include "void-death/void-death.h"
#include "audio/hitmarker-audio.h"
#include "killfeed/killfeed.h"
#include "config/killfeed-config.h"
#include "video/outro.h"
#include "game/duel.h"
#include "game/gamemode-manager.h"
#include "config/player-settings.h"
#include "npc/npc-state-machine.h"
#include "procedural/infinite-world-runtime.h"
#include "config.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"
#include "ragdoll/ragdoll-mode.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;

constexpr double SIM_DT = FixedTickClock::TICK_DT;

// Maximum fixed simulation ticks that may be caught up in a single rendered
// frame after a stall. Bounding this prevents a long presentation stall
// (e.g. ~1 s under Wine) from queuing dozens of full simulation ticks and
// freezing the game for seconds. Tunable at runtime with `sim.catchup`.
int gSimMaxCatchupTicks = 6;

void engineTickReplay(Engine& engine, float dt)
{
    Player& player = THE_PLAYER;
    Camera& camera = THE_CAMERA;
    World& world = THE_WORLD;
    NpcSystem& npcSystem = THE_NPC_SYSTEM;
    WeaponSystem& weapons = THE_WEAPONS;
    bool& worldLoaded = WORLD_LOADED;
    GameState& gameState = GAME_STATE;
    bool& editorMode = EDITOR_MODE;
    std::string& activeGameMode = ACTIVE_GAME_MODE;
    std::string& activeMapPath = ACTIVE_MAP_PATH;
    int& selectedEditorObject = SELECTED_EDITOR_OBJ;
    bool& freecamEnabled = FREECAM_ENABLED;
    glm::vec3& deathPosition = DEATH_POSITION;
    auto& replayActorModels = REPLAY_ACTOR_MODELS;
    auto& replayWeaponModels = REPLAY_WEAPON_MODELS;
    auto& mpContext = MP_CONTEXT;
    auto& G_COMMAND_BINDS = CMD_BINDS;
    auto& gReplayChatStates = REPLAY_CHAT_STATES;
    auto& gReplayRecorder = REPLAY_RECORDER;
    auto& gReplayPlayer = REPLAY_PLAYER;
    auto& gReplayFactory = REPLAY_FACTORY;
    auto& gReplayBrowser = REPLAY_BROWSER;
    auto& gReplayTimeline = REPLAY_TIMELINE;
    auto& replayPerf = Perf::state().replayPerf;

    ScenarioRecorder::instance().poll();

    // The replay system is idle when capture is disabled and no clip is
    // playing/exporting. The acceptance scene disables capture, so this skips
    // the whole replay tick instead of paying its update cost. Normal play
    // keeps gReplayCaptureEnabled true and does not take this path.
    // rule: R-PERF-CLIENT-240-01
    const bool replaySystemActive =
        gReplayCaptureEnabled || gReplayPlayer.isPlaying() ||
        gReplayEditor.isLoaded() ||
        getReplayExportJob().state != ReplayExportJob::Idle;
    // rule: R-MOVE-SIM-REPLAY-01
    // The fixed gameplay tick below must run even with replay capture off.

    struct ReplayTestState {
        bool active = false;
        uint32_t tick = 0;
        uint32_t npcId = 0;
    };

    static SimContext simContext;
    static bool simContextInitialized = false;
    if (!simContextInitialized) {
        simContext.player = &player;
        simContext.world = &world;
        simContext.npcSystem = &npcSystem;
        simContext.randomSeed = 0.0f;
        simContextInitialized = true;
    }

    static FixedTickClock simClock;
    static ReplayTestState replayTest;

    // Final kill clip creation (immediately, no 5-second wait)
    if (gDuelManager.phase() == DuelPhase::MatchEnd &&
        gDuelManager.matchEndTick > 0 &&
        gReplayRecorder.isRecording() &&
        !gDuelManager.isReplayReady())
    {
        // Ensure the recorder has the correct map path for the clip.
        // beginRecording() zeroes mWorld, so we re-populate it here.
        {
            ReplayWorldMetadata rw;
            rw.mapPath = ACTIVE_MAP_PATH;
            REPLAY_RECORDER.setWorldMetadata(rw);
        }

        uint32_t killTick = gDuelManager.matchEndTick;
        uint32_t nowTick = gReplayRecorder.currentTick();
        uint32_t start = killTick > 480 ? killTick - 480 : 0;
        uint32_t end = killTick + 5u * ReplayRingBuffer::TickRate;
        if (end > nowTick) end = nowTick;
        Debug::log(Debug::Category::Duel, "[DUEL] creating final kill clip start=%u end=%u (kill=%u)", start, end, killTick);
        ReplayClip clip = gReplayRecorder.makeClip(start, end, killTick, "", "");
        bool clipCreated = false;
        if (clip.sceneFrames.empty()) {
            Debug::log(Debug::Category::Replay, "[REPLAY] final kill marker missing, using last 10 seconds");
            start = nowTick > 600 ? nowTick - 600 : 0;
            end = nowTick;
            clip = gReplayRecorder.makeClip(start, end, 0, "", "");
        } else {
            Debug::log(Debug::Category::Replay, "[REPLAY] using final kill marker at tick %u", killTick);
        }
        if (!clip.sceneFrames.empty()) {
            Debug::log(Debug::Category::Replay, "[REPLAY] clip has %zu sceneFrames, %zu frames", clip.sceneFrames.size(), clip.frames.size());
            std::string savePath = generateReplayClipPath();
            ReplayClip saveCopy = clip;
            if (gReplayFactory.enqueueClipSave(std::move(saveCopy), savePath)) {
                gDuelManager.finalKillReplayPath = savePath;
                gDuelManager.finalKillSavedOnce = true;
                Debug::log(Debug::Category::Replay, "[REPLAY] final kill save queued: %s frames=%zu", savePath.c_str(), clip.sceneFrames.size());
            } else {
                Debug::warn(Debug::Category::Replay, "[REPLAY] final kill save queue rejected: %s", savePath.c_str());
            }
            if (gReplayPlayer.loadClip(std::move(clip))) {
                gDuelManager.setReplayReady();
                Debug::log(Debug::Category::Replay, "[REPLAY] replayReady=1 clip loaded OK totalTicks=%u currentTick=%u",
                           gReplayPlayer.totalTicks(), gReplayPlayer.currentTick());
                clipCreated = true;
            } else {
                Debug::log(Debug::Category::Replay, "[REPLAY] loadClip FAILED");
            }
        } else {
            Debug::log(Debug::Category::Replay, "[REPLAY] clip.sceneFrames EMPTY after makeClip - NO REPLAY DATA");
        }
        if (clipCreated)
            gDuelManager.matchEndTick = 0;
        else
            DevOverlay::instance().showNotification("Replay unavailable", 5.0f);
    }

    DebugVis::beginCollisionFrame();
    // During export capture, skip the normal update and let the seek block below
    // handle frame advancement + effect collection, otherwise effects collect twice.
    if (replaySystemActive &&
        getReplayExportJob().state != ReplayExportJob::Capturing) {
        gReplayPlayer.update(dt);
        gReplayEditor.update(dt);
    }

    // Replay export mode: seek and rebuild interpolated frame for capture
    {
        const ReplayExportJob& job = getReplayExportJob();
        if (job.state == ReplayExportJob::Capturing) {
            if (job.mfWriter && !mfReplayQueueHasRoom(job.mfWriter)) {
                // Encoder inbox full: skip the seek entirely so the same tick is
                // never re-rendered while waiting. The export resumes when the
                // encoder drains a frame.
                if (gReplayExportVerbose)
                    Debug::log(Debug::Category::Replay,
                        "[EXPORT WAIT] encoder busy, skipping seek (tick=%u)\n",
                        (uint32_t)job.exportTick);
            } else {
            replayExportTimingFrameBegin();
            uint32_t seekTick = (uint32_t)job.exportTick;
            uint32_t beforeTick = gReplayPlayer.currentTick();
            if (seekTick < gReplayPlayer.totalTicks()) {
                const double tSeek0 = replayExportNowSec();
                if (gReplayExportVerbose)
                    Debug::log(Debug::Category::Replay, "[EXPORTTRACE] seek tick %u / total %u", seekTick, gReplayPlayer.totalTicks());
                // Export may redraw the same historical tick while the encoder
                // drains. Preserve delivered event IDs across those redraws.
                gReplayPlayer.seekToTick(seekTick, false);
                gExportFrameTimings.seekMs += (replayExportNowSec() - tSeek0) * 1000.0;
                const double tUpd0 = replayExportNowSec();
                gReplayPlayer.update(0.0f);
                gExportFrameTimings.updateMs += (replayExportNowSec() - tUpd0) * 1000.0;
                uint32_t afterTick = gReplayPlayer.currentTick();
                if (gReplayExportVerbose)
                    Debug::log(Debug::Category::Replay, "[EXPORT DEBUG] REPLAY_PLAYER.update: beforeTick=%u afterTick=%u (seekTick=%u)",
                               beforeTick, afterTick, seekTick);
            } else if (gReplayExportVerbose) {
                Debug::log(Debug::Category::Replay, "[EXPORTTRACE] seek tick %u >= total %u (skip)", seekTick, gReplayPlayer.totalTicks());
            }
            }
        }
    }

    const bool replayPlaybackActive = gReplayPlayer.isPlaying();
    bool replayRenderActive = replayPlaybackActive ||
        (getReplayExportJob().state == ReplayExportJob::Capturing && gReplayPlayer.totalTicks() > 0);
    if (getReplayExportJob().state == ReplayExportJob::Capturing) {
        if (!replayRenderActive) {
            Debug::log(Debug::Category::Replay, "[EXPORTTRACE] FORCE replayRenderActive=1 during export (was 0)");
        }
        replayRenderActive = true;
    }
    // Restore the user's capture setting after playback, including when it
    // was already disabled before playback began.
    static bool wasReplayPlaying = false;
    static bool captureBeforePlayback = true;
    if (replayPlaybackActive && !wasReplayPlaying) {
        captureBeforePlayback = gReplayCaptureEnabled;
        setReplayCaptureEnabled(false);
    } else if (!replayPlaybackActive && wasReplayPlaying) {
        setReplayCaptureEnabled(captureBeforePlayback);
    }
    wasReplayPlaying = replayPlaybackActive;

    // Freecam is a camera-only state: the fixed-tick body simulation below is
    // skipped while it is active, so the authoritative server body keeps moving
    // under damage knockback while the local transform stays frozen at the
    // entry position. On exit, install the latest authoritative transform before
    // simulation resumes so the client does not resume from (and re-report) the
    // stale entry position. mpApplyAuthoritativeTransform also clears the
    // accumulated external impulse, which bounds the damage backlog to one
    // reconcile instead of replaying every buffered hit at once.
    if (!replayPlaybackActive)
    {
        const bool freecamActiveNow = freecamEnabled;
        const bool networked =
            mpContext.active && mpContext.connected &&
            mpContext.hasLocalServerPosition;
        if (networked)
        {
            static bool sFreecamWasActive = false;
            const bool freecamJustExited = sFreecamWasActive && !freecamActiveNow;
            const bool freecamJustEntered = !sFreecamWasActive && freecamActiveNow;
            if (freecamJustEntered)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "freecam.enter", "local_player",
                    "freecam entered; fixed-tick body simulation is now skipped",
                    mpContext.latestLocalSnapshotTick,
                    {{"actor_id", mpContext.localPlayerId},
                     {"local_position", {player.pos.x, player.pos.y, player.pos.z}},
                     {"camera_position", {camera.pos.x, camera.pos.y, camera.pos.z}},
                     {"pending_victim_health",
                      static_cast<uint32_t>(mpContext.pendingVictimHealth.size())},
                     {"pending_knockbacks",
                      static_cast<uint32_t>(mpContext.pendingKnockbacks.size())},
                     {"external_impulse", {player.externalImpulse.x,
                                           player.externalImpulse.y,
                                           player.externalImpulse.z}},
                     {"server_tick", mpContext.latestServerTick},
                     {"server_epoch", (uint32_t)mpContext.localServerEpoch}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            if (freecamJustExited &&
                !mpContext.pendingAuthoritativeSpawn.has_value())
            {
                const glm::vec3 frozenPosition = player.pos;
                const glm::vec3 frozenImpulse = player.externalImpulse;
                MimitaNet::mpApplyAuthoritativeTransform(mpContext, player);
                mpContext.lastAppliedEpoch = mpContext.localServerEpoch;
                mpContext.localPlayerReconciled = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "freecam.exit.reconciled", "local_player",
                    "freecam exit installed the latest authoritative transform",
                    mpContext.latestLocalSnapshotTick,
                    {{"actor_id", mpContext.localPlayerId},
                     {"frozen_position", {frozenPosition.x, frozenPosition.y,
                                          frozenPosition.z}},
                     {"authoritative_position", {player.pos.x, player.pos.y,
                                                 player.pos.z}},
                     {"position_error_m", glm::length(player.pos - frozenPosition)},
                     {"pending_victim_health",
                      static_cast<uint32_t>(mpContext.pendingVictimHealth.size())},
                     {"pending_knockbacks",
                      static_cast<uint32_t>(mpContext.pendingKnockbacks.size())},
                     {"discarded_external_impulse", {frozenImpulse.x,
                                                     frozenImpulse.y,
                                                     frozenImpulse.z}},
                     {"server_tick", mpContext.latestServerTick},
                     {"server_epoch", (uint32_t)mpContext.localServerEpoch}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            sFreecamWasActive = freecamActiveNow;
        }
    }

    // Fixed-tick simulation accumulator.
    // Cap the accumulated backlog so a stall can never queue more than
    // gSimMaxCatchupTicks of simulation time; excess real time is dropped so
    // the game snaps back to live rather than spiraling through catch-up.
    simClock.advance((double)dt, gSimMaxCatchupTicks);

    { Perf::ScopedTimer _t("Simulation");
    int simTicksRun = 0;
    ModuleHost::instance().beginFixedTick();
    while (simClock.due() && simTicksRun < gSimMaxCatchupTicks) {
        InputFrame tickFrame;
        const bool scenarioPlaybackActive = ScenarioPlayer::instance().active();

        if (scenarioPlaybackActive) {
            freecamEnabled = false;
            tickFrame = ScenarioPlayer::instance().currentFrame();
            // Set the recorded aim before local simulation so dash direction,
            // movement response, and weapon collision use the same camera the
            // recording used. Combat re-applies it after the camera tick.
            camera.yaw = tickFrame.lookYaw;
            camera.pitch = tickFrame.lookPitch;
            if (glm::length(tickFrame.camForward) > 0.001f)
            {
                camera.front = glm::normalize(tickFrame.camForward);
                camera.right = glm::normalize(
                    glm::cross(camera.front, glm::vec3(0.0f, 0.0f, 1.0f)));
                camera.up = glm::normalize(
                    glm::cross(camera.right, camera.front));
            }
            if (tickFrame.reloadPressed)
                Terminal::instance().execute("reload");
        } else if (!replayPlaybackActive) {
            InputCommandSystem::instance().setKeyboardEnabled(
                !Terminal::instance().isOpen() && !isChatOpen() &&
                !PauseMenu::isOpen());
            tickFrame = buildInputFrame(engine.window(), camera);

            if (gDuelManager.phase() == DuelPhase::Countdown ||
                gDuelManager.phase() == DuelPhase::MatchEnd ||
                gGamemodeManager.isCountdownActive() ||
                gGamemodeManager.isMatchEnd())
            {
                tickFrame.moveX = 0.0f;
                tickFrame.moveY = 0.0f;
                tickFrame.jump = false;
                tickFrame.jumpPressed = false;
                tickFrame.dashPressed = false;
                tickFrame.freezeHeld = false;
                tickFrame.reloadPressed = false;
            }
            if (tickFrame.reloadPressed) {
                if (DebugConfig::DEBUG_INPUT)
                    Debug::log(Debug::Category::General, "[INPUT] key -> action=reload -> command=reload\n");
                Terminal::instance().execute("reload");
            }

            if (replayTest.active) {
                tickFrame = {};
                if (replayTest.tick < 45) {
                    tickFrame.moveY = 1.0f;
                    tickFrame.movementPressed = true;
                }
                if (replayTest.tick >= 20 &&
                    replayTest.tick < 24) {
                    tickFrame.jump = true;
                    tickFrame.jumpPressed =
                        replayTest.tick == 20;
                }
                if (replayTest.tick == 55) {
                    tickFrame.moveY = 1.0f;
                    tickFrame.movementPressed = true;
                    tickFrame.dashPressed = true;
                }

                if (replayTest.tick == 90) {
                    weapons.equip(player, 1);
                    Terminal::instance().execute("shoot");
                } else if (replayTest.tick == 150) {
                    weapons.equip(player, 3);
                    Terminal::instance().execute("shoot");
                } else if (replayTest.tick == 180) {
                    tickFrame.reloadPressed = true;
                    Terminal::instance().execute("reload");
                } else if (replayTest.tick == 220) {
                    for (Npc& npc : npcSystem.all()) {
                        if (npc.id != replayTest.npcId ||
                            npc.body.dead)
                            continue;
                        DeathSystem::instance().kill(
                            npc.body,
                            "npc_" + std::to_string(npc.id),
                            "npc",
                            player.username,
                            camera.front,
                            24.0f);
                        break;
                    }
                }
            }
        }

        // During export, recording must proceed even though replayPlaybackActive
        // is true (beginPlayback was called). Without this, scene frames are empty
        // because the recording block is skipped, producing clips with tick=0,
        // camera=(0,0,0), and no actors.
        const bool recordingReplayTick =
            (gReplayCaptureEnabled || isReplayExportActive()) &&
            gReplayRecorder.isRecording() && (!replayPlaybackActive || isReplayExportActive());
        uint32_t replayTick = 0;
        if (recordingReplayTick) {
            replayTick = gReplayRecorder.currentTick();
            { MIMITA_PERF_SCOPE("Replay::RecordFrame::Input");
              gReplayRecorder.recordFrame(tickFrame);
            }
            // Log first few recording frames to verify data is populated
            if (replayTick < 3) {
                Debug::warn(Debug::Category::Replay,
                    "[RECORD] tick=%u cameraPos=(%.2f %.2f %.2f) cameraRot=(%.2f %.2f %.2f) fov=%.1f gameState=%d\n",
                    replayTick, camera.pos.x, camera.pos.y, camera.pos.z,
                    camera.pitch, 0.0f, player.yaw, (int)gameState);
            }
        } else if (replayPlaybackActive && !isReplayExportActive()) {
            // Only log the "not recording" state during live replay, not during export
            // (export has its own recording path)
        } else if (!gReplayRecorder.isRecording() && !replayPlaybackActive) {
            // During export subprocess, check why recording is off
            static int sNotRecordingLogCount = 0;
            if (sNotRecordingLogCount < 5) {
                Debug::warn(Debug::Category::Replay,
                    "[RECORD] NOT RECORDING: isRecording=%d replayPlaybackActive=%d isExportActive=%d gameState=%d\n",
                    (int)gReplayRecorder.isRecording(), (int)replayPlaybackActive,
                    (int)isReplayExportActive(), (int)gameState);
                sNotRecordingLogCount++;
            }
        }

        // Run simulation for this tick. The map editor can keep its detached
        // camera while optionally unfreezing the world for live observation.
        const bool editorUnfrozen = MapEditor::instance().active() &&
                                    !MapEditor::instance().freezeWorld();
        if ((!freecamEnabled || editorUnfrozen) && !replayPlaybackActive) {
            bool moveStarted = false;
            bool moveEnded = false;
            float scheduledSide = 0.0f;
            float scheduledForward = 0.0f;
            const bool hasScheduledMove = peekScheduledTerminalMove(
                scheduledSide, scheduledForward);
            const bool scheduledMoveTick =
                advanceScheduledTerminalMoveFixedTick(&moveStarted, &moveEnded);
            const glm::vec3 positionBeforeTick = player.pos;
            if (!scenarioPlaybackActive)
                ScenarioRecorder::instance().captureTick(
                    tickFrame, player, camera, npcSystem, mpContext, weapons,
                    world);
            // Stream and compose chunk collision before actor movement so a
            // loaded/render chunk always has collision in the same fixed tick.
            InfiniteWorldRuntime::instance().tick(player, world);
            simulateTick(simContext, tickFrame);
            if (scheduledMoveTick && (moveStarted || moveEnded)) {
                const std::string& requestId = scheduledTerminalMoveRequestId();
                const glm::vec3& moveDirection = player.pos - positionBeforeTick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "agent.move.applied",
                    requestId.empty() ? "agent-move" : requestId,
                    moveEnded ? "scheduled move reached fixed-tick duration"
                              : "scheduled move applied on first fixed tick",
                    static_cast<uint32_t>(player.movementSimulationTick),
                    {{"request_id", requestId}, {"command", "agent.move"},
                     {"phase", moveEnded ? "end" : "start"},
                     {"move_x", hasScheduledMove ? scheduledSide : 0.0f},
                     {"move_y", hasScheduledMove ? scheduledForward : 0.0f},
                     {"world_move_x", tickFrame.moveX},
                     {"world_move_y", tickFrame.moveY},
                     {"duration_ticks", scheduledTerminalMoveTotalTicks()},
                     {"applied_ticks", moveEnded ? scheduledTerminalMoveTotalTicks() : 1},
                     {"movement_simulation_tick", player.movementSimulationTick},
                     {"server_tick", mpContext.active ? mpContext.latestServerTick : 0},
                     {"player_position_before_tick", {positionBeforeTick.x, positionBeforeTick.y, positionBeforeTick.z}},
                     {"player_position", {player.pos.x, player.pos.y, player.pos.z}},
                     {"tick_displacement", {moveDirection.x, moveDirection.y, moveDirection.z}},
                     {"player_velocity", {player.vel.x, player.vel.y, player.vel.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }

            if (scenarioPlaybackActive)
                ScenarioPlayer::instance().advance(player, camera);
        } else if (freecamEnabled && !replayPlaybackActive && worldLoaded)
            // Spectator freecam skips normal gameplay simulation, but corpse
            // ragdolls must keep their own fixed-tick physics and heartbeat.
            RagdollModeSystem::instance().updateCorpses(
                static_cast<float>(SIM_DT), world, true);

        // Capture death position for camera orbit
        if (player.dead && glm::length(deathPosition) < 0.1f)
            deathPosition = player.pos;
        if (!player.dead)
            deathPosition = glm::vec3(0.0f);

        if (recordingReplayTick) {
            static const std::string kDefaultModelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";

            ReplaySceneFrame& sceneFrame = gReplayRecorder.getWritableFrame();
            sceneFrame.tick = (int)replayTick;
            sceneFrame.time = (float)sceneFrame.tick / 60.0f;
            sceneFrame.actors.clear();
            sceneFrame.effects.clear();

            // Camera
            { MIMITA_PERF_SCOPE("Replay::RecordFrame::Camera");
              sceneFrame.camera.position = camera.pos;
              sceneFrame.camera.rotation = glm::vec3(camera.pitch, camera.roll, camera.yaw);
              sceneFrame.camera.fov = camera.fov; }

            // Camera capture invariant: warn if camera is at default position
            // after the first few ticks of recording with a loaded player
            if (replayTick == 5 && !player.dead) {
                float camDist = glm::length(camera.pos);
                if (camDist < 0.01f) {
                    Debug::warn(Debug::Category::Replay,
                        "[CAMERA INVARIANT] FAIL: scene-frame camera is default (0,0,0) at tick=%u "
                        "playerPos=(%.2f %.2f %.2f) playerDead=%d gameState=%d\n",
                        replayTick, player.pos.x, player.pos.y, player.pos.z,
                        (int)player.dead, (int)gameState);
                } else {
                    Debug::log(Debug::Category::Replay,
                        "[CAMERA INVARIANT] OK: tick=%u cameraPos=(%.2f %.2f %.2f) dist=%.2f\n",
                        replayTick, camera.pos.x, camera.pos.y, camera.pos.z, camDist);
                }
            }

            // ── Identity table update: only copies strings on actual change ──
            // Returns true if identity changed. Uses const char* for weapon fields
            // to avoid temp std::string construction every tick.
            auto updateIdentity = [&](uint32_t actorId, ReplayActorType actorType,
                const std::string& idStr, const std::string& nameStr,
                const std::string& modelPath, const std::string& outfit,
                const std::string& charName, const std::string& avatar,
                const char* weapName, const char* weapModel) -> bool
            {
                auto& ident = gReplayRecorder.getOrCreateIdentity(actorId);
                // generation > 0 means identity already populated (hot path)
                if (ident.generation > 0) {
                    bool changed = (ident.type != actorType) ||
                                   (ident.idString != idStr) || (ident.name != nameStr) ||
                                   (ident.modelPath != modelPath) || (ident.outfitPath != outfit) ||
                                   (ident.characterName != charName) || (ident.avatarName != avatar) ||
                                   (ident.weaponName != weapName) || (ident.weaponModelPath != weapModel);
                    if (changed) {
                        ident.type = actorType;
                        ident.idString = idStr;
                        ident.name = nameStr;
                        ident.modelPath = modelPath;
                        ident.outfitPath = outfit;
                        ident.characterName = charName;
                        ident.avatarName = avatar;
                        ident.weaponName = weapName;
                        ident.weaponModelPath = weapModel;
                        ident.generation++;
                    }
                    return changed;
                }
                // Cold path: first time seen, populate everything
                ident.id = actorId;
                ident.type = actorType;
                ident.idString = idStr;
                ident.name = nameStr;
                ident.modelPath = modelPath;
                ident.outfitPath = outfit;
                ident.characterName = charName;
                ident.avatarName = avatar;
                ident.weaponName = weapName;
                ident.weaponModelPath = weapModel;
                ident.generation = 1;
                return true;
            };

            // ── Expand identity to full ReplayActorState (only when storing) ──
            // Copies strings from identity table into frame actor.
            auto expandActorFromIdentity = [&](ReplayActorState& out, uint32_t actorId)
            {
                const auto* ident = gReplayRecorder.getIdentity(actorId);
                if (ident) {
                    out.id = ident->idString;
                    out.name = ident->name;
                    out.type = kReplayActorTypeNames[(int)ident->type];
                    out.modelPath = ident->modelPath;
                    out.outfitPath = ident->outfitPath;
                    out.characterName = ident->characterName;
                    out.avatarName = ident->avatarName;
                    out.weaponName = ident->weaponName;
                    out.weaponModelPath = ident->weaponModelPath;
                }
            };

            // ── Stats for perf logging ──
            uint32_t perfActors = 0;
            uint32_t perfIdentityChanges = 0;
            uint32_t perfStoredActors = 0;

            // ── Player ──
            {
                MIMITA_PERF_SCOPE("Replay::Player::Total");
                const uint32_t actorId = 0;
                const WeaponDefinition* wdef = nullptr;
                { MIMITA_PERF_SCOPE("Replay::Player::WeaponLookup");
                  wdef = weapons.getCurrentDef(player);
                }
                auto wit = player.weaponRuntimeState().runtimes.find(player.equippedWeaponId);
                uint16_t curAmmo = (wit != player.weaponRuntimeState().runtimes.end()) ? wit->second.currentAmmo : 0;
                uint16_t resAmmo = (wit != player.weaponRuntimeState().runtimes.end()) ? wit->second.reserveAmmo : 0;

                bool idChanged = false;
                { MIMITA_PERF_SCOPE("Replay::Player::Identity");
                  idChanged = updateIdentity(actorId, ReplayActorType::Player,
                    player.username.empty() ? std::string("admin") : player.username,
                    player.username, kDefaultModelPath, GetPlayerSettings().outfitPath,
                    GetPlayerSettings().characterName, GetPlayerSettings().avatarName,
                    wdef ? wdef->id.c_str() : "none",
                    wdef ? wdef->modelPath.c_str() : "");
                }
                replayPerf.actorsVisited++;
                replayPerf.identityLookups++;
                if (idChanged) { perfIdentityChanges++; replayPerf.identityChanges++; }

                // Build compact tick state (NO string copies)
                ReplayActorTickState compact{};
                compact.actorId = actorId;
                compact.position = player.pos;
                compact.rotation = glm::vec3(0.0f, 0.0f, player.yaw);
                compact.velocity = player.vel;
                compact.health = (int16_t)player.currentHp;
                compact.maxHealth = (int16_t)player.maxHp;
                compact.currentAmmo = curAmmo;
                compact.reserveAmmo = resAmmo;
                compact.dead = player.dead;
                compact.shooting = weapons.isShooting();
                compact.reloading = weapons.isReloading(player);
                compact.grounded = player.ground.onGround;
                compact.sizeScale = player.sizeScale;

                // Capture body parts (compact poses, partId not name)
                BodyPartArray bodyParts;
                { MIMITA_PERF_SCOPE("Replay::Player::BodyParts");
                  bodyParts = captureReplayBodyParts(player);
                  replayPerf.bodyPartsVisited += bodyParts.count;
                  replayPerf.bodyPartsCaptured += bodyParts.count;
                  for (int i = 0; i < bodyParts.count && i < REPLAY_MAX_BODY_PARTS; ++i) {
                      compact.bodyParts[i].position = bodyParts.parts[i].position;
                      compact.bodyParts[i].parentPartId = bodyParts.parts[i].parentPartId;
                      compact.bodyParts[i].rotation = bodyParts.parts[i].rotation;
                      compact.bodyParts[i].scale = bodyParts.parts[i].scale;
                  }
                  compact.bodyPartCount = bodyParts.count; }

                // Store if identity changed OR numeric state changed
                const auto* prevState = gReplayRecorder.getPreviousState(actorId);
                bool actorChanged = false;
                { MIMITA_PERF_SCOPE("Replay::Player::CompareState");
                  actorChanged = idChanged || !prevState || compact != *prevState;
                }
                if (actorChanged) {
                    MIMITA_PERF_SCOPE("Replay::Player::StoreState");
                    ReplayActorState actor;
                    expandActorFromIdentity(actor, actorId);
                    actor.position = compact.position;
                    actor.rotation = compact.rotation;
                    actor.velocity = compact.velocity;
                    actor.health = compact.health;
                    actor.maxHealth = compact.maxHealth;
                    actor.currentAmmo = compact.currentAmmo;
                    actor.reserveAmmo = compact.reserveAmmo;
                    actor.dead = compact.dead;
                    actor.shooting = compact.shooting;
                    actor.reloading = compact.reloading;
                    actor.grounded = compact.grounded;
                    actor.sizeScale = compact.sizeScale;
                    actor.bodyParts = bodyParts.parts;
                    actor.bodyPartCount = bodyParts.count;
                    sceneFrame.actors.push_back(std::move(actor));
                    perfStoredActors++;
                    replayPerf.actorsStored++;
                } else replayPerf.actorsUnchanged++;
                gReplayRecorder.storePreviousState(actorId, compact);
                perfActors++;
            }

            // ── NPCs ──
            {
            MIMITA_PERF_SCOPE("Replay::NPC::Total");
            for (const Npc& npc : npcSystem.all()) {
                const uint32_t actorId = 1000u + npc.id;
                perfActors++;
                const WeaponDefinition* wdef = nullptr;
                { MIMITA_PERF_SCOPE("Replay::NPC::WeaponLookup");
                  wdef = weapons.getDefForSlot(npc.body.equippedSlot);
                }
                auto wit = npc.body.weaponRuntimeState().runtimes.find(npc.body.equippedWeaponId);
                uint16_t curAmmo = (wit != npc.body.weaponRuntimeState().runtimes.end()) ? wit->second.currentAmmo : 0;
                uint16_t resAmmo = (wit != npc.body.weaponRuntimeState().runtimes.end()) ? wit->second.reserveAmmo : 0;

                // Build idStr only on cold path (identity not yet created)
                const ReplayActorIdentity* existingIdent = gReplayRecorder.getIdentity(actorId);
                std::string idStr;
                if (!existingIdent) {
                    idStr = "npc_" + std::to_string(npc.id);
                }

                bool idChanged = false;
                { MIMITA_PERF_SCOPE("Replay::NPC::Identity");
                  idChanged = updateIdentity(actorId,
                    npc.body.dead ? ReplayActorType::Corpse : ReplayActorType::Npc,
                    idStr.empty() ? existingIdent->idString : idStr,
                    npc.body.username, kDefaultModelPath, "",
                    "", npc.avatarName,
                    wdef ? wdef->id.c_str() : "none",
                    wdef ? wdef->modelPath.c_str() : "");
                }
                replayPerf.actorsVisited++;
                replayPerf.identityLookups++;
                if (idChanged) { perfIdentityChanges++; replayPerf.identityChanges++; }

                ReplayActorTickState compact{};
                compact.actorId = actorId;
                compact.position = npc.body.pos;
                compact.rotation = glm::vec3(0.0f, 0.0f, npc.body.yaw);
                compact.velocity = npc.body.vel;
                compact.health = (int16_t)npc.body.currentHp;
                compact.maxHealth = (int16_t)npc.body.maxHp;
                compact.currentAmmo = curAmmo;
                compact.reserveAmmo = resAmmo;
                compact.dead = npc.body.dead;
                compact.grounded = npc.body.ground.onGround;
                compact.sizeScale = npc.body.sizeScale;

                BodyPartArray bodyParts;
                { MIMITA_PERF_SCOPE("Replay::NPC::BodyParts");
                  bodyParts = captureReplayBodyParts(npc.body);
                  replayPerf.bodyPartsVisited += bodyParts.count;
                  replayPerf.bodyPartsCaptured += bodyParts.count;
                  for (int i = 0; i < bodyParts.count && i < REPLAY_MAX_BODY_PARTS; ++i) {
                      compact.bodyParts[i].position = bodyParts.parts[i].position;
                      compact.bodyParts[i].parentPartId = bodyParts.parts[i].parentPartId;
                      compact.bodyParts[i].rotation = bodyParts.parts[i].rotation;
                      compact.bodyParts[i].scale = bodyParts.parts[i].scale;
                  }
                  compact.bodyPartCount = bodyParts.count; }

                const auto* prevState = gReplayRecorder.getPreviousState(actorId);
                bool actorChanged = false;
                { MIMITA_PERF_SCOPE("Replay::NPC::CompareState");
                  actorChanged = idChanged || !prevState || compact != *prevState;
                }
                if (actorChanged) {
                    MIMITA_PERF_SCOPE("Replay::NPC::StoreState");
                    ReplayActorState actor;
                    expandActorFromIdentity(actor, actorId);
                    actor.position = compact.position;
                    actor.rotation = compact.rotation;
                    actor.velocity = compact.velocity;
                    actor.health = compact.health;
                    actor.maxHealth = compact.maxHealth;
                    actor.currentAmmo = compact.currentAmmo;
                    actor.reserveAmmo = compact.reserveAmmo;
                    actor.dead = compact.dead;
                    actor.grounded = compact.grounded;
                    actor.sizeScale = compact.sizeScale;
                    actor.bodyParts = bodyParts.parts;
                    actor.bodyPartCount = bodyParts.count;
                    sceneFrame.actors.push_back(std::move(actor));
                    perfStoredActors++;
                    replayPerf.actorsStored++;
                } else replayPerf.actorsUnchanged++;
                gReplayRecorder.storePreviousState(actorId, compact);
            }
            } // ReplayCaptureNPCs

            // ── Remote players ──
            {
            MIMITA_PERF_SCOPE("Replay::RemotePlayer::Total");
            for (const auto& kv : mpContext.remotePlayers) {
                const Player& p = kv.second;
                const uint32_t actorId = 20000u + kv.first;
                perfActors++;
                const WeaponDefinition* wdef = nullptr;
                { MIMITA_PERF_SCOPE("Replay::RemotePlayer::WeaponLookup");
                  wdef = weapons.getCurrentDef(p);
                }
                auto wit = p.weaponRuntimeState().runtimes.find(p.equippedWeaponId);
                uint16_t curAmmo = (wit != p.weaponRuntimeState().runtimes.end()) ? wit->second.currentAmmo : 0;
                uint16_t resAmmo = (wit != p.weaponRuntimeState().runtimes.end()) ? wit->second.reserveAmmo : 0;

                const ReplayActorIdentity* existingIdent = gReplayRecorder.getIdentity(actorId);
                std::string idStr;
                if (!existingIdent) {
                    idStr = "remote_" + std::to_string(kv.first);
                }

                bool idChanged = false;
                { MIMITA_PERF_SCOPE("Replay::RemotePlayer::Identity");
                  idChanged = updateIdentity(actorId,
                    p.dead ? ReplayActorType::Corpse : ReplayActorType::RemotePlayer,
                    idStr.empty() ? existingIdent->idString : idStr,
                    p.username, kDefaultModelPath, "",
                    p.characterName(), p.avatarName(),
                    wdef ? wdef->id.c_str() : "none",
                    wdef ? wdef->modelPath.c_str() : "");
                }
                replayPerf.actorsVisited++;
                replayPerf.identityLookups++;
                if (idChanged) { perfIdentityChanges++; replayPerf.identityChanges++; }

                ReplayActorTickState compact{};
                compact.actorId = actorId;
                compact.position = p.pos;
                compact.rotation = glm::vec3(0.0f, 0.0f, p.yaw);
                compact.velocity = p.vel;
                compact.health = (int16_t)p.currentHp;
                compact.maxHealth = (int16_t)p.maxHp;
                compact.currentAmmo = curAmmo;
                compact.reserveAmmo = resAmmo;
                compact.dead = p.dead;
                compact.grounded = p.ground.onGround;
                compact.sizeScale = p.sizeScale;

                BodyPartArray bodyParts;
                { MIMITA_PERF_SCOPE("Replay::RemotePlayer::BodyParts");
                  bodyParts = captureReplayBodyParts(p);
                  replayPerf.bodyPartsVisited += bodyParts.count;
                  replayPerf.bodyPartsCaptured += bodyParts.count;
                  for (int i = 0; i < bodyParts.count && i < REPLAY_MAX_BODY_PARTS; ++i) {
                      compact.bodyParts[i].position = bodyParts.parts[i].position;
                      compact.bodyParts[i].parentPartId = bodyParts.parts[i].parentPartId;
                      compact.bodyParts[i].rotation = bodyParts.parts[i].rotation;
                      compact.bodyParts[i].scale = bodyParts.parts[i].scale;
                  }
                  compact.bodyPartCount = bodyParts.count; }

                const auto* prevState = gReplayRecorder.getPreviousState(actorId);
                bool actorChanged = false;
                { MIMITA_PERF_SCOPE("Replay::RemotePlayer::CompareState");
                  actorChanged = idChanged || !prevState || compact != *prevState;
                }
                if (actorChanged) {
                    MIMITA_PERF_SCOPE("Replay::RemotePlayer::StoreState");
                    ReplayActorState actor;
                    expandActorFromIdentity(actor, actorId);
                    actor.position = compact.position;
                    actor.rotation = compact.rotation;
                    actor.velocity = compact.velocity;
                    actor.health = compact.health;
                    actor.maxHealth = compact.maxHealth;
                    actor.currentAmmo = compact.currentAmmo;
                    actor.reserveAmmo = compact.reserveAmmo;
                    actor.dead = compact.dead;
                    actor.grounded = compact.grounded;
                    actor.sizeScale = compact.sizeScale;
                    actor.bodyParts = bodyParts.parts;
                    actor.bodyPartCount = bodyParts.count;
                    sceneFrame.actors.push_back(std::move(actor));
                    perfStoredActors++;
                    replayPerf.actorsStored++;
                } else replayPerf.actorsUnchanged++;
                gReplayRecorder.storePreviousState(actorId, compact);
            }
            } // ReplayCaptureRemotePlayers

            // ── Remote NPCs ──
            {
            MIMITA_PERF_SCOPE("Replay::RemoteNPC::Total");
            for (const auto& kv : mpContext.remoteNpcs) {
                const Player& p = kv.second;
                const uint32_t actorId = 30000u + kv.first;
                perfActors++;

                // Prefer the avatar already carried by the network snapshot.
                // Only resolve/cache when the snapshot has no avatar name.
                const std::string& avatarName = [&]() -> const std::string& {
                    MIMITA_PERF_SCOPE("Replay::RemoteNPC::AvatarLookup");
                    if (!p.avatarName().empty()) {
                        replayPerf.avatarCacheHits++;
                        return p.avatarName();
                    }
                    const std::string& cached = gReplayRecorder.getCachedNpcAvatar(kv.first, p.networkTransformEpoch);
                    if (!cached.empty()) {
                        replayPerf.avatarCacheHits++;
                        return cached;
                    }
                    replayPerf.avatarCacheMisses++;
                    static std::string resolved;
                    resolved = npcAvatarNameForLife(kv.first, p.networkTransformEpoch);
                    gReplayRecorder.cacheNpcAvatar(kv.first, p.networkTransformEpoch, resolved);
                    return resolved;
                }();

                const WeaponDefinition* wdef = nullptr;
                { MIMITA_PERF_SCOPE("Replay::RemoteNPC::WeaponLookup");
                  wdef = weapons.getCurrentDef(p);
                }
                auto wit = p.weaponRuntimeState().runtimes.find(p.equippedWeaponId);
                uint16_t curAmmo = (wit != p.weaponRuntimeState().runtimes.end()) ? wit->second.currentAmmo : 0;
                uint16_t resAmmo = (wit != p.weaponRuntimeState().runtimes.end()) ? wit->second.reserveAmmo : 0;

                const ReplayActorIdentity* existingIdent = gReplayRecorder.getIdentity(actorId);
                std::string idStr;
                if (!existingIdent) {
                    idStr = "rnpc_" + std::to_string(kv.first);
                }

                bool idChanged = false;
                { MIMITA_PERF_SCOPE("Replay::RemoteNPC::Identity");
                  idChanged = updateIdentity(actorId,
                    p.dead ? ReplayActorType::Corpse : ReplayActorType::RemoteNpc,
                    idStr.empty() ? existingIdent->idString : idStr,
                    p.username, kDefaultModelPath, "",
                    p.characterName(), avatarName,
                    wdef ? wdef->id.c_str() : "none",
                    wdef ? wdef->modelPath.c_str() : "");
                }
                replayPerf.actorsVisited++;
                replayPerf.identityLookups++;
                if (idChanged) { perfIdentityChanges++; replayPerf.identityChanges++; }

                ReplayActorTickState compact{};
                compact.actorId = actorId;
                compact.position = p.pos;
                compact.rotation = glm::vec3(0.0f, 0.0f, p.yaw);
                compact.velocity = p.vel;
                compact.health = (int16_t)p.currentHp;
                compact.maxHealth = (int16_t)p.maxHp;
                compact.currentAmmo = curAmmo;
                compact.reserveAmmo = resAmmo;
                compact.dead = p.dead;
                compact.grounded = p.ground.onGround;
                compact.sizeScale = p.sizeScale;

                BodyPartArray bodyParts;
                const auto* prevState = gReplayRecorder.getPreviousState(actorId);
                const bool captureBodyParts = !prevState || idChanged || (replayTick & 1u) == 0;
                { MIMITA_PERF_SCOPE("Replay::RemoteNPC::BodyParts");
                  if (captureBodyParts) {
                      bodyParts = captureReplayBodyParts(p);
                      replayPerf.bodyPartsVisited += bodyParts.count;
                      replayPerf.bodyPartsCaptured += bodyParts.count;
                      for (int i = 0; i < bodyParts.count && i < REPLAY_MAX_BODY_PARTS; ++i) {
                          compact.bodyParts[i].position = bodyParts.parts[i].position;
                          compact.bodyParts[i].parentPartId = bodyParts.parts[i].parentPartId;
                          compact.bodyParts[i].rotation = bodyParts.parts[i].rotation;
                          compact.bodyParts[i].scale = bodyParts.parts[i].scale;
                      }
                      compact.bodyPartCount = bodyParts.count;
                  } else {
                      compact.bodyParts = prevState->bodyParts;
                      compact.bodyPartCount = prevState->bodyPartCount;
                      bodyParts.count = prevState->bodyPartCount;
                      for (int i = 0; i < bodyParts.count && i < REPLAY_MAX_BODY_PARTS; ++i) {
                          bodyParts.parts[i].position = prevState->bodyParts[i].position;
                          bodyParts.parts[i].parentPartId = prevState->bodyParts[i].parentPartId;
                          bodyParts.parts[i].rotation = prevState->bodyParts[i].rotation;
                          bodyParts.parts[i].scale = prevState->bodyParts[i].scale;
                      }
                      replayPerf.actorsDeferred++;
                  }
                }

                bool actorChanged = false;
                { MIMITA_PERF_SCOPE("Replay::RemoteNPC::CompareState");
                  actorChanged = idChanged || !prevState || compact != *prevState;
                }
                if (actorChanged) {
                    MIMITA_PERF_SCOPE("Replay::RemoteNPC::StoreState");
                    ReplayActorState actor;
                    expandActorFromIdentity(actor, actorId);
                    actor.position = compact.position;
                    actor.rotation = compact.rotation;
                    actor.velocity = compact.velocity;
                    actor.health = compact.health;
                    actor.maxHealth = compact.maxHealth;
                    actor.currentAmmo = compact.currentAmmo;
                    actor.reserveAmmo = compact.reserveAmmo;
                    actor.dead = compact.dead;
                    actor.grounded = compact.grounded;
                    actor.sizeScale = compact.sizeScale;
                    actor.bodyParts = bodyParts.parts;
                    actor.bodyPartCount = bodyParts.count;
                    sceneFrame.actors.push_back(std::move(actor));
                    perfStoredActors++;
                    replayPerf.actorsStored++;
                } else replayPerf.actorsUnchanged++;
                gReplayRecorder.storePreviousState(actorId, compact);
            }
            } // ReplayCaptureRemoteNpcs
            // ── Godball ────────────────────────────────────────────────
            if (weapons.godballPhysics().active) {
                MIMITA_PERF_SCOPE("Replay::RecordFrame::Effects");
                const auto& gb = weapons.godballPhysics();
                glm::vec3 handPos = WeaponGodball::getHandPosition(player);

                ReplayEffectEvent gbSphere;
                gbSphere.type = "godball";
                gbSphere.position = gb.position;
                gbSphere.scale = glm::vec3(gb.radius);
                gbSphere.color = glm::vec4(0.2f, 0.4f, 0.8f, 0.7f);
                gbSphere.lifetime = 0.1f;
                captureReplayEffect(gbSphere);

                ReplayEffectEvent gbRope;
                gbRope.type = "godball_rope";
                gbRope.from = handPos;
                gbRope.to = gb.position;
                gbRope.lifetime = 0.1f;
                captureReplayEffect(gbRope);
            }

            // ── Presentation-complete extension capture (schema v2) ──
            {
                MIMITA_PERF_SCOPE("Replay::CaptureExt");

                // Actor animation / action / RNG state.
                {
                    ReplayCapture::ActorExtState ax;
                    ax.actorId = 0;
                    ax.animationName = player.currentAnimName;
                    ax.actionId = MimitaMelee::currentActionActive() ? MimitaMelee::currentActionId() : player.weaponPoseActionState;
                    ax.actionDefinitionId = MimitaMelee::currentActionDefinitionId();
                    ax.actionStartTick = MimitaMelee::currentActionStartTick();
                    ax.actionPhaseTick = MimitaMelee::currentActionPhaseTick();
                    ax.spawnGeneration = player.spawnGeneration;
                    ax.transformEpoch = player.networkTransformEpoch;
                    ReplayCapture::recordActorExt(ax);
                }
                for (const Npc& npc : npcSystem.all()) {
                    ReplayCapture::ActorExtState ax;
                    ax.actorId = 1000u + npc.id;
                    ax.animationName = npc.body.currentAnimName;
                    ax.actionId = npc.body.weaponPoseActionState;
                    ax.rngState = npc.rngState;
                    ax.spawnGeneration = npc.body.spawnGeneration;
                    ax.transformEpoch = npc.transformEpoch;
                    ReplayCapture::recordActorExt(ax);
                }
                for (const auto& kv : mpContext.remotePlayers) {
                    const Player& p = kv.second;
                    ReplayCapture::ActorExtState ax;
                    ax.actorId = 20000u + kv.first;
                    ax.animationName = p.currentAnimName;
                    ax.actionId = p.networkMeleeAudioDefinitionId.empty()
                        ? p.weaponPoseActionState : p.networkMeleeAudioDefinitionId;
                    ax.actionStartTick = p.networkMeleeAudioStartTick;
                    ax.actionPhaseTick = (int)p.networkMeleeAudioLastElapsed;
                    ax.spawnGeneration = p.spawnGeneration;
                    ax.transformEpoch = p.networkTransformEpoch;
                    ReplayCapture::recordActorExt(ax);
                }
                for (const auto& kv : mpContext.remoteNpcs) {
                    const Player& p = kv.second;
                    ReplayCapture::ActorExtState ax;
                    ax.actorId = 30000u + kv.first;
                    ax.animationName = p.currentAnimName;
                    ax.actionId = p.networkMeleeAudioDefinitionId.empty()
                        ? p.weaponPoseActionState : p.networkMeleeAudioDefinitionId;
                    ax.actionStartTick = p.networkMeleeAudioStartTick;
                    ax.actionPhaseTick = (int)p.networkMeleeAudioLastElapsed;
                    ax.spawnGeneration = p.spawnGeneration;
                    ax.transformEpoch = p.networkTransformEpoch;
                    ReplayCapture::recordActorExt(ax);
                }

                // Vehicles (movement, orientation, boost/control state).
                for (const VehicleState& v : VehicleSystem::instance().vehicles()) {
                    ReplayCapture::EntityState e;
                    e.entityId = "vehicle:" + std::to_string(v.id);
                    e.kind = "vehicle";
                    e.label = v.templateId;
                    e.assetId = v.profileId;
                    e.ownerId = v.driverActorId > 0 ? std::to_string(v.driverActorId) : std::string();
                    e.position = v.origin;
                    e.rotation = v.orientation;
                    e.velocity = v.originVelocity;
                    e.angularVelocity = v.originAngularVelocity;
                    e.scale = glm::vec3(v.massKg > 0.0f ? 1.0f : 1.0f);
                    e.radius = 0.0f;
                    e.state = {
                        {"chassis_network_id", v.chassisNetworkId},
                        {"entity_id", v.entityId},
                        {"boost_charge", v.boostCharge},
                        {"engine_rpm", v.engineRpm},
                        {"gear", v.gear},
                        {"speed", v.speed},
                        {"jump_count", v.jumpCount},
                        {"dodge_available", v.dodgeAvailable},
                        {"supersonic", v.isSupersonic},
                        {"ball_contact", v.ballContact},
                        {"car_contact", v.carContact},
                        {"seat_occupants", v.seatOccupants},
                        {"server_mirror", v.serverMirror},
                        {"client_predicted", v.clientPredicted},
                    };
                    ReplayCapture::recordEntity(e);
                }

                // Arena ball.
                if (PhysicalEntity* ball = ArenaBall::find()) {
                    ReplayCapture::EntityState e;
                    const uint32_t ballId = ball->networkId != 0 ? ball->networkId : ball->id;
                    e.entityId = "ball:arena";
                    e.kind = "ball";
                    e.label = "arena_ball";
                    e.ownerId = std::to_string(ballId);
                    e.position = glm::vec3(ball->transform[3]);
                    e.rotation = ball->orientation;
                    e.velocity = ball->velocity;
                    e.angularVelocity = ball->angularVelocity;
                    e.scale = ball->halfExtents;
                    e.radius = ball->halfExtents.x;
                    e.state = {
                        {"network_id", ball->networkId},
                        {"mass", ball->mass},
                        {"restitution", ball->restitution},
                        {"friction", ball->friction},
                        {"sleeping", ball->sleeping},
                        {"server_driven", ball->serverDriven},
                    };
                    ReplayCapture::recordEntity(e);
                }

                // Generic physical world objects (destructible/props/payload).
                if (PhysicalEntity* ball = ArenaBall::find()) {
                    const uint32_t ballNetwork = ball->networkId;
                    for (const PhysicalEntity& ent : PhysicalEntitySystem::instance().entities()) {
                        if (ent.vehicleChassis) continue;
                        if (&ent == ball || (ballNetwork != 0 && ent.networkId == ballNetwork)) continue;
                        ReplayCapture::EntityState e;
                        const uint32_t stableId = ent.networkId != 0 ? ent.networkId : ent.id;
                        e.entityId = "world:" + std::to_string(stableId);
                        e.kind = "world_object";
                        e.label = ent.modelPath;
                        e.assetId = ent.texturePath;
                        e.position = glm::vec3(ent.transform[3]);
                        e.rotation = ent.orientation;
                        e.velocity = ent.velocity;
                        e.angularVelocity = ent.angularVelocity;
                        e.scale = ent.halfExtents;
                        e.radius = ent.halfExtents.x;
                        e.state = {
                            {"network_id", ent.networkId},
                            {"shape", (int)ent.shape},
                            {"motion", (int)ent.motion},
                            {"model_path", ent.modelPath},
                            {"texture_path", ent.texturePath},
                            {"server_driven", ent.serverDriven},
                        };
                        ReplayCapture::recordEntity(e);
                    }
                } else {
                    for (const PhysicalEntity& ent : PhysicalEntitySystem::instance().entities()) {
                        if (ent.vehicleChassis) continue;
                        ReplayCapture::EntityState e;
                        const uint32_t stableId = ent.networkId != 0 ? ent.networkId : ent.id;
                        e.entityId = "world:" + std::to_string(stableId);
                        e.kind = "world_object";
                        e.label = ent.modelPath;
                        e.assetId = ent.texturePath;
                        e.position = glm::vec3(ent.transform[3]);
                        e.rotation = ent.orientation;
                        e.velocity = ent.velocity;
                        e.angularVelocity = ent.angularVelocity;
                        e.scale = ent.halfExtents;
                        e.radius = ent.halfExtents.x;
                        e.state = {
                            {"network_id", ent.networkId},
                            {"shape", (int)ent.shape},
                            {"motion", (int)ent.motion},
                            {"model_path", ent.modelPath},
                            {"texture_path", ent.texturePath},
                            {"server_driven", ent.serverDriven},
                        };
                        ReplayCapture::recordEntity(e);
                    }
                }

                // Persistent physics projectiles / thrown objects.
                for (const PersistentPhysicsObject& obj : PersistentPhysicsSystem::instance().objects()) {
                    if (!obj.alive) continue;
                    ReplayCapture::EntityState e;
                    e.entityId = "persistent:" + std::to_string(obj.id);
                    e.kind = obj.cfg.explodeOnContact ? "projectile" : "world_object";
                    e.label = obj.weaponId;
                    e.assetId = obj.weaponId;
                    e.ownerId = obj.ownerName;
                    e.position = obj.position;
                    e.rotation = obj.rotation;
                    e.velocity = obj.velocity;
                    e.angularVelocity = obj.angularVelocity;
                    e.radius = obj.cfg.radius;
                    e.lifetime = obj.cfg.lifetime;
                    e.age = obj.age;
                    e.color = obj.cfg.renderColor;
                    e.alpha = obj.cfg.renderColor.a;
                    e.state = {
                        {"owner_id", obj.ownerId},
                        {"bounce_count", obj.bounceCount},
                        {"sleeping", obj.sleeping},
                        {"exploded", obj.exploded},
                        {"shape", (int)obj.cfg.shape},
                        {"height", obj.cfg.height},
                    };
                    ReplayCapture::recordEntity(e);
                }

                // Networked projectiles (authoritative/predicted client state).
                for (const auto& kv : mpContext.networkProjectiles) {
                    const auto& p = kv.second;
                    if (p.exploded) continue;
                    ReplayCapture::EntityState e;
                    e.entityId = "projectile:" + std::to_string(p.projectileId);
                    e.kind = "projectile";
                    e.label = std::to_string(p.weaponType);
                    e.ownerId = std::to_string(p.ownerPlayerId);
                    e.position = p.position;
                    e.rotation = p.rotation;
                    e.velocity = p.velocity;
                    e.angularVelocity = p.angularVelocity;
                    e.radius = p.radius;
                    e.lifetime = p.lifetime;
                    e.age = p.age;
                    e.state = {
                        {"weapon_type", p.weaponType},
                        {"weapon_def_network_id", p.weaponDefNetworkId},
                        {"fire_serial", p.fireSerial},
                        {"predicted", p.predicted},
                        {"bounce_count", p.bounceCount},
                        {"distance_traveled", p.distanceTraveled},
                    };
                    ReplayCapture::recordEntity(e);
                }

                // Dynamic lights (muzzle flashes, explosions, projectile lights).
                for (const DynamicLight& light : DynamicLightManager::instance().lights()) {
                    if (!light.active) continue;
                    ReplayCapture::EntityState e;
                    e.entityId = "light:" + std::to_string(light.id);
                    e.kind = "dynamic_light";
                    e.position = light.position;
                    e.color = glm::vec4(light.color, 1.0f);
                    e.radius = light.radius;
                    e.intensity = light.intensity;
                    e.lifetime = light.lifetime;
                    e.age = light.age;
                    e.ownerId = light.projectileVisualOwner ? ("projectile:" + std::to_string(light.projectileVisualOwner))
                        : (light.playerVisualOwner ? ("actor:" + std::to_string(light.playerVisualOwner)) : std::string());
                    ReplayCapture::recordEntity(e);
                }

                // Semantic HUD elements (stable IDs; changed-only on disk).
                std::vector<ReplayCapture::HudElementState> hud;
                auto pushHud = [&](const std::string& id, const std::string& kind,
                                   const std::string& text, bool visible,
                                   float value, float maxValue) {
                    ReplayCapture::HudElementState h;
                    h.elementId = id;
                    h.kind = kind;
                    h.text = text;
                    h.visible = visible;
                    h.value = value;
                    h.maxValue = maxValue;
                    hud.push_back(std::move(h));
                };
                const WeaponDefinition* wdef = weapons.getCurrentDef(player);
                const std::string weaponId = wdef ? wdef->id : player.equippedWeaponId;
                int curAmmo = 0, resAmmo = 0;
                auto wit = player.weaponRuntimeState().runtimes.find(player.equippedWeaponId);
                if (wit != player.weaponRuntimeState().runtimes.end()) {
                    curAmmo = wit->second.currentAmmo;
                    resAmmo = wit->second.reserveAmmo;
                }
                pushHud("hud.player.health", "bar", std::to_string(player.currentHp) + "/" + std::to_string(player.maxHp),
                        true, (float)player.currentHp, (float)player.maxHp);
                pushHud("hud.player.weapon", "text", weaponId, true, 0.0f, 0.0f);
                pushHud("hud.player.ammo", "text", std::to_string(curAmmo) + "/" + std::to_string(resAmmo),
                        true, (float)curAmmo, (float)resAmmo);
                const char* crosshairState = "ready";
                switch (weapons.crosshairState(player)) {
                    case WeaponCrosshairState::Ready: crosshairState = "ready"; break;
                    case WeaponCrosshairState::Delay: crosshairState = "delay"; break;
                    case WeaponCrosshairState::Reloading: crosshairState = "reloading"; break;
                }
                pushHud("hud.player.crosshair", "state", crosshairState, !player.dead, 0.0f, 0.0f);
                pushHud("hud.player.reloading", "state", weapons.isReloading(player) ? "reloading" : "ready",
                        weapons.isReloading(player), 0.0f, 0.0f);
                const auto& match = MimitaNet::CommunityMatchClient::instance();
                pushHud("hud.match.active", "state", match.active() ? "active" : "inactive",
                        match.active(), 0.0f, 0.0f);
                if (match.active()) {
                    pushHud("hud.match.mode", "text", match.mode(), true, 0.0f, 0.0f);
                    pushHud("hud.match.phase", "state", std::to_string(match.phase()), true,
                            (float)match.phase(), 0.0f);
                    pushHud("hud.match.score", "text",
                            std::to_string(match.arenaScoreA()) + ":" + std::to_string(match.arenaScoreB()) +
                            "/" + std::to_string(match.redScore()) + ":" + std::to_string(match.blueScore()),
                            true, (float)match.arenaScoreA(), (float)match.arenaScoreB());
                    pushHud("hud.match.timer", "text", MatchTimer::instance().formatElapsed(),
                            MatchTimer::instance().isActive(), match.phaseTimer(), (float)match.timeLimitSeconds());
                    const auto& obj = match.objective();
                    pushHud("hud.match.objective", "state",
                            obj.active ? (std::string("state:") + std::to_string(obj.state)) : std::string("none"),
                            obj.active, obj.progress, 1.0f);
                }
                const auto& payload = match.payloadHud();
                pushHud("hud.match.payload", "state", payload.active ? "active" : "inactive",
                        payload.active, payload.progress, 1.0f);
                ReplayCapture::recordHud(hud);
            }

            {
            MIMITA_PERF_SCOPE("Replay::StoreFrame");
            // Log what's being committed for the first few frames
            if (replayTick < 3) {
                Debug::warn(Debug::Category::Replay,
                    "[RECORD COMMIT] tick=%u actors=%zu effects=%zu cameraPos=(%.2f %.2f %.2f)\n",
                    replayTick, sceneFrame.actors.size(), sceneFrame.effects.size(),
                    sceneFrame.camera.position.x, sceneFrame.camera.position.y, sceneFrame.camera.position.z);
            }
            gReplayRecorder.commitFrame();
            ReplayCapture::onRecordingSceneCommit(gReplayRecorder, sceneFrame);
            replayPerf.sceneFramesCommitted++;
            }

            // Perf summary every 5 seconds
            {
                static float perfTimer = 0.0f;
                static uint32_t perfTotalActors = 0;
                static uint32_t perfTotalIdChanges = 0;
                static uint32_t perfTotalStored = 0;
                perfTotalActors += perfActors;
                perfTotalIdChanges += perfIdentityChanges;
                perfTotalStored += perfStoredActors;
                perfTimer += SIM_DT;
                if (perfTimer >= 5.0f) {
                    Debug::log(Debug::Category::Replay,
                        "[REPLAY][PERF] actors=%u identityChanges=%u storedActors=%u (5s avg: actors=%.1f idChanges=%.1f stored=%.1f)",
                        perfActors, perfIdentityChanges, perfStoredActors,
                        (float)perfTotalActors / (perfTimer / 5.0f),
                        (float)perfTotalIdChanges / (perfTimer / 5.0f),
                        (float)perfTotalStored / (perfTimer / 5.0f));
                    perfTimer = 0.0f;
                    perfTotalActors = 0;
                    perfTotalIdChanges = 0;
                    perfTotalStored = 0;
                }
            }
            gReplayFactory.update();

            if (replayTest.active) {
                ++replayTest.tick;
                if (replayTest.tick >= 300) {
                    gReplayRecorder.stopRecording();
                    const std::string path =
                        generateReplayExportPath();
                    const bool exported =
                        gReplayRecorder.exportToJSON(path);
                    replayTest.active = false;
                    if (!exported) {
                        Terminal::instance().addLog(
                            "[REPLAY TEST] Replay export failed");
                    } else {
#ifndef NDEBUG
                        // Dev-only replay validation (spawns a python helper).
                        const std::string absolutePath =
                            std::filesystem::absolute(path).string();
                        const std::string command =
                            "python devscripts/replay-validation-runner.py "
                            "--replay \"" + absolutePath + "\"";
                        mimita::game::runDetached([command, absolutePath]() {
                            printf(
                                "[REPLAY TEST] Starting validation for %s\n",
                                absolutePath.c_str());
                            const int result =
                                std::system(command.c_str());
                            printf(
                                "[REPLAY TEST] Validation process exit=%d\n",
                                result);
                        }, "replay-validation");
                        Terminal::instance().addLog(
                            "[REPLAY TEST] Replay exported; "
                            "headless validation started");
#else
                        Terminal::instance().addLog(
                            "[REPLAY TEST] Replay exported");
#endif
                    }
                    Terminal::instance().execute("replay.record");
                }
            }
        }

        simClock.consume();
        simTicksRun++;
    }
    ModuleHost::instance().endFixedTick();
    } // Perf::ScopedTimer Simulation

    // Presentation-only interpolation between the last two fixed animation
    // samples. Gameplay (collision, damage, hitboxes) still uses the fixed-tick
    // authoritative transform.
    setAnimationRenderAlpha((float)simClock.alpha());

    // Camera presentation step probe (issue-7c963343e9bf). The local camera is
    // anchored to the fixed-tick player position, so a render frame can present
    // the same camera position several times per tick. Count how many distinct
    // camera positions occur per second against the frame count: ~frames/60
    // means the view is stepping at the tick rate, ~frames means it is
    // continuous. Measurement only.
    {
        static std::uint64_t sProbeWindowMs = 0;
        static glm::vec3 sLastProbeCam{0.0f};
        static bool sHasProbeCam = false;
        static std::uint32_t sProbeFrames = 0;
        static std::uint32_t sProbeDistinct = 0;
        static float sProbeMinDelta = 1.0e9f;
        static float sProbeMaxDelta = 0.0f;
        const std::uint64_t nowProbeMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (sProbeWindowMs == 0)
            sProbeWindowMs = nowProbeMs;
        const glm::vec3 camNow = THE_CAMERA.pos;
        if (sHasProbeCam) {
            const float delta = glm::length(camNow - sLastProbeCam);
            if (delta > 1.0e-4f) {
                ++sProbeDistinct;
                sProbeMinDelta = std::min(sProbeMinDelta, delta);
                sProbeMaxDelta = std::max(sProbeMaxDelta, delta);
            }
        }
        sLastProbeCam = camNow;
        sHasProbeCam = true;
        ++sProbeFrames;
        if (nowProbeMs - sProbeWindowMs >= 1000) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "camera.render.step_probe", "local_camera",
                "distinct camera positions per rendered frame window", 0,
                {{"frames", sProbeFrames},
                 {"distinct_positions", sProbeDistinct},
                 {"distinct_ratio", sProbeFrames
                      ? (float)sProbeDistinct / (float)sProbeFrames : 0.0f},
                 {"alpha", animationRenderAlpha()},
                 {"min_step_m", sProbeMinDelta > 1.0e8f ? 0.0f : sProbeMinDelta},
                 {"max_step_m", sProbeMaxDelta},
                 {"window_ms", (double)(nowProbeMs - sProbeWindowMs)}});
            sProbeWindowMs = nowProbeMs;
            sProbeFrames = 0;
            sProbeDistinct = 0;
            sProbeMinDelta = 1.0e9f;
            sProbeMaxDelta = 0.0f;
        }
    }

    // Config polling — once per rendered frame, not per simulation tick.
    // These do filesystem stat() calls; running them inside the catch-up loop
    // would multiply their cost by the number of catch-up ticks.
    GuiLayoutManager::instance().pollReload();
    KillfeedConfig::instance().pollReload();
    KillfeedManager::instance().setMode(KillfeedConfig::instance().data().mode);
    LightingConfig::instance().pollReload();
    ShadowConfig::instance().pollReload();
    pollVoidDeathConfig();
    pollHitmarkerAudioConfig();
    pollReplayExportConfig();
    pollOutroConfig();
    pollReplayHitmarkerConfig();

    ProcessNpcSpawnCommands(npcSystem, camera, world, player);
    ProcessNpcTrainingSpawnCommands(npcSystem, camera, world, player);
}
