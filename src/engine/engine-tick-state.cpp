#include "replay/replay-factory.h"
#include "network/server-listen-state.h"
#include "gui/hud/chat-bubble.h"
#include "combat/weapon-viewmodel.h"
#include "combat/weapon-system.h"
#include "engine/engine-tick-state.h"
#include "npc/npc.h"
#include "game/window-bridge-module.h"
#include "input/input-router.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include "gui/menus/pause-menu.h"
#include <algorithm>
#include <cstdio>
#include <process.h>
#include <random>
#include <GLFW/glfw3.h>
#include "world/world.h"
#include "world/world-render.h"
#include "network/server-browser.h"
#include "world/world-gltf-loader.h"
#include "audio/audio.h"
#include "audio/music-manager.h"
#include "gui/gui-main.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/duel-config-menu.h"
#include "game/duel.h"
#include "game/gamemode-manager.h"
#include "game/spawn-utils.h"
#include "game/spawn-override.h"
#include "duel/duel-queue.h"
#include "network/multiplayer-context.h"
#include "network/network-events.h"
#include "network/net_common.h"
#include "network/net_mode.h"
#include "network/server.h"
#include "input/mouse-lock.h"
#include "input/input-commands.h"
#include "profile/local-profile-system.h"
#include "auth/auth-system.h"
#include "devtools/terminal.h"
#include "devtools/dev-overlay.h"
#include "devtools/dev-npc-selection.h"
#include "notifications/notifications.h"
#include "gui/password-popup.h"
#include "mapeditor/map-editor.h"
#include "mapeditor/map-editor-projects.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;

void engineTickState(Engine& engine, float dt)
{
    // Drive the duels queue (matchmaking poll, connect, sandbox practice).
    DuelQueue::instance().update(dt);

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

    // Death is a gameplay boundary. Never keep the editor camera on a dead
    // player; restore the normal player camera and mouse capture.
    if (player.dead && MapEditor::instance().active())
        MapEditor::instance().setActive(false);

    // Log gameState during export subprocess (first 5 ticks)
    if (isReplayExportActive()) {
        static int sExportStateLogCount = 0;
        if (sExportStateLogCount < 5) {
            Debug::warn(Debug::Category::Replay,
                "[STATE] export gameState=%d worldLoaded=%d activeMapPath='%s'\n",
                (int)gameState, (int)worldLoaded, activeMapPath.c_str());
            sExportStateLogCount++;
        }
    }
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

    // Spawn-flash decay owner. This runs every render frame regardless of
    // freecam, death, or whether fixed-tick simulation ran, so the fullscreen
    // spawn-flash quad (and the on-body flash shader) can never stick. It used
    // to decrement inside simulateTick, which is skipped while a spectator
    // freecam is active; a dead spectator whose flash was still > 0 therefore
    // stayed black except for actors and HUD. 60 units/sec preserves the old
    // one-per-fixed-tick duration (10 units ~= 0.17s).
    if (player.spawnFlashTimer > 0.0f)
        player.spawnFlashTimer = std::max(0.0f, player.spawnFlashTimer - dt * 60.0f);
    if (player.darkbangTimer > 0.0f) {
        player.darkbangTimer = std::max(0.0f, player.darkbangTimer - dt);
        if (player.darkbangTimer <= 0.0f)
            player.darkbangIntensity = 0.0f;
    }
    // Darkbang ducks all other sounds while its screen effect is active.
    setGlobalDuck(1.0f - 0.85f *
        std::clamp(player.darkbangIntensity, 0.0f, 1.0f));

    static GameState prevState = GAME_MENU;
    static bool npcsSpawned = false;
    static std::mt19937 rng(std::random_device{}());
    static std::uniform_int_distribution<size_t> dist(0, 0);
    // static const std::string defaultMapPath =
    //     "assets/maps/mimita-aabb-only-interior-small-v4.glb";
    // 9 5 2026 setting bc no wifi makes it suck 
    static const std::string defaultMapPath =
        "assets/maps/dust2cyberiav4.glb";

    if (gameState != prevState)
    {
        printf("[MAIN] gameState changed %d -> %d\n", (int)prevState, (int)gameState);
        if (isReplayExportActive()) {
            Debug::warn(Debug::Category::Replay,
                "[STATE] gameState CHANGED during export: %d -> %d\n",
                (int)prevState, (int)gameState);
        }
        if (gameState == GAME_PLAYING) {
            MusicManager::instance().enterGameMode();
        } else {
            MusicManager::instance().enterMenuMode();
            if (MapEditor::instance().playtestActive())
                MapEditor::instance().returnFromPlayTest(false);
            clearCurrentWorldProject();
        }
        if (gameState == GAME_PLAYING)
        {
            SandboxMapSelection sandboxSelection =
                getPendingSandboxMapSelection();
            if (sandboxSelection.shouldStart)
            {
                clearCurrentWorldProject();
                const std::string selectedPath = sandboxSelection.mapPath;
                clearPendingSandboxMapSelection();
                printf("[SANDBOX MAP] selected path=%s\n", selectedPath.c_str());

                if (!loadWorldFromGLB(world, selectedPath.c_str()))
                {
                    const std::string message =
                        "Failed to load: " + selectedPath;
                    printf("[SANDBOX MAP ERROR] %s\n", message.c_str());
                    reportSandboxMapLoadResult(message, false);
                    gameState = GAME_MENU;
                }
                else
                {
                    activeMapPath = selectedPath;
                    worldLoaded = true;
                    npcSystem.destroyAll();
                    npcsSpawned = false;
                    player.reset();
                    player.username = AuthSystem::instance().displayName();

                    glm::vec3 overridePos;
                    if (tryGetSpawnOverride(overridePos)) {
                        player.pos = overridePos;
                        player.respawnPosition = overridePos;
                        Debug::log(Debug::Category::General, "[SANDBOX SPAWN] override active at (%.1f %.1f %.1f)\n",
                                   overridePos.x, overridePos.y, overridePos.z);
                    } else if (!world.spawnPoints.empty())
                    {
                        std::uniform_int_distribution<size_t> dist(0, world.spawnPoints.size() - 1);
                        world.selectedSpawnIndex = (int)dist(rng);
                        const SpawnPoint& spawn = world.spawnPoints[world.selectedSpawnIndex];
                        const glm::vec3 safe = resolveSafeStandingSpawn(
                            world, spawn.position,
                            0.65f * player.sizeScale, 3.5f * player.sizeScale);
                        player.pos = safe;
                        player.respawnPosition = safe;
                        printf("[SANDBOX SPAWN] selected index=%d name=%s requested=(%.3f %.3f %.3f) safe=(%.3f %.3f %.3f)\n",
                               world.selectedSpawnIndex, spawn.tag.c_str(), spawn.position.x,
                               spawn.position.y, spawn.position.z, safe.x, safe.y, safe.z);
                    }
                    else
                    {
                        world.selectedSpawnIndex = -1;
                        const glm::vec3 fallback = resolveSafeStandingSpawn(
                            world, FALLBACK_SPAWN_POS,
                            0.65f * player.sizeScale, 3.5f * player.sizeScale);
                        player.pos = fallback;
                        player.respawnPosition = fallback;
                        printf("[SANDBOX SPAWN WARNING] no GLB spawns; fallback=(%.1f %.1f %.1f)\n",
                               fallback.x, fallback.y, fallback.z);
                    }

                    reportSandboxMapLoadResult(
                        "Loaded: " + selectedPath, true);
                    printf("[SANDBOX MAP] load success path=%s spawns=%zu\n",
                           activeMapPath.c_str(), world.spawnPoints.size());

                    // Start a local-only server for sandbox mode
                    MimitaNet::ServerLaunchSettings s;
                    s.startLocalServer = true;
                    s.mapName = MimitaNet::normalizeMapId(activeMapPath);
                    s.resolvedMapPath = activeMapPath;
                    s.startupNpcsEnabled = true;
                    s.startupNpcCount = 3;
                    MimitaNet::ListenServerState* ls = getListenServerState();
                    if (ls && !ls->active) {
                        if (MimitaNet::startListenServer(*ls, MimitaNet::DEFAULT_PORT, "", "", &s)) {
                            printf("[SANDBOX] local server started code=%s\n", ls->serverCode.c_str());
                            // Connect client to local server
                            if (MimitaNet::mpInit(mpContext, "127.0.0.1:" + std::to_string(MimitaNet::DEFAULT_PORT),
                                                  AuthSystem::instance().displayName())) {
                                printf("[SANDBOX] connected to local server\n");
                            } else {
                                printf("[SANDBOX] WARNING: failed to connect to local server\n");
                            }
                        } else {
                            printf("[SANDBOX] WARNING: failed to start local server\n");
                        }
                    }
                }
            }

            // TODO-DELETE (single-player): the local default-world fallback runs
            // gameplay with no authoritative server. Every session must connect
            // to a server instead of loading a local world.
            if (gameState == GAME_PLAYING && !worldLoaded && !mpContext.active)
            {
                printf("[MAIN] PLAY requested without sandbox selection; loading default world\n");
                if (loadWorldFromGLB(world, defaultMapPath.c_str()))
                {
                    worldLoaded = true;
                    activeMapPath = defaultMapPath;
                }
                else
                {
                    printf("[MAIN ERROR] default world failed to load: %s\n",
                           defaultMapPath.c_str());
                    gameState = GAME_MENU;
                }
            }

            {
                DuelConfigResult dcr = getPendingDuelConfig();
                if (dcr.startDuel) {
                    DuelConfig cfg;
                    cfg.numNpcs = dcr.numNpcs;
                    cfg.killsToWin = dcr.killsToWin;
                    cfg.duelLengthSeconds = dcr.duelLengthSeconds;
                    cfg.npcDifficulty = dcr.npcDifficulty;
                    cfg.enabled = true;
                    // Local/offline duel only. Network duels are controlled by DuelQueue + server DuelStatePacket.
                    // TODO-DELETE (single-player): remove the offline DuelManager start.
                    gDuelManager.start(cfg, player, npcSystem, world);
                    activeMapPath = cfg.mapPath;
                    worldLoaded = !world.render().mesh.verts.empty();
                    clearPendingDuelConfig();
                    gGamemodeManager.stop();
                }
            }
            {
                BombTagConfigResult bcr = getPendingBombTagConfig();
                if (bcr.start) {
                    gDuelManager.stopDuel();
                    // Local bomb tag config menu is deprecated.
                    // Bomb Tag is now server-authoritative via community server browser.
                    // The config result is ignored; bomb tag starts via server mode selection.
                    clearPendingBombTagConfig();
                }
            }
        }
        if (gameState != prevState)
        {
            if (gameState == GAME_PLAYING && worldLoaded &&
                !gReplayRecorder.isRecording() && gExportConfig.autoRecord) {
                Terminal::instance().execute("replay.record");
                Terminal::instance().addLog(
                    "[REPLAY] 60 second ring buffer active");
            }
            // Local/offline duel only for DuelManager; also check DuelQueue for network duels.
            bool duelMatchOver = gDuelManager.phase() == DuelPhase::MatchEnd ||
                DuelQueue::instance().matchOver();
            mimita::game::hostSetCursorMode(
                gameState == GAME_PLAYING && !Terminal::instance().isOpen() && !isChatOpen() && !PauseMenu::isOpen() && !duelMatchOver && MouseLock::locked()
                    ? 2 : 0);
        }
        else
        {
            mimita::game::hostSetCursorMode(0);
        }
        prevState = gameState;
    }

            CreatorProjectLaunch creatorLaunch = takeCreatorProjectLaunch();
            if (creatorLaunch.shouldStart)
            {
                const std::string projectId = creatorLaunch.projectId;
                const std::string workingPath = creatorLaunch.workingPath;
                const std::string basePath =
                    creatorLaunch.baseMapPath.empty()
                        ? std::string("assets/maps/arena1.glb")
                        : creatorLaunch.baseMapPath;
                activateWorldProject(projectId, workingPath, basePath);
                // Edit Mode is a local authoring session. Leave any joined or
                // hosted network session so client/server map identity cannot
                // diverge from the project document being edited.
                if (MapEditor::instance().playtestActive())
                    MapEditor::instance().returnFromPlayTest(false);
                if (mpContext.active)
                    MimitaNet::mpShutdown(mpContext);
                if (MimitaNet::ListenServerState* listen = getListenServerState()) {
                    if (listen->active)
                        MimitaNet::stopListenServer(*listen);
                }
                const bool configOk = !projectId.empty() &&
                    MapConfigRegistry::instance().loadFromFile(
                        projectId, workingPath);
                const bool worldOk = configOk &&
                    loadWorldFromGLB(world, basePath.c_str(), projectId);
                bool editorActive = false;
                if (worldOk)
                {
                    activeMapPath = "assets/maps/" + projectId + ".glb";
                    worldLoaded = true;
                    npcSystem.destroyAll();
                    npcsSpawned = false;
                    player.reset();
                    player.username = AuthSystem::instance().displayName();
                    if (!world.spawnPoints.empty())
                    {
                        const glm::vec3 spawn =
                            world.spawnPoints.front().position;
                        player.pos = spawn;
                        player.respawnPosition = spawn;
                    }
                    editorActive = MapEditor::instance().setActive(true);
                }
                else
                {
                    gameState = GAME_MENU;
                }
                const std::string action = creatorLaunch.action.empty()
                    ? std::string("create") : creatorLaunch.action;
                bool playtestStarted = false;
                if (worldOk && editorActive && creatorLaunch.playtest)
                    playtestStarted = MapEditor::instance().playTest(
                        creatorLaunch.action == "host_public");
                const bool applied = worldOk && editorActive &&
                    (!creatorLaunch.playtest || playtestStarted);
                const uint64_t projectRevision =
                    MapConfigRegistry::instance().savedRevision();
                if (action == "create")
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World,
                        applied ? StructuredLevel::Important
                                : StructuredLevel::Errors,
                        "map-editor.create.applied", projectId,
                        applied
                            ? "new project map loaded and map editor activated"
                            : "project map load or editor activation failed",
                        0,
                        {{"project_id", projectId},
                         {"map_id", projectId},
                         {"working_path", workingPath},
                         {"initial_version", creatorLaunch.initialVersion},
                         {"manifest_hash", creatorLaunch.manifestHash},
                         {"base_map_path", basePath},
                         {"world_loaded", worldOk},
                         {"editor_active", editorActive},
                         {"floor_id", creatorLaunch.floorId},
                         {"spawn_id", creatorLaunch.spawnId},
                         {"result", applied ? "applied" : "failed"}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                else
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World,
                        applied ? StructuredLevel::Important
                                : StructuredLevel::Errors,
                        "creator.project.action.applied", projectId,
                        applied
                            ? "saved creation opened from My Creations"
                            : "saved creation could not be opened",
                        0,
                        {{"project_id", projectId},
                         {"project_revision", projectRevision},
                         {"action", action},
                         {"map_id", projectId},
                         {"mode_id", "sandbox"},
                         {"run_id", StructuredLogger::instance().runId()},
                         {"pid", static_cast<long long>(_getpid())},
                         {"world_loaded", worldOk},
                         {"editor_active", MapEditor::instance().active()},
                         {"playtest_started", playtestStarted},
                         {"result", applied ? "applied" : "failed"}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }



    {
            MultiplayerConnectInfo mci = getPendingMultiplayerConnect();
            if (mci.shouldConnect) {
                const uint64_t dispatchNowMs = MimitaNet::nowMs();
                const uint64_t dispatchDelayMs = mci.activatedMs && dispatchNowMs >= mci.activatedMs
                    ? dispatchNowMs - mci.activatedMs : 0;
                mpContext.joinRequestId = mci.joinRequestId;
                mpContext.joinNoticeId = mci.noticeId;
                mpContext.joinSource = mci.source;
                mpContext.joinActivatedMs = mci.activatedMs;
                mpContext.joinRequestedMs = dispatchNowMs;
                mpContext.playableEmitted = false;
                mpContext.spawnAppliedSnapshotBaseline = 0;
                {
                    using namespace MimitaNet;
                    NetworkEvents::Context context;
                    context.connectionId = mpContext.connectionAttemptId;
                    context.playerId = mpContext.localPlayerId;
                    context.role = "client";
                    context.transport = mci.directAddress.empty() ? "ice" : "udp";
                    context.serverAddress = mci.directAddress;
                    context.roomCode = mci.roomCode;
                    NetworkEvents::emit(
                        context, "network.client.connect.requested", "requested",
                        "ok", "queued_connect", "network.client.connect.preflight",
                        0,
                        nlohmann::json{{"join_request_id", mci.joinRequestId},
                                       {"notice_id", mci.noticeId},
                                       {"source", mci.source},
                                       {"server_name", mci.serverName},
                                       {"map", mci.mapName},
                                       {"player_name", mci.playerName},
                                       {"password_protected", mci.passwordProtected},
                                       {"dispatch_delay_ms", dispatchDelayMs}},
                        __FILE__, __LINE__, __func__);
                    NetworkEvents::emit(
                        context, "network.client.connect.preflight", "validated",
                        worldLoaded ? "ok" : "degraded",
                        worldLoaded ? "preflight_ready" : "map_not_loaded",
                        "network.client.transport.open", 0,
                        nlohmann::json{{"join_request_id", mci.joinRequestId},
                                       {"notice_id", mci.noticeId},
                                       {"map", mci.mapName},
                                       {"world_loaded", worldLoaded}},
                        __FILE__, __LINE__, __func__);
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.client.pending-connect-dispatched", mci.joinRequestId,
                    "consuming queued multiplayer connection request", 0,
                    {{"join_request_id", mci.joinRequestId},
                     {"notice_id", mci.noticeId},
                     {"source", mci.source},
                     {"dispatch_delay_ms", dispatchDelayMs},
                     {"direct_address", mci.directAddress},
                     {"room_code", mci.roomCode},
                     {"map", mci.mapName},
                     {"game_state", static_cast<int>(gameState)}},
                    __FILE__, __LINE__, __func__);
                // Load the requested session map before connecting. Keeping a
                // stale menu/practice map until Welcome makes the connection
                // screen show one map and the live game show another.
                std::string requestedMapPath = defaultMapPath;
                if (!mci.mapName.empty())
                    requestedMapPath = "assets/maps/" + mci.mapName + ".glb";
                const bool requestedMapLoaded =
                    worldLoaded && !mci.mapName.empty() &&
                    MimitaNet::mapIdsReferToSameMap(activeMapPath, mci.mapName);
                if (!worldLoaded || (!mci.mapName.empty() && !requestedMapLoaded))
                {
                    const std::string oldMap = activeMapPath;
                    const uint64_t mapLoadStartedMs = MimitaNet::nowMs();
                    const bool requestedMapLoadOk =
                        loadWorldFromGLB(world, requestedMapPath.c_str());
                    const uint64_t mapLoadElapsedMs =
                        MimitaNet::nowMs() - mapLoadStartedMs;
                    MimitaNet::mpLogConnectStage(mpContext, "map_load",
                        requestedMapLoadOk ? "ok" : "failed", mapLoadElapsedMs, 0,
                        requestedMapLoadOk ? "" : "map_load_failed",
                        "loaded requested join map");
                    if (requestedMapLoadOk)
                    {
                        activeMapPath = requestedMapPath;
                        worldLoaded = true;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network, StructuredLevel::Important,
                            "network.client.requested-map-loaded", "",
                            "loaded requested join map before connecting",
                            mpContext.tick,
                            {{"requested_map", mci.mapName},
                             {"previous_map_path", oldMap},
                             {"loaded_map_path", requestedMapPath},
                             {"duration_ms", mapLoadElapsedMs},
                             {"map_fetch_ms", 0},
                             {"map_load_ms", mapLoadElapsedMs},
                             {"join_request_id", mci.joinRequestId},
                             {"notice_id", mci.noticeId}},
                            __FILE__, __LINE__, __func__);
                        Debug::log(Debug::Category::Networking,
                                   "[MAIN NET] loaded requested map for connecting path=%s\n",
                                   requestedMapPath.c_str());
                        // The old server's actors belong to the old world. Clear
                        // them before the connection can render the new map so
                        // stale NPCs cannot walk on invisible/foreign geometry.
                        mpClearRemoteWorldState(mpContext, "requested-map-loaded");
                    }
                    else
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network, StructuredLevel::Errors,
                            "network.client.requested-map-load-failed", "",
                            "requested join map failed to load before connecting",
                            mpContext.tick,
                            {{"requested_map", mci.mapName},
                             {"requested_map_path", requestedMapPath},
                             {"previous_map_path", oldMap},
                             {"duration_ms", mapLoadElapsedMs}},
                            __FILE__, __LINE__, __func__);
                    }
                }
                else
                {
                    Debug::log(Debug::Category::Networking,
                               "[MAIN NET] requested map already active=%s\n",
                               activeMapPath.c_str());
                }

                player.username = mci.playerName.empty()
                    ? AuthSystem::instance().displayName()
                    : mci.playerName;
                player.reset();
                // 7 22 2026 1227 attempting fix
                // no more local host

                if (!mci.directAddress.empty())
                {
                    if (!mci.password.empty())
                        mpContext.serverPassword = mci.password;
                    Debug::log(
                        Debug::Category::Networking,
                        "[DIRECT JOIN START] address=%s\n",
                        mci.directAddress.c_str());

                    const bool connectionStarted = MimitaNet::mpInit(
                        mpContext,
                        mci.directAddress,
                        player.username);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network,
                        connectionStarted ? StructuredLevel::Important
                                          : StructuredLevel::Errors,
                        "network.client.direct-connect-started", "",
                        connectionStarted
                            ? "direct UDP connection initialized"
                            : "direct UDP connection initialization failed",
                        mpContext.tick,
                        {{"address", mci.directAddress},
                         {"map", mci.mapName},
                         {"started", connectionStarted}},
                        __FILE__, __LINE__, __func__);
                    if (connectionStarted)
                    {
                        Debug::log(
                            Debug::Category::Networking,
                            "[CONNECT STARTED] address=%s room=%s\n",
                            mci.directAddress.c_str(),
                            mci.roomCode.c_str());
                    }
                    else
                    {
                        Debug::warn(
                            Debug::Category::Networking,
                            "[CONNECT FAILED] address=%s room=%s reason=start-failed\n",
                            mci.directAddress.c_str(),
                            mci.roomCode.c_str());
                    }
                }
                else if (mci.roomCode.empty())
                {
                    Debug::warn(
                        Debug::Category::Networking,
                        "[ROOM JOIN FAILED] reason=empty-room-code\n");
                }
                else
                {
                    mpContext.currentRoomCode = mci.roomCode;
                    mpContext.serverName = mci.serverName;
                    if (mci.passwordProtected && mci.password.empty()) {
                        PasswordPopup::open(mci.roomCode, mci.serverName);
                        clearPendingMultiplayerConnect();
                        return;
                    }
                    if (!mci.password.empty())
                        mpContext.serverPassword = mci.password;

                    Debug::log(
                        Debug::Category::Networking,
                        "[ROOM JOIN START] room=%s\n",
                        mci.roomCode.c_str());

                    // Async ICE connect: returns immediately, runs on a
                    // background thread, and is polled in mpTick. The game
                    // never blocks during ICE negotiation.
                    const bool started = MimitaNet::mpIceConnectStart(
                        mpContext,
                        mci.roomCode,
                        player.username);
                    if (!started) {
                        NotificationSystem::instance().pushCritical(
                            "Server join failed",
                            "Could not start joining " +
                                (mci.serverName.empty() ? mci.roomCode : mci.serverName) +
                                ".", 240);
                    }
                }

                {
                    NotificationSystem::Action cancelAction;
                    cancelAction.type = NotificationSystem::ActionType::Callback;
                    cancelAction.id = "cancel_join";
                    cancelAction.noticeId = mci.noticeId;
                    cancelAction.label = "CANCEL";
                    cancelAction.payload = mci.roomCode;
                    cancelAction.callback = [noticeId = mci.noticeId] {
                        MimitaNet::serverBrowserDismissNotice(noticeId);
                        cancelPendingServerJoin("user_cancel");
                    };
                    NotificationSystem::instance().pushImportantAction(
                        "Server join",
                        "Connecting to " +
                            (mci.serverName.empty() ? mci.roomCode : mci.serverName) + "...",
                        300, cancelAction, true);
                }
                clearPendingMultiplayerConnect();
                }
    }


    {
        static DuelPhase prevDuelPhase = DuelPhase::Off;
        if (gDuelManager.phase() != prevDuelPhase) {
            bool enteredMatchEnd = gDuelManager.phase() == DuelPhase::MatchEnd;
            if (enteredMatchEnd && gDuelManager.endState() == DuelEndState::None) {
                gDuelManager.matchEndTick = gReplayRecorder.currentTick();
                if (!gReplayRecorder.isRecording())
                    Terminal::instance().execute("replay.record");
                setReplayCaptureEnabled(true);
                Debug::log(Debug::Category::Duel, "[DUEL FLOW] VictoryScreen start (3s)");
                Debug::log(Debug::Category::Duel, "[FINAL KILL] detected tick=%u winner=%s",
                    gDuelManager.matchEndTick,
                    gDuelManager.matchWinner() == DuelTeam::Player ? "PLAYER" : "NPC");
                Debug::log(Debug::Category::Duel, "[FINAL KILL] recording aftermath for 5s (endTick=%u)", gDuelManager.matchEndTick);
            }
            prevDuelPhase = gDuelManager.phase();
            // Local/offline duel only for DuelManager; also check DuelQueue for network duels.
            bool duelMatchOver = gDuelManager.phase() == DuelPhase::MatchEnd ||
                DuelQueue::instance().matchOver();
            mimita::game::hostSetCursorMode(
                gameState == GAME_PLAYING && !Terminal::instance().isOpen() && !isChatOpen() && !PauseMenu::isOpen() && !duelMatchOver && MouseLock::locked()
                    ? 2 : 0);
        }
    }

    DevOverlay::instance().update(dt);
    NpcSelectionManager::instance().update();

    static bool gravePrev = false;
    bool graveDown = InputRouter::keyDown(GLFW_KEY_GRAVE_ACCENT);
    if (!InputRouter::hasHostKeys() && !PauseMenu::isOpen() &&
        graveDown && !gravePrev) {
        Terminal::instance().toggle();
        // Local/offline duel only for DuelManager; also check DuelQueue for network duels.
        bool duelMatchOver = gDuelManager.phase() == DuelPhase::MatchEnd ||
            DuelQueue::instance().matchOver();
        mimita::game::hostSetCursorMode(
            Terminal::instance().isOpen() || isChatOpen() ? 0 :
            (gameState == GAME_PLAYING && !duelMatchOver && MouseLock::locked() ? 2 : 0));
    }
    gravePrev = graveDown;

    // Backslash is the instant collision-investigation bookmark shortcut.
    // It runs the same terminal command as typing `bookmark`, so the command
    // and shortcut share one capture point and one JSONL event owner.
    static bool bookmarkPrev = false;
    bool bookmarkDown = InputRouter::keyDown(GLFW_KEY_BACKSLASH);
    if (!PauseMenu::isOpen() && !Terminal::instance().isOpen() &&
        !isChatOpen() &&
        InputCommandSystem::instance().isKeyboardEnabled() &&
        bookmarkDown && !bookmarkPrev) {
        Terminal::instance().execute("bookmark");
    }
    bookmarkPrev = bookmarkDown;
}
