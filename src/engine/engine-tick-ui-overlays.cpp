// 08 16 2026, 01 35
#include "game/window-bridge-module.h"
/* purpose
* Renders gameplay UI overlays such as pause state, player list, and network debug panels.
* Uses active engine, multiplayer, and replay state to draw lightweight HUD overlays.
* Applies compact VIP appearance to multiplayer player-list names.
* DOES NOT own network packet parsing, entitlement verification, or menu routing.
* DOES NOT mutate gameplay state except explicit overlay button actions.
* DOES NOT load full VIP presets or website badge image assets.
*/

#include "engine/engine-tick-ui.h"
#include "game/resident-state-module.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include <cstdio>
#include <cctype>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <windows.h>
#include <GLFW/glfw3.h>
#include "camera.h"
#include "entities/player.h"
#include "world/world.h"
#include "effects/effect-part.h"
#include "npc/npc.h"
#include "combat/weapon-system.h"
#include "combat/weapon-registry.h"
#include "combat/death-system.h"
#include "effects/effect-part.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "replay/replay-export-ui.h"
#include "replay/replay-factory.h"
#include "gui/ui-system.h"
#include "vip/vip-name-render.h"
#include "gui/gui-layout.h"
#include "gui/gui-layout.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "gui/hud/chat-bubble.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "physics/physical-entity.h"
#include "gui/gui-editor.h"
#include "competitive/competitive-match.h"
#include "competitive/competitive-ui.h"
#include "audio/audio.h"
#include "audio/music-manager.h"
#include "gamemode/gamemode.h"
#include "gamemode/map-config.h"
#include "network/multiplayer-context.h"
#include "game/resident-state-module.h"
#include "vehicles/vehicle-render.h"
#include "gui/gui-main.h"
#include "game/game-state.h"
#include "notifications/notifications.h"
#include "gui/hud/reward-popup.h"
#include "duel/duel-queue.h"
#include "network/community-match-client.h"
#include "luau/luau-script-host.h"
#include "gamemode/map-config.h"
#include "input/mouse-lock.h"
#include "ui/hitmarker.h"
#include "crosshair/crosshair-render.h"
#include "crosshair/crosshair-config.h"
#include "devtools/dev-config.h"
#include "devtools/dev-npc-selection.h"
#include "devtools/dev-overlay.h"
#include "perf/perf.h"
#include "video/frame-pacer.h"
#include "shadow/shadow-config.h"
#include "shadow/shadow-render.h"
#include "render/post-fx.h"
#include "render/lighting-config.h"
#include "audio/music-manager.h"
#include "game/duel.h"
#include "game/gamemode-manager.h"
#include "game/game-state.h"
#include "duel/duel-ui.h"
#include "network/multiplayer-context.h"
#include "gui/menus/online-menu.h"
#include "update/update-client.h"

#include "debug/debug-log.h"
#include "config/player-settings.h"
#include "npc/npc-combat.h"
#include "network/server.h"
#include "network/server-gamemode.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;

void engineTickUIOverlays(Engine& engine, float dt, bool worldPassRan)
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
    bool& freecamEnabled = FREECAM_ENABLED;
    auto& replayActorModels = REPLAY_ACTOR_MODELS;
    auto& mpContext = MP_CONTEXT;
    auto& gReplayRecorder = REPLAY_RECORDER;
    auto& gReplayPlayer = REPLAY_PLAYER;
    auto& gReplayBrowser = REPLAY_BROWSER;
    auto& gReplayTimeline = REPLAY_TIMELINE;

    const bool replayPlaybackActive = gReplayPlayer.isPlaying();
    GuiLayout& hudLayout = GuiLayoutManager::instance().getLayout("config/gui/hud.json");

    if (gDuelManager.phase() == DuelPhase::MatchEnd &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showDuelDebug()))
    {
        const char* stateName = "None";
        switch (gDuelManager.endState()) {
        case DuelEndState::None:          stateName = "None"; break;
        case DuelEndState::VictoryScreen: stateName = "VictoryScreen"; break;
        case DuelEndState::Countdown:     stateName = "Countdown"; break;
        case DuelEndState::FinalKillReplay: stateName = "FinalKillReplay"; break;
        case DuelEndState::ReplayMenu:    stateName = "ReplayMenu"; break;
        }
        float y = 20.0f;
        char buf[128];
        snprintf(buf, sizeof(buf), "DUEL STATE: %s", stateName);
        uiDrawText(buf, 24, y, 0.35f, {0.3f, 1.0f, 0.3f, 1.0f}); y += 20.0f;
        snprintf(buf, sizeof(buf), "ReplayReady: %d", (int)gDuelManager.isReplayReady());
        uiDrawText(buf, 24, y, 0.35f, {1.0f, 1.0f, 1.0f, 1.0f}); y += 18.0f;
        snprintf(buf, sizeof(buf), "ReplayLoaded: %s", gReplayPlayer.totalTicks() > 0 ? "YES" : "NO");
        uiDrawText(buf, 24, y, 0.35f, {1.0f, 1.0f, 1.0f, 1.0f}); y += 18.0f;
        snprintf(buf, sizeof(buf), "ReplayPlaying: %d", (int)gReplayPlayer.isPlaying());
        uiDrawText(buf, 24, y, 0.35f, {1.0f, 1.0f, 1.0f, 1.0f}); y += 18.0f;
        snprintf(buf, sizeof(buf), "CurrentReplayTick: %u/%u", gReplayPlayer.currentTick(), gReplayPlayer.totalTicks());
        uiDrawText(buf, 24, y, 0.35f, {1.0f, 1.0f, 1.0f, 1.0f}); y += 18.0f;
        const ReplayExportJob& job = getReplayExportJob();
        const char* exportState = "Idle";
        switch (job.state) {
        case ReplayExportJob::Idle:      exportState = "Idle"; break;
        case ReplayExportJob::Capturing: exportState = "Capturing"; break;
        case ReplayExportJob::Encoding:  exportState = "Encoding"; break;
        case ReplayExportJob::Done:      exportState = "Done"; break;
        case ReplayExportJob::Failed:    exportState = "Failed"; break;
        }
        snprintf(buf, sizeof(buf), "ExportInProgress: %s", exportState);
        uiDrawText(buf, 24, y, 0.35f, {1.0f, 1.0f, 1.0f, 1.0f}); y += 18.0f;
        snprintf(buf, sizeof(buf), "ReplayPath: %s", gDuelManager.finalKillReplayPath.c_str());
        uiDrawText(buf, 24, y, 0.30f, {0.8f, 0.8f, 0.8f, 1.0f});
    }
    if (gDuelManager.endState() == DuelEndState::FinalKillReplay) {
        float elapsed = gReplayPlayer.totalTicks() > 0
            ? (float)gReplayPlayer.currentTick() / 60.0f
            : 0.0f;
        float factor = 1.0f;
        if (elapsed < 2.0f) {
            factor = 0.15f;
        } else if (elapsed < 3.5f) {
            float p = (elapsed - 2.0f) / 1.5f;
            factor = 0.15f + p * 0.85f;
        }
        gReplayPlayer.setTimescale(factor);
    }

    if (gDuelManager.phase() == DuelPhase::MatchEnd) {
        // Intercept competitive match end immediately to show competitive result screen
        if (isCompetitiveMatchActive())
        {
            gameState = GAME_MENU;
            mimita::game::hostSetCursorMode(0);
            gGuiMenuState = GUI_MENU_COMPETITIVE_RESULT;
            gDuelManager.stopDuel();
            gGamemodeManager.stop();
            npcSystem.destroyAll();
            gReplayPlayer.stopPlayback();
            if (gReplayRecorder.isRecording())
                gReplayRecorder.stopRecording();
        }

        DuelMenuAction action = gDuelManager.renderMatchOverScreen(engine.window());
        if (action == DuelMenuAction::PlayAgain) {
            gDuelManager.restartDuel(player, npcSystem, world);
        } else if (action == DuelMenuAction::ExitToMenu) {
            gReplayPlayer.stopPlayback();
            if (gReplayRecorder.isRecording())
                gReplayRecorder.stopRecording();
            gDuelManager.stopDuel();
            gGamemodeManager.stop();
            npcSystem.destroyAll();
            mimita::game::hostSetCursorMode(0);
            gameState = GAME_MENU;
        } else if (action == DuelMenuAction::SaveReplay) {
            if (!gDuelManager.finalKillReplayPath.empty()) {
                std::string jsonPath = gDuelManager.finalKillReplayPath;
                if (startReplayExport(jsonPath, gExportConfig.exportWidth, gExportConfig.exportHeight)) {
                    DevOverlay::instance().showNotification("Exporting replay in background...", 3.0f);
                } else {
                    DevOverlay::instance().showNotification("Failed to start export.", 5.0f);
                }
            } else {
                DevOverlay::instance().showNotification("Replay not ready yet. Wait for replay to load.", 5.0f);
            }
        }
    } else if (gGamemodeManager.isMatchEnd()) {
        // Community match end — render from replicated state
    } else {
        // Local/offline duel only. Network duels use DuelQueue HUD (renderDuelMatchHud).
        if (gDuelManager.enabled())
            gDuelManager.renderHud();
        // Community match HUD: rendered from server-authoritative replicated state
        if (gGamemodeManager.enabled())
            gGamemodeManager.renderHud();
    }

    if (mpContext.active && mpContext.showPlayerList &&
        !(MimitaNet::CommunityMatchClient::instance().mode() == "tdm" &&
          LuauScriptHost::tdmClientHudReady()) &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showPlayerList()))
    {
        GuiLayout& tabLayout =
            GuiLayoutManager::instance().getLayout("config/gui/tab-leaderboard.json");
        const GuiElement* panelElement = tabLayout.get("panel");
        const GuiElement* titleElement = tabLayout.get("title");
        const GuiElement* headerElement = tabLayout.get("header");
        const GuiElement* rowElement = tabLayout.get("row");
        const GuiElement* localRowElement = tabLayout.get("localRow");
        const GuiElement* npcRowElement = tabLayout.get("npcRow");
        const GuiElement* deadRowElement = tabLayout.get("deadRow");
        const GuiElement* rowStartEl = tabLayout.get("rowStartOffset");
        auto colOffset = [&](const char* id, float fallback) -> float {
            const GuiElement* el = tabLayout.get(id);
            return el ? uiScaleX(el->x) : fallback;
        };
        const float colId    = colOffset("idCol", 10.0f);
        const float colTeam  = colOffset("teamCol", 60.0f);
        const float colState = colOffset("stateCol", 120.0f);
        const float colName  = colOffset("nameCol", 190.0f);
        const float colPing  = colOffset("pingCol", 390.0f);

        static int gPlayerListFrame = 0;
        ++gPlayerListFrame;
        const float listPhase = (float)gPlayerListFrame / 8.0f;
        float listW = (panelElement && panelElement->w > 0.0f)
            ? uiScaleX(panelElement->w) : 420.0f;
        float listX = panelElement ? uiScaleX(panelElement->x)
                                   : uiScreenW() * 0.5f - listW * 0.5f;
        float listY = panelElement ? uiScaleY(panelElement->y) : uiScreenH() * 0.25f;
        const float rowStart = rowStartEl ? uiScaleY(rowStartEl->y) : 8.0f;
        float lineH = rowElement ? uiScaleY(rowElement->h) : 24.0f;
        float headerH = headerElement ? uiScaleY(headerElement->h) + 6.0f : 30.0f;

        size_t totalActors = mpContext.playerRegistry.size() + mpContext.remoteNpcs.size();
        float autoH = headerH + (totalActors + 1) * lineH + 10.0f;
        float listH = (panelElement && panelElement->h > 0.0f)
            ? uiScaleY(panelElement->h) : autoH;

        uiDrawRect({listX, listY, listW, listH},
                   panelElement ? panelElement->getBackgroundColorVec() : glm::vec4(0.0f, 0.0f, 0.0f, 0.85f),
                   "player-list-bg");
        uiDrawRectOutline({listX, listY, listW, listH},
                           panelElement ? panelElement->getOutlineColorVec() : glm::vec4(0.5f, 0.6f, 0.8f, 1.0f),
                           "player-list-border");

        float y = listY + rowStart;
        uiDrawText(titleElement && !titleElement->text.empty() ? titleElement->text.c_str() : "PLAYERS",
                   titleElement ? uiScaleX(titleElement->x) : listX + colId,
                   titleElement ? uiScaleY(titleElement->y) : y,
                   titleElement && titleElement->fontSize > 0.0f ? titleElement->fontSize : 0.36f,
                   titleElement ? titleElement->getTextColorVec() : glm::vec4(0.8f, 0.9f, 1.0f, 1.0f));
        y += headerH;
        uiDrawText(headerElement && !headerElement->text.empty()
                       ? headerElement->text.c_str()
                       : "ID   TEAM   STATE   NAME                       PING",
                   headerElement ? uiScaleX(headerElement->x) : listX + colId,
                   headerElement ? uiScaleY(headerElement->y) : y,
                   headerElement && headerElement->fontSize > 0.0f ? headerElement->fontSize : 0.28f,
                   headerElement ? headerElement->getTextColorVec() : glm::vec4(0.65f, 0.75f, 0.9f, 1.0f));
        y += lineH;

        // Team tag + state from the authoritative replicated roster.
        const MimitaNet::CommunityMatchClient& tabMatch =
            MimitaNet::CommunityMatchClient::instance();
        const bool hasTeams = tabMatch.active() && !tabMatch.teamName(0).empty();
        const std::string tagFormat =
            tabLayout.get("teamTagFormat") && !tabLayout.get("teamTagFormat")->text.empty()
                ? tabLayout.get("teamTagFormat")->text : "{short}";
        auto localize = [](std::string s) {
            for (auto& c : s) c = (char)std::toupper((unsigned char)c);
            return s;
        };
        auto teamTag = [&](uint32_t actorId) -> std::string {
            if (!hasTeams) return "";
            const uint8_t t = tabMatch.teamForActor(actorId);
            if (t == 0xFF) return "-";
            std::string name = tabMatch.teamName((int)t);
            std::string shortTag = name.substr(0, std::min<size_t>(4, name.size()));
            shortTag = localize(shortTag);
            std::string out = tagFormat;
            size_t at = out.find("{short}");
            if (at != std::string::npos) out.replace(at, 7, shortTag);
            return out;
        };
        auto stateText = [&](uint32_t actorId) -> std::string {
            if (!tabMatch.active()) return "";
            const uint8_t st = tabMatch.actorState(actorId);
            auto elementText = [&](const char* id, const char* fallback) {
                const GuiElement* el = tabLayout.get(id);
                return (el && !el->text.empty()) ? el->text : std::string(fallback);
            };
            switch (st) {
                case (uint8_t)MimitaNet::ActorState::Alive:      return elementText("stateAliveText", "ALIVE");
                case (uint8_t)MimitaNet::ActorState::Dead:       return elementText("stateDeadText", "DEAD");
                case (uint8_t)MimitaNet::ActorState::Respawning: return elementText("stateDeadText", "DEAD");
                case (uint8_t)MimitaNet::ActorState::Spectating: return elementText("stateSpectatorText", "SPECT");
                default: return "";
            }
        };
        auto isActorDead = [&](uint32_t actorId) -> bool {
            if (!tabMatch.active()) return false;
            const uint8_t st = tabMatch.actorState(actorId);
            return st == (uint8_t)MimitaNet::ActorState::Dead ||
                   st == (uint8_t)MimitaNet::ActorState::Respawning ||
                   st == (uint8_t)MimitaNet::ActorState::Spectating;
        };

        // Draw one row at the shared column offsets.
        auto drawColumns = [&](float rowY, uint32_t actorId, const std::string& idText,
                               const std::string& team, const std::string& state,
                               const std::string& name, const std::string& ping,
                               float scale, const glm::vec4& color) {
            glm::vec4 teamColor = color;
            if (hasTeams) {
                const uint8_t t = tabMatch.teamForActor(actorId);
                if (t == 0) teamColor = {1.0f, 0.3f, 0.3f, 1.0f};
                else if (t == 1) teamColor = {0.35f, 0.55f, 1.0f, 1.0f};
            }
            uiDrawText(idText.c_str(), listX + colId, rowY, scale, color);
            uiDrawText(team.c_str(), listX + colTeam, rowY, scale, teamColor);
            uiDrawText(state.c_str(), listX + colState, rowY, scale, color);
            uiDrawText(name.c_str(), listX + colName, rowY, scale, color);
            uiDrawText(ping.c_str(), listX + colPing, rowY, scale, color);
        };

        if (mpContext.localPlayerId)
        {
            const float localScale = localRowElement && localRowElement->fontSize > 0.0f
                ? localRowElement->fontSize : 0.32f;
            const bool dead = isActorDead(mpContext.localPlayerId);
            const glm::vec4 localColor = (dead && deadRowElement)
                ? deadRowElement->getTextColorVec()
                : (localRowElement ? localRowElement->getTextColorVec()
                                   : glm::vec4(0.3f, 1.0f, 0.4f, 1.0f));
            char idBuf[32];
            snprintf(idBuf, sizeof(idBuf), "%u", mpContext.localPlayerId);
            char pingBuf[48];
            snprintf(pingBuf, sizeof(pingBuf), "%dms you", mpContext.localPingMs);
            const std::string localName = player.username.empty() ? "you" : player.username;
            drawColumns(y, mpContext.localPlayerId, idBuf,
                        teamTag(mpContext.localPlayerId),
                        stateText(mpContext.localPlayerId),
                        localName, pingBuf, localScale, localColor);
            y += lineH;
        }

        for (const auto& kv : mpContext.playerRegistry)
        {
            if (kv.first == mpContext.localPlayerId)
                continue;
            const float rowScale = rowElement && rowElement->fontSize > 0.0f
                ? rowElement->fontSize : 0.32f;
            const bool dead = isActorDead(kv.first);
            const glm::vec4 rowColor = (dead && deadRowElement)
                ? deadRowElement->getTextColorVec()
                : (rowElement ? rowElement->getTextColorVec() : glm::vec4(0.9f, 0.95f, 1.0f, 1.0f));
            char idBuf[32];
            snprintf(idBuf, sizeof(idBuf), "%u", kv.first);
            char pingBuf[32];
            snprintf(pingBuf, sizeof(pingBuf), "%dms", kv.second.pingMs);
            drawColumns(y, kv.first, idBuf, teamTag(kv.first),
                        stateText(kv.first), kv.second.name, pingBuf, rowScale,
                        rowColor);
            y += lineH;
        }

        for (const auto& kv : mpContext.remoteNpcs)
        {
            const Player& npc = kv.second;
            const float npcScale = npcRowElement && npcRowElement->fontSize > 0.0f
                ? npcRowElement->fontSize : 0.32f;
            const bool dead = isActorDead(kv.first);
            const glm::vec4 npcColor = (dead && deadRowElement)
                ? deadRowElement->getTextColorVec()
                : (npcRowElement ? npcRowElement->getTextColorVec() : glm::vec4(1.0f, 0.7f, 0.3f, 1.0f));
            char idBuf[32];
            snprintf(idBuf, sizeof(idBuf), "%u", kv.first);
            const std::string npcName = npc.username.empty()
                ? ("NPC-" + std::to_string(kv.first)) : npc.username;
            drawColumns(y, kv.first, idBuf, teamTag(kv.first),
                        stateText(kv.first), npcName, "NPC", npcScale,
                        npcColor);
            y += lineH;
        }
    }

    if (mpContext.active && mpContext.showDebugOverlay)
    {
        float dbgX = uiScreenW() - 360.0f;
        float dbgY = 20.0f;
        float lineH = 18.0f;
        float dbgW = 340.0f;
        // 17 fixed lines (incl. conditional server-pos-error) + remote rows
        float dbgH = (17.0f + (float)mpContext.remotePlayers.size()) * lineH + 10.0f;

        uiDrawRect({dbgX, dbgY, dbgW, dbgH}, {0.0f, 0.0f, 0.0f, 0.8f}, "net-debug-bg");

        float y = dbgY + 6.0f;
        char buf[256];
        const uint64_t nowDbg = MimitaNet::nowMs();

        // STATUS reflects real packet freshness (never "Connected via ICE" lies).
        const glm::vec4 statusColor =
            mpContext.connected && mpContext.connectionState != MimitaNet::ConnectionState::WeakConnection
                ? glm::vec4(0.3f, 1.0f, 0.4f, 1.0f)
                : glm::vec4(1.0f, 0.30f, 0.25f, 1.0f);
        snprintf(buf, sizeof(buf), "STATUS: %s",
                 MimitaNet::mpConnectionHealthText(mpContext).c_str());
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, statusColor);
        y += lineH;

        snprintf(buf, sizeof(buf), "CONN STATE: %s",
                 MimitaNet::connectionStateName(mpContext.connectionState));
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.9f, 0.95f, 1.0f, 1.0f}); y += lineH;

        {
            std::string serverLabel = mpContext.serverAddress;
            if (!mpContext.roomCode.empty())
                serverLabel += " room=" + mpContext.roomCode;
            snprintf(buf, sizeof(buf), "SERVER: %s", serverLabel.c_str());
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.7f, 0.75f, 0.85f, 1.0f}); y += lineH;
        }

        snprintf(buf, sizeof(buf), "LOCAL PLAYER ID: %u", mpContext.localPlayerId);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.3f, 1.0f, 0.4f, 1.0f}); y += lineH;

        snprintf(buf, sizeof(buf), "PING: %dms", mpContext.localPingMs);
        uiDrawText(buf, dbgX + 8.0f, y, 0.26f, {0.75f, 0.85f, 1.0f, 1.0f});
        y += lineH;

        {
            const bool transportUp = mpContext.transport && mpContext.transport->connected();
            const char* ice = MimitaNet::mpIceConnectActive() ? "busy" : (transportUp ? "up" : "down");
            snprintf(buf, sizeof(buf), "TRANSPORT: %s ICE=%s",
                     mpContext.transport ? "active" : "raw-udp", ice);
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.75f, 0.85f, 1.0f, 1.0f}); y += lineH;
        }

        {
            const uint64_t rxAge = mpContext.lastHeardServerMs && nowDbg >= mpContext.lastHeardServerMs
                ? nowDbg - mpContext.lastHeardServerMs : 0;
            const uint64_t txAge = mpContext.lastPacketSentMs && nowDbg >= mpContext.lastPacketSentMs
                ? nowDbg - mpContext.lastPacketSentMs : 0;
            snprintf(buf, sizeof(buf), "LAST PKT RX AGE: %llums  TX AGE: %llums",
                     (unsigned long long)rxAge, (unsigned long long)txAge);
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.7f, 0.8f, 1.0f, 1.0f}); y += lineH;
        }

        const uint64_t snapshotAge = mpContext.lastSnapshotReceivedMs
            ? MimitaNet::nowMs() - mpContext.lastSnapshotReceivedMs
            : 0;
        snprintf(buf, sizeof(buf), "SNAPSHOT AGE: %llums",
                 (unsigned long long)snapshotAge);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.7f, 0.8f, 1.0f, 1.0f}); y += lineH;

        const uint64_t snapshotTotal =
            mpContext.snapshotsReceived + mpContext.snapshotsMissed;
        const float lossPercent = snapshotTotal
            ? 100.0f * (float)mpContext.snapshotsMissed / (float)snapshotTotal
            : 0.0f;
        snprintf(buf, sizeof(buf), "SNAPSHOT LOSS: %.1f%% (%llu missed)",
                 lossPercent, (unsigned long long)mpContext.snapshotsMissed);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.7f, 0.8f, 1.0f, 1.0f}); y += lineH;

        snprintf(buf, sizeof(buf), "PACKETS TX/RX: %llu / %llu",
                 (unsigned long long)mpContext.packetsSent,
                 (unsigned long long)mpContext.packetsReceived);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.7f, 0.8f, 1.0f, 1.0f}); y += lineH;

        snprintf(buf, sizeof(buf), "TICK CLIENT %u / SERVER %llu",
                 mpContext.tick, (unsigned long long)mpContext.lastSnapshotTick);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.9f, 0.95f, 1.0f, 1.0f}); y += lineH;

        if (mpContext.connectionState == MimitaNet::ConnectionState::Reconnecting)
        {
            const double elapsed = mpContext.disconnectStartedMs
                ? (double)(nowDbg - mpContext.disconnectStartedMs) / 1000.0 : 0.0;
            const double bailIn = mpContext.reconnectGraceDeadlineMs
                ? (double)(mpContext.reconnectGraceDeadlineMs - nowDbg) / 1000.0 : 0.0;
            snprintf(buf, sizeof(buf), "RECONNECT #%d  %.2fs elapsed  /  bail in %.0fs",
                     mpContext.reconnectAttempts, elapsed,
                     bailIn < 0.0 ? 0.0 : bailIn);
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {1.0f, 0.5f, 0.4f, 1.0f});
            y += lineH;
        }
        else
        {
            snprintf(buf, sizeof(buf), "RECONNECT: n/a");
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.55f, 0.6f, 0.7f, 1.0f});
            y += lineH;
        }

        snprintf(buf, sizeof(buf), "ENTITIES: %zu (PLAYERS %zu / NPCS %zu)",
                 mpContext.remotePlayers.size() + mpContext.remoteNpcs.size() +
                     (mpContext.localPlayerId ? 1u : 0u),
                 mpContext.remotePlayers.size() + (mpContext.localPlayerId ? 1u : 0u),
                 mpContext.remoteNpcs.size());
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.9f, 0.95f, 1.0f, 1.0f}); y += lineH;

        snprintf(buf, sizeof(buf), "LOCAL POS: %.1f %.1f %.1f HP=%d",
                 player.pos.x, player.pos.y, player.pos.z,
                 mpContext.localServerHealth);
        uiDrawText(buf, dbgX + 8.0f, y, 0.28f,
                   {0.35f, 1.0f, 0.45f, 1.0f});
        y += lineH;

        // A seated player's on-foot actor is pinned to the car seat, while the
        // server copy lags the client-authoritative chassis. The on-foot error
        // is meaningless while driving, so report the car mode instead.
        if (player.seatedVehicleId != 0)
        {
            snprintf(buf, sizeof(buf), "SERVER POS ERROR: n/a (client-authoritative car)");
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f, {0.35f, 1.0f, 0.45f, 1.0f});
            y += lineH;
        }
        else if (mpContext.hasLocalServerPosition)
        {
            snprintf(buf, sizeof(buf), "SERVER POS ERROR: %.2fm",
                     glm::length(player.pos - mpContext.localServerPosition));
            uiDrawText(buf, dbgX + 8.0f, y, 0.28f,
                       {1.0f, 0.35f, 0.25f, 1.0f});
        }
        y += lineH;

        for (const auto& kv : mpContext.remotePlayers)
        {
            const Player& rp = kv.second;
            auto nameIt = mpContext.playerRegistry.find(kv.first);
            const char* rname = (nameIt != mpContext.playerRegistry.end()) ? nameIt->second.name.c_str() : "?";
            const auto interpIt = mpContext.remotePlayerInterpolation.find(kv.first);
            if (interpIt != mpContext.remotePlayerInterpolation.end())
            {
                const MimitaNet::EntityInterpolationState& s = interpIt->second;
                snprintf(buf, sizeof(buf), "  %s id=%u buf=%zu delay=%.0fms jit=%.0fms d=%.2fm",
                         rname, kv.first, s.buffer.size(),
                         s.adaptiveDelaySeconds * 1000.0, s.estimatedArrivalJitterMs,
                         s.hasTarget ? glm::length(rp.pos - s.target.position) : 0.0f);
            }
            else
            {
                snprintf(buf, sizeof(buf), "  %s id=%u pos=(%.1f,%.1f,%.1f)",
                         rname, kv.first, rp.pos.x, rp.pos.y, rp.pos.z);
            }
            uiDrawText(buf, dbgX + 8.0f, y, 0.26f, {0.6f, 0.85f, 1.0f, 1.0f});
            y += lineH;
        }
    }

    if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showReplayBrowser())
        gReplayBrowser.draw();

    if (replayPlaybackActive &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showReplayTimeline())) {
        if (const ReplaySceneFrame* rFrame = gReplayPlayer.currentSceneFrame()) {
            gReplayTimeline.draw(gReplayPlayer.currentTick(), gReplayPlayer.totalTicks());
        }
    }

    if (isReplayExportActive() &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showExportProgress()))
    {
        float ex = uiScreenW() * 0.5f - 200.0f;
        float ey = uiScreenH() * 0.7f;
        float ew = 400.0f;
        float eh = 80.0f;
        uiDrawRect({ex, ey, ew, eh}, {0.0f, 0.0f, 0.0f, 0.8f}, "export-bg");
        std::string status = getReplayExportStatusText();
        uiDrawText(status.c_str(), ex + 10.0f, ey + 8.0f, 0.32f, {0.3f, 1.0f, 0.5f, 1.0f});
        float p = getReplayExportProgress();
        uiDrawRect({ex + 10.0f, ey + eh - 16.0f, (ew - 20.0f) * p, 10.0f},
                   {0.3f, 1.0f, 0.3f, 1.0f}, "export-progress");
    }

    if (!mimita::game::replayExportRenderModeRef()) {
        {
            static bool exportPopupShown = false;
            const ReplayExportJob& job = getReplayExportJob();
            if (job.state == ReplayExportJob::Done && !job.clipExport && !exportPopupShown) {
                exportPopupShown = true;
                std::string result = getReplayExportStatusText();
                DevOverlay::instance().showNotification(result, 8.0f);
            }
            if (job.state == ReplayExportJob::Failed && !exportPopupShown) {
                exportPopupShown = true;
                std::string result = getReplayExportStatusText();
                DevOverlay::instance().showNotification(result, 8.0f);
            }
            if (job.state == ReplayExportJob::Idle)
                exportPopupShown = false;
        }
    }
    MusicManager::instance().drawAllOverlay();
    NotificationSystem::instance().render(true);
    UpdateClient::renderPrompt();
    RewardPopupSystem::instance().render();
    // Mouse lock indicator removed — belongs in ESC/Help menu.
    if (gFramePacer.showFPS() && (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showFps()))
    {
        const GuiElement* fpsEl = hudLayout.get("fpsText");
        float fx = fpsEl ? fpsEl->x : 12.0f;
        float fy = fpsEl ? fpsEl->y : 12.0f;
        float fScale = fpsEl && fpsEl->fontSize > 0.0f ? fpsEl->fontSize : 0.36f;
        glm::vec4 fCol = fpsEl ? fpsEl->getTextColorVec() : glm::vec4{0.3f, 1.0f, 0.5f, 1.0f};
        uiDrawText(gFramePacer.fpsText(), uiScaleX(fx), uiScaleY(fy), fScale, fCol);
        if (gFramePacer.frameDebug())
        {
            const GuiElement* dbgEl = hudLayout.get("fpsDebugText");
            float dy = dbgEl ? dbgEl->y : (fy + 26.0f);
            float dScale = dbgEl && dbgEl->fontSize > 0.0f ? dbgEl->fontSize : 0.30f;
            glm::vec4 dCol = dbgEl ? dbgEl->getTextColorVec() : glm::vec4{0.5f, 0.8f, 1.0f, 1.0f};
            uiDrawText(gFramePacer.debugText(), uiScaleX(fx), uiScaleY(dy), dScale, dCol);
        }
    }
    if (PostFX::instance().debugEnabled && (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showPostFxDebug()))
    {
        const char* txt = PostFX::instance().debugText();
        if (txt && txt[0])
            uiDrawText(txt, uiScreenW() - 380.0f, 12.0f, 0.28f,
                       {1.0f, 0.8f, 0.2f, 1.0f});
    }
    if (ShadowConfig::instance().data().debugDrawShadowFrustum && (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showShadowDebug()))
    {
        const auto& sd = ShadowConfig::instance().data();
        char buf[512];
        glm::vec3 dir = LightingConfig::instance().lightDir();
        snprintf(buf, sizeof(buf),
            "SHADOWS\nenabled: %s\nmapSize: %d\ndistance: %.0f\nbias: %.4f\ndarkness: %.2f\nsoftness: %.1f\n\nsunDir:\n%.2f\n%.2f\n%.2f",
            sd.enabled ? "yes" : "no",
            sd.shadowMapSize,
            sd.shadowDistance,
            sd.shadowBias,
            sd.shadowDarkness,
            sd.shadowSoftness,
            dir.x, dir.y, dir.z);
        uiDrawText(buf, uiScreenW() - 280.0f, 120.0f, 0.26f,
                   {1.0f, 0.9f, 0.4f, 1.0f});
    }

    if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showPerfOverlay())
        Perf::renderOverlay();
    if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showPerfOverlay())
        uiRenderFrameDebugOverlay(engine.window(), "PLAYING", worldPassRan);

    if (isHealthbarDebugEnabled())
        drawHealthbarDebugOverlay(camera);

    // ── Room code HUD ───────────────────────────────────────────
    if (mimita::game::roomCodeShowRef() && !mimita::game::replayCinematicModeRef())
    {
        const std::string& code = mpContext.currentRoomCode;
        if (!code.empty())
        {
            bool isLocal = code.find("LOCAL-") == 0;
            char buf[192];
            if (isLocal)
                snprintf(buf, sizeof(buf),
                         "Room: %s  LOCAL ONLY - others cannot join", code.c_str());
            else
                snprintf(buf, sizeof(buf), "Room: %s", code.c_str());
            float cx = uiScreenW() * 0.5f;
            float codeScale = isLocal ? 0.38f : 0.50f;
            float codeW = uiMeasureText(buf, codeScale);
            glm::vec4 codeColor = isLocal
                ? glm::vec4(1.0f, 0.55f, 0.15f, 1.0f)
                : glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
            const Gamemode& activeMode = GamemodeRegistry::instance().get(
                MimitaNet::CommunityMatchClient::instance().mode());
            if (activeMode.presentation.hasRoomCodeColor) {
                codeColor = glm::vec4(
                    activeMode.presentation.roomCodeColor.x / 255.0f,
                    activeMode.presentation.roomCodeColor.y / 255.0f,
                    activeMode.presentation.roomCodeColor.z / 255.0f,
                    1.0f);
            }
            uiDrawText(buf, cx - codeW * 0.5f, 18.0f, codeScale, codeColor);
            // Room code instruction lines removed — belongs in ESC/Help menu.
        }
    }

    // ── Duels queue + PvP match HUD ────────────────────────────────
    if (!mimita::game::replayExportRenderModeRef() && gameState == GAME_PLAYING)
    {
        // ── FFA/TDM intermission + countdown HUD ──────────────────
        {
            const MimitaNet::CommunityMatchClient& match =
                MimitaNet::CommunityMatchClient::instance();

            if (match.active())
            {
                // R-TDM-LUAU-HUD-01: the Luau client script owns TDM HUD,
                // scoreboard and results; suppress the native TDM presentation
                // only while that script is actually drawing. Native fallback
                // stays available for other modes and unloaded/failed scripts.
                const bool luauTdmHud = match.mode() == "tdm" &&
                    LuauScriptHost::tdmClientHudReady();
                GuiLayout& matchLayout =
                    GuiLayoutManager::instance().getGamemodeLayout(match.mode());
                auto drawCentered = [&](const char* id, const std::string& text) {
                    const GuiElement* el = matchLayout.get(id);
                    if (!el || !el->visible) return;
                    const float scale = el->fontSize > 0.0f ? el->fontSize : 0.4f;
                    const float w = uiMeasureText(text.c_str(), scale);
                    uiDrawText(text.c_str(), uiScreenW() * 0.5f - w * 0.5f,
                               uiScaleY(el->y), scale, el->getTextColorVec());
                };
                auto drawAt = [&](const char* id, const std::string& text) {
                    const GuiElement* el = matchLayout.get(id);
                    if (!el || !el->visible) return;
                    const float scale = el->fontSize > 0.0f ? el->fontSize : 0.32f;
                    uiDrawText(text.c_str(), uiScaleX(el->x), uiScaleY(el->y),
                               scale, el->getTextColorVec());
                };
                auto drawCenteredAtDesignX = [&](const char* id, const std::string& text) {
                    const GuiElement* el = matchLayout.get(id);
                    if (!el || !el->visible) return;
                    const float scale = el->fontSize > 0.0f ? el->fontSize : 0.4f;
                    const float w = uiMeasureText(text.c_str(), scale);
                    const float cx = el->x > 0.0f ? uiScaleX(el->x) : uiScreenW() * 0.5f;
                    uiDrawText(text.c_str(), cx - w * 0.5f, uiScaleY(el->y),
                               scale, el->getTextColorVec());
                };
                auto textTemplate = [&](const char* id, const std::vector<std::pair<std::string, std::string>>& values) {
                    const GuiElement* el = matchLayout.get(id);
                    std::string text = el ? el->text : "";
                    for (const auto& value : values) {
                        size_t at = 0;
                        while ((at = text.find(value.first, at)) != std::string::npos) {
                            text.replace(at, value.first.size(), value.second);
                            at += value.second.size();
                        }
                    }
                    return text;
                };
                std::string modeName = match.mode();
                std::replace(modeName.begin(), modeName.end(), '_', ' ');
                for (char& c : modeName)
                    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (!luauTdmHud)
                    drawCentered("modeTitle", textTemplate("modeTitle", {
                        {"{mode_name}", modeName},
                        {"{disaster_name}", match.disasterName()},
                        {"{disaster_description}", match.disasterDescription()}}));

                // ── Disaster banner (generic; any mode with a declared
                // disaster can define a "disasterText" layout element). It is
                // driven entirely by replicated state, never a per-disaster
                // renderer.
                if (match.disasterConfigured() && matchLayout.get("disasterText")) {
                    drawCentered("disasterText", textTemplate("disasterText", {
                        {"{disaster_name}", match.disasterName()},
                        {"{disaster_description}", match.disasterDescription()}}));
                }

                // Score presentation is data-driven: a mode displays this
                // element only when its JSON layout defines it.
                // Team names come from the active gamemode JSON in fixed order;
                // fall back to legacy RED/BLUE when the mode has no ordered teams.
                const bool namedTeams = !match.teamName(0).empty();
                const bool arenaMode = match.mode() == "vehicle_arena" ||
                                       match.mode() == "vehicle_freeplay" ||
                                       match.mode() == "vehicle_match";
                const std::string leftName = namedTeams ? match.teamName(0) : "RED";
                const std::string rightName = namedTeams ? match.teamName(1) : "BLUE";
                const int leftScore = arenaMode
                    ? match.arenaScoreA()
                    : (namedTeams ? match.roundWins(0) : match.redScore());
                const int rightScore = arenaMode
                    ? match.arenaScoreB()
                    : (namedTeams ? match.roundWins(1) : match.blueScore());
                const auto& objective = match.objective();
                const bool objectivePlanted = objective.active && objective.state == 3;

                // Generic phase label. The dedicated countdown number stays in
                // countdownText; this names the current match phase.
                if (!luauTdmHud && matchLayout.get("phaseText")) {
                    std::string phaseLabel;
                    switch (match.phase()) {
                        case MimitaNet::DUEL_PHASE_INTERMISSION: phaseLabel = "INTERMISSION"; break;
                        case MimitaNet::DUEL_PHASE_COUNTDOWN: phaseLabel = "GET READY"; break;
                        case MimitaNet::DUEL_PHASE_GO: phaseLabel = "GO!"; break;
                        case MimitaNet::DUEL_PHASE_ACTIVE: phaseLabel = "ACTIVE"; break;
                        case MimitaNet::DUEL_PHASE_RESULTS:
                            phaseLabel = match.matchOver() ? "MATCH OVER" : "ROUND OVER";
                            break;
                        default: break;
                    }
                    if (match.mode() == "vehicle_match" && !match.modePhaseLabel().empty()) {
                        phaseLabel = match.modePhaseLabel();
                        for (char& c : phaseLabel)
                            if (c == '_') c = ' ';
                    }
                    if (!phaseLabel.empty())
                        drawCentered("phaseText", textTemplate("phaseText", {{"{phase}", phaseLabel}}));
                }

                // Team-local objective hint. It is presentation only; the
                // authoritative objective state remains in objectiveStatus.
                if (matchLayout.get("objectiveHint") &&
                    (match.phase() == MimitaNet::DUEL_PHASE_ACTIVE ||
                     match.phase() == MimitaNet::DUEL_PHASE_GO) &&
                    objective.active) {
                    const int localTeam = (int)match.localTeam(mpContext.localPlayerId);
                    const int carrierTeam = (int)objective.team;
                    std::string hint;
                    if (objective.state == 3) {
                        hint = localTeam == carrierTeam ? "DEFEND THE BOMB" : "DEFUSE THE BOMB";
                    } else if (objective.state == 2) {
                        hint = localTeam == carrierTeam ? "RECOVER THE BOMB" : "HOLD THE SITES";
                    } else if (objective.state == 1) {
                        hint = localTeam == carrierTeam ? "PLANT THE BOMB" : "DEFEND THE SITES";
                    }
                    if (!hint.empty())
                        drawCentered("objectiveHint", textTemplate("objectiveHint", {{"{hint}", hint}}));
                }
                if (!luauTdmHud && matchLayout.get("blueScoreText") && matchLayout.get("redScoreText")) {
                    drawCenteredAtDesignX("blueScoreText", textTemplate("blueScoreText", {
                        {"{blue_name}", namedTeams ? match.teamName(0) : "BLUE"},
                        {"{blue_score}", std::to_string(leftScore)},
                        {"{orange_name}", namedTeams ? match.teamName(1) : "ORANGE"},
                        {"{red_score}", std::to_string(leftScore)}}));
                    drawCenteredAtDesignX("redScoreText", textTemplate("redScoreText", {
                        {"{red_name}", namedTeams ? match.teamName(1) : "RED"},
                        {"{orange_score}", std::to_string(rightScore)},
                        {"{blue_score_alt}", std::to_string(rightScore)},
                        {"{red_score}", std::to_string(rightScore)}}));
                } else if (!luauTdmHud && matchLayout.get("scoreText")) {
                    drawCentered("scoreText", textTemplate("scoreText", {
                        {"{red_name}", leftName}, {"{red_score}", std::to_string(leftScore)},
                        {"{blue_name}", rightName}, {"{blue_score}", std::to_string(rightScore)},
                        {"{goal}", std::to_string(match.goal())}}));
                }

                // Arena goal flash: a client-observed score change is
                // presentation only. The authoritative score remains the
                // server's; this never decides a goal.
                if (arenaMode) {
                    static uint32_t sLastArenaA = 0;
                    static uint32_t sLastArenaB = 0;
                    static uint32_t sArenaFlashUntilTick = 0;
                    static uint32_t sArenaFlashTeam = 0;
                    static int sLastLoggedA = -1;
                    static int sLastLoggedB = -1;
                    static uint8_t sLastLoggedPhase = 0xFF;
                    static uint64_t sLastHudLogTick = 0;
                    const uint32_t arenaTick = match.serverTick();
                    if (leftScore < static_cast<int>(sLastArenaA))
                        sLastArenaA = static_cast<uint32_t>(leftScore);
                    if (rightScore < static_cast<int>(sLastArenaB))
                        sLastArenaB = static_cast<uint32_t>(rightScore);
                    if (leftScore > static_cast<int>(sLastArenaA)) {
                        sArenaFlashTeam = 0;
                        sArenaFlashUntilTick = arenaTick + 120;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "arena.presentation.goal_flash", match.mode(),
                            "client arena score change shown", arenaTick,
                            {{"team", leftName}, {"score_a", leftScore},
                             {"score_b", rightScore}, {"server_tick", arenaTick},
                             {"client_tick", PhysicalEntitySystem::instance().simulationTick()}});
                    } else if (rightScore > static_cast<int>(sLastArenaB)) {
                        sArenaFlashTeam = 1;
                        sArenaFlashUntilTick = arenaTick + 120;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "arena.presentation.goal_flash", match.mode(),
                            "client arena score change shown", arenaTick,
                            {{"team", rightName}, {"score_a", leftScore},
                             {"score_b", rightScore}, {"server_tick", arenaTick},
                             {"client_tick", PhysicalEntitySystem::instance().simulationTick()}});
                    }
                    sLastArenaA = static_cast<uint32_t>(leftScore);
                    sLastArenaB = static_cast<uint32_t>(rightScore);
                    if ((leftScore != sLastLoggedA || rightScore != sLastLoggedB ||
                         match.phase() != sLastLoggedPhase) &&
                        (sLastHudLogTick == 0 ||
                         PhysicalEntitySystem::instance().simulationTick() -
                                 sLastHudLogTick >= 30)) {
                        sLastLoggedA = leftScore;
                        sLastLoggedB = rightScore;
                        sLastLoggedPhase = match.phase();
                        sLastHudLogTick =
                            PhysicalEntitySystem::instance().simulationTick();
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "arena.hud.snapshot", match.mode(),
                            "arena HUD rendered authoritative snapshot", arenaTick,
                            {{"phase", match.phase()}, {"score_a", leftScore},
                             {"score_b", rightScore},
                             {"time_limit_seconds", match.timeLimitSeconds()},
                             {"server_tick", arenaTick},
                             {"match_start_tick", match.matchStartTick()},
                             {"layout_section", "vehicle_arena"}});
                    }
                    if (match.mode() != "vehicle_match" && matchLayout.get("goalText") &&
                        arenaTick < sArenaFlashUntilTick) {
                        drawCentered("goalText", textTemplate("goalText", {
                            {"{team}", sArenaFlashTeam == 0 ? leftName : rightName},
                            {"{score}", std::to_string(sArenaFlashTeam == 0
                                                           ? leftScore
                                                           : rightScore)}}));
                    }
                    if (match.mode() == "vehicle_match") {
                        const auto formatClock = [](int totalSeconds) {
                            const int clamped = std::max(0, totalSeconds);
                            return std::to_string(clamped / 60) + ":" +
                                (clamped % 60 < 10 ? "0" : "") + std::to_string(clamped % 60);
                        };
                        const int regSeconds = match.modeOvertime()
                            ? 0
                            : (int)std::ceil(std::max(0.0f, match.modeRegulationSecondsLeft()));
                        const int overtimeSeconds = match.modeOvertime()
                            ? (int)std::floor(std::max(0.0f, match.modeOvertimeSeconds()))
                            : 0;
                        if (matchLayout.get("matchTime")) {
                            drawCentered("matchTime", textTemplate("matchTime", {
                                {"{minutes}", std::to_string(regSeconds / 60)},
                                {"{seconds}", std::string(regSeconds % 60 < 10 ? "0" : "") +
                                              std::to_string(regSeconds % 60)},
                                {"{time}", formatClock(regSeconds)},
                                {"{clock}", formatClock(regSeconds)}}));
                        }
                        if (match.modeOvertime() && matchLayout.get("overtimeText")) {
                            drawCentered("overtimeText", textTemplate("overtimeText", {
                                {"{overtime}", formatClock(overtimeSeconds)},
                                {"{time}", "+" + formatClock(overtimeSeconds)}}));
                        }
                        if (match.modePhaseLabel() == "GOAL_ANNOUNCEMENT" &&
                            !match.modeAnnouncement().empty() && matchLayout.get("goalText")) {
                            drawCentered("goalText", textTemplate("goalText", {
                                {"{goal}", match.modeAnnouncement()},
                                {"{team}", leftName}, {"{score}", ""}}));
                        }
                        if (match.modePhaseLabel() == "ROUND_COMPLETE" &&
                            !match.modeAnnouncement().empty() && matchLayout.get("winnerText")) {
                            drawCentered("winnerText", textTemplate("winnerText", {
                                {"{winner}", match.modeAnnouncement()},
                                {"{round}", std::to_string(match.roundNumber())}}));
                        }
                        if (matchLayout.get("yourTeamText")) {
                            const GuiElement* teamEl = matchLayout.get("yourTeamText");
                            const int localTeam = static_cast<int>(match.modeLocalTeam());
                            const char* teamLabel =
                                localTeam == 0 ? "BLUE" :
                                (localTeam == 1 ? "RED" : "SPECTATOR");
                            const glm::vec4 teamColor =
                                localTeam == 0 ? glm::vec4(0.30f, 0.62f, 1.0f, 1.0f) :
                                (localTeam == 1 ? glm::vec4(1.0f, 0.28f, 0.22f, 1.0f) :
                                                  glm::vec4(0.82f, 0.82f, 0.86f, 0.95f));
                            if (teamEl && teamEl->visible) {
                                const std::string text = textTemplate("yourTeamText", {
                                    {"{team}", teamLabel},
                                    {"{team_color_name}", localTeam == 1 ? "RED" : teamLabel}});
                                const float scale = teamEl->fontSize > 0.0f ? teamEl->fontSize : 0.36f;
                                uiDrawText(text.c_str(), uiScaleX(teamEl->x), uiScaleY(teamEl->y),
                                           scale, teamColor);
                            }
                        }
                        static uint32_t sVmHudLogTick = 0;
                        static int sVmLogBlue = -1, sVmLogOrange = -1;
                        static int sVmLogRound = -1;
                        static bool sVmLogOvertime = false;
                        static int sVmLogLocalTeam = -2;
                        static std::string sVmLogPhase;
                        const int localTeamCode = static_cast<int>(match.modeLocalTeam());
                        const bool hudChanged = leftScore != sVmLogBlue ||
                            rightScore != sVmLogOrange ||
                            (int)match.roundNumber() != sVmLogRound ||
                            match.modeOvertime() != sVmLogOvertime ||
                            match.modePhaseLabel() != sVmLogPhase ||
                            localTeamCode != sVmLogLocalTeam;
                        if ((hudChanged || arenaTick >= sVmHudLogTick + 60u) && arenaTick > 0) {
                            sVmHudLogTick = arenaTick;
                            sVmLogBlue = leftScore;
                            sVmLogOrange = rightScore;
                            sVmLogRound = (int)match.roundNumber();
                            sVmLogOvertime = match.modeOvertime();
                            sVmLogPhase = match.modePhaseLabel();
                            sVmLogLocalTeam = localTeamCode;
                            const char* localTeamLabel =
                                localTeamCode == 0 ? "BLUE" :
                                (localTeamCode == 1 ? "RED" : "SPECTATOR");
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Duel, StructuredLevel::Important,
                                "vehicle.match.client_hud", match.mode(),
                                "client rendered replicated Vehicle Match HUD state",
                                arenaTick,
                                {{"blue_score", leftScore},
                                 {"orange_score", rightScore},
                                 {"red_score", rightScore},
                                 {"round", match.roundNumber()},
                                 {"phase", match.modePhaseLabel()},
                                 {"epoch", match.modeEpoch()},
                                 {"overtime", match.modeOvertime()},
                                 {"regulation_seconds_left", match.modeRegulationSecondsLeft()},
                                 {"overtime_seconds", match.modeOvertimeSeconds()},
                                 {"overtime_seconds_left", match.modeOvertimeSeconds()},
                                 {"kickoff_seconds_left", match.countdownSecondsLeft()},
                                 {"announcement", match.modeAnnouncement()},
                                 {"local_team", localTeamCode},
                                 {"local_team_label", localTeamLabel},
                                 {"hud_rendered", true},
                                 {"scoreboard_rendered", true},
                                 {"timer_rendered", true},
                                 {"team_indicator_rendered", true},
                                 {"server_tick", arenaTick}});
                        }
                    }
                }

                // Intermission text is supplied by the active JSON layout.
                if (!luauTdmHud &&
                    match.phase() == MimitaNet::DUEL_PHASE_INTERMISSION) {
                    drawCentered("intermissionText", textTemplate("intermissionText", {
                        {"{seconds}", std::to_string((int)std::ceil(std::max(0.0f, match.phaseTimer())))}}));
                }

                if (match.fighterWeaponChoiceVisible(mpContext.localPlayerId)) {
                    const float panelW = 520.0f;
                    const float panelH = 250.0f;
                    const float panelX = uiScreenW() * 0.5f - panelW * 0.5f;
                    const float panelY = uiScreenH() * 0.5f - panelH * 0.5f;
                    uiDrawRect({panelX, panelY, panelW, panelH},
                               {0.02f, 0.03f, 0.06f, 0.94f}, "juggernaut-choice-bg");
                    uiDrawRectOutline({panelX, panelY, panelW, panelH},
                                      {0.2f, 1.0f, 0.35f, 1.0f},
                                      "juggernaut-choice-border");
                    const char* title = "CHOOSE YOUR FIGHTER WEAPON";
                    const float titleScale = 0.46f;
                    uiDrawText(title, panelX + panelW * 0.5f - uiMeasureText(title, titleScale) * 0.5f,
                               panelY + 22.0f, titleScale, {0.3f, 1.0f, 0.4f, 1.0f});
                    const char* tip = "PRESS 1, 2, 3, OR 4";
                    const float tipScale = 0.34f;
                    uiDrawText(tip, panelX + panelW * 0.5f - uiMeasureText(tip, tipScale) * 0.5f,
                               panelY + 62.0f, tipScale, {1.0f, 0.9f, 0.35f, 1.0f});
                    for (int choice = 0; choice < 4; ++choice) {
                        const std::string line = std::to_string(choice + 1) + "  " +
                            MimitaNet::CommunityMatchClient::fighterWeaponName(choice);
                        uiDrawText(line.c_str(), panelX + 70.0f, panelY + 102.0f + choice * 28.0f,
                                   0.34f, {0.92f, 0.95f, 1.0f, 1.0f});
                    }
                    const char* footer = "ONE WEAPON FOR THIS LIFE";
                    const float footerScale = 0.28f;
                    uiDrawText(footer, panelX + panelW * 0.5f - uiMeasureText(footer, footerScale) * 0.5f,
                               panelY + panelH - 28.0f, footerScale, {0.7f, 0.75f, 0.85f, 1.0f});
                }

                if (match.waveBannerVisible()) {
                    drawCentered("waveText", textTemplate("waveText", {
                        {"{number}", std::to_string(match.waveNumber())},
                        {"{wave}", std::to_string(match.waveNumber())}}));
                }

                if (match.mode() == "npc_waves" && match.waveLivesRemaining() > 0 &&
                    match.phase() != MimitaNet::DUEL_PHASE_RESULTS) {
                    drawCentered("livesText", textTemplate("livesText", {
                        {"{lives}", std::to_string(match.waveLivesRemaining())}}));
                }

                if (match.mode() == "npc_waves" && match.matchOver() &&
                    match.waveLivesRemaining() <= 0) {
                    drawCentered("gameOverText", textTemplate("gameOverText", {
                        {"{highest_wave}", std::to_string(match.waveHighest())}}));
                }

                if (!luauTdmHud &&
                    !match.waveBannerVisible() &&
                    (match.phase() == MimitaNet::DUEL_PHASE_COUNTDOWN ||
                     (match.mode() != "vehicle_match" && match.goVisible()))) {
                    const GuiElement* countdownElement = matchLayout.get("countdownText");
                    const float secondsLeft = match.countdownSecondsLeft();
                    const int number = std::max(1, (int)std::ceil(secondsLeft));
                    // The client wall-clock deadline can show GO at the exact
                    // end of the countdown even if the server is stalled.
                    const std::string countdownText =
                        ((match.mode() != "vehicle_match" && match.goVisible()) ||
                         match.countdownElapsed())
                        ? (countdownElement && !countdownElement->goText.empty() ? countdownElement->goText : "GO!!!")
                        : textTemplate("countdownText", {{"{countdown}", std::to_string(number)}});
                    drawCentered("countdownText", countdownText);
                }

                if (match.mode() == "zombie_tower") {
                    if (match.phase() == MimitaNet::DUEL_PHASE_ACTIVE ||
                        match.phase() == MimitaNet::DUEL_PHASE_COUNTDOWN ||
                        match.goVisible() || match.ztAttemptResult() || match.ztFinalResult()) {
                        drawCentered("ztAttemptsText", textTemplate("ztAttemptsText", {
                            {"{attempts}", std::to_string(match.ztAttemptsRemaining())}}));
                    }
                    if (!match.ztCheckpointName().empty() && !match.ztAttemptResult() &&
                        !match.ztFinalResult()) {
                        drawCentered("ztCheckpointText", textTemplate("ztCheckpointText", {
                            {"{checkpoint}", match.ztCheckpointName()}}));
                    }
                    if (match.ztAttemptResult()) {
                        drawCentered("ztAttemptResultText",
                            textTemplate("ztAttemptResultText", {}));
                    }
                    if (match.ztFinalResult()) {
                        drawCentered("ztResultTitleText", textTemplate("ztResultTitleText", {
                            {"{result}", match.ztRunWon() ? "ZOMBIE TOWER COMPLETE" : "RUN FAILED"}}));
                        const uint32_t seconds = match.ztRunElapsedTicks() / 60;
                        char timeText[32];
                        std::snprintf(timeText, sizeof(timeText), "%02u:%02u:%02u",
                            seconds / 3600, (seconds / 60) % 60, seconds % 60);
                        drawCentered("ztResultTimeText", textTemplate("ztResultTimeText", {
                            {"{time}", timeText}}));
                        drawCentered("ztResultDamageText", textTemplate("ztResultDamageText", {
                            {"{name}", match.ztMostDamageName().empty() ? "NONE" : match.ztMostDamageName()},
                            {"{value}", std::to_string(match.ztMostDamage())}}));
                        drawCentered("ztResultHealingText", textTemplate("ztResultHealingText", {
                            {"{name}", match.ztMostHealingName().empty() ? "NONE" : match.ztMostHealingName()},
                            {"{value}", std::to_string(match.ztMostHealing())}}));
                        char speedText[32];
                        std::snprintf(speedText, sizeof(speedText), "%.1f", match.ztTopSpeed());
                        drawCentered("ztResultSpeedText", textTemplate("ztResultSpeedText", {
                            {"{name}", match.ztTopSpeedName().empty() ? "NONE" : match.ztTopSpeedName()},
                            {"{value}", speedText}}));
                    }
                    if (match.ztBossActive()) {
                        drawCentered("ztBossNameText", textTemplate("ztBossNameText", {
                            {"{boss}", match.ztBossName()}}));
                        drawCentered("ztBossHpText", textTemplate("ztBossHpText", {
                            {"{hp}", std::to_string(match.ztBossHp())},
                            {"{max}", std::to_string(match.ztBossMaxHp())}}));
                        const GuiElement* bg = matchLayout.get("ztBossBarBg");
                        const GuiElement* fill = matchLayout.get("ztBossBarFill");
                        if (bg && fill && bg->visible && match.ztBossMaxHp() > 0) {
                            uiDrawRect({uiScaleX(bg->x), uiScaleY(bg->y),
                                        uiScaleX(bg->w), uiScaleY(bg->h)},
                                       bg->getBackgroundColorVec(),
                                       "zt-boss-bg");
                            const float ratio = std::clamp(
                                (float)match.ztBossHp() / (float)match.ztBossMaxHp(),
                                0.0f, 1.0f);
                            if (ratio > 0.0f) {
                                uiDrawRect({uiScaleX(fill->x), uiScaleY(fill->y),
                                            uiScaleX(fill->w) * ratio, uiScaleY(fill->h)},
                                           fill->getBackgroundColorVec(),
                                           "zt-boss-fill");
                            }
                        }
                    }
                    if (match.localActorState(mpContext.localPlayerId) == 4) {
                        drawCentered("ztDownedText", textTemplate("ztDownedText", {}));
                    }
                    static uint32_t lastZtMusicSerial = 0;
                    static std::string lastZtMusicTrack;
                    if (match.ztMusicSerial() != lastZtMusicSerial) {
                        lastZtMusicSerial = match.ztMusicSerial();
                        lastZtMusicTrack = match.ztMusicTrack();
                        if (match.ztMusicPlaying() && !lastZtMusicTrack.empty())
                            MusicManager::instance().playModeTrack(lastZtMusicTrack);
                        else
                            MusicManager::instance().stopModeTrack();
                    }
                    if (MusicManager::instance().trackEnded()) {
                        MusicManager::instance().consumeTrackEnded();
                        if (mpContext.active)
                            MimitaNet::mpSendServerCommand(mpContext,
                                "zt_music_ended " + std::to_string(match.ztMusicSerial()));
                    }
                }

                if (!luauTdmHud &&
                    match.mode() != "vehicle_match" &&
                    match.phase() == MimitaNet::DUEL_PHASE_ACTIVE &&
                    match.timeLimitSeconds() > 0) {
                    const uint32_t elapsed = match.serverTick() > match.matchStartTick()
                        ? match.serverTick() - match.matchStartTick() : 0;
                    const int left = std::max(0, match.timeLimitSeconds() - (int)(elapsed / 60));
                    drawCentered("matchTime", textTemplate("matchTime", {
                        {"{minutes}", std::to_string(left / 60)},
                        {"{seconds}", std::string(left % 60 < 10 ? "0" : "") + std::to_string(left % 60)}}));
                }

                // ── Round-based modes: active round timer + result strings ──
                if (namedTeams) {
                    if (match.mode() != "vehicle_match" &&
                        match.phase() == MimitaNet::DUEL_PHASE_ACTIVE &&
                        match.roundSeconds() > 0.0f && !objectivePlanted) {
                        const int left = std::max(0, (int)std::ceil(match.roundTimerLeft()));
                        drawCentered("matchTime", textTemplate("matchTime", {
                            {"{minutes}", std::to_string(left / 60)},
                            {"{seconds}", std::string(left % 60 < 10 ? "0" : "") + std::to_string(left % 60)}}));
                    }

                    // ── Payload-specific HUD ────────────────────────
                    const auto& payload = match.payloadHud();
                    if (match.mode() == "payload" && payload.active) {
                        // Cart proximity indicator: one green sphere per
                        // simulated tick while the local player is near the
                        // cart. Client-side only; shared effect pool, 10 tick
                        // life, alpha 0.5 -> 0.0, rises 0.1 m/tick.
                        if (mpContext.active) {
                            const glm::vec2 toCart(
                                payload.cartPosition.x - THE_PLAYER.pos.x,
                                payload.cartPosition.y - THE_PLAYER.pos.y);
                            if (glm::length(toCart) <= 8.0f) {
                                static double sCartFxAccum = 0.0;
                                sCartFxAccum += dt;
                                if (sCartFxAccum >= 1.0 / 60.0) {
                                    sCartFxAccum -= 1.0 / 60.0;
                                    EffectPart* fx =
                                        EffectPartSystem::instance()
                                            .spawnImpactSphereTick(
                                                payload.cartPosition +
                                                    glm::vec3(0.0f, 0.0f, 1.0f),
                                                glm::vec3(0.0f, 1.0f, 0.0f), 0.5f);
                                    if (fx) {
                                        fx->maxLifetime = 10.0f / 60.0f;
                                        fx->alpha = 0.5f;
                                        fx->endAlpha = 0.0f;
                                        fx->useEndAlpha = true;
                                        fx->sticky = false;
                                        fx->velocity = glm::vec3(0.0f, 0.0f, 6.0f);
                                        fx->affectedByGravity = false;
                                        fx->billboardText = false;
                                    }
                                }
                            }
                        }
                        const uint8_t localTeam = match.localTeam(mpContext.localPlayerId);
                        const std::string redTeam =
                            match.teamName(0).empty() ? "RED" : match.teamName(0);
                        const std::string blueTeam =
                            match.teamName(1).empty() ? "BLUE" : match.teamName(1);
                        drawAt("payloadRedTeamText", textTemplate("payloadRedTeamText", {
                            {"{team}", std::string(localTeam == 0 ? "YOUR TEAM - " : "ENEMY - ") + redTeam}}));
                        drawAt("payloadBlueTeamText", textTemplate("payloadBlueTeamText", {
                            {"{team}", std::string(localTeam == 1 ? "YOUR TEAM - " : "ENEMY - ") + blueTeam}}));

                        if (payload.overtime &&
                            (match.phase() == MimitaNet::DUEL_PHASE_ACTIVE ||
                             match.phase() == MimitaNet::DUEL_PHASE_GO)) {
                            const float seconds = (float)payload.overtimeTicksLeft / 60.0f;
                            const int whole = (int)std::floor(seconds);
                            const int millis = (int)std::lround(
                                (seconds - (float)whole) * 1000.0f);
                            char millisText[8];
                            std::snprintf(millisText, sizeof(millisText), "%03d", millis);
                            drawCentered("payloadOvertimeText", textTemplate(
                                "payloadOvertimeText", {
                                    {"{seconds}", std::to_string(whole)},
                                    {"{millis}", millisText}}));
                        }

                        if (match.phase() == MimitaNet::DUEL_PHASE_ACTIVE ||
                            match.phase() == MimitaNet::DUEL_PHASE_GO) {
                            const int percent = (int)std::lround(payload.progress * 100.0f);
                            drawCentered("payloadStatusText", textTemplate("payloadStatusText", {
                                {"{percent}", std::to_string(percent)},
                                {"{attackers}", std::to_string(payload.attackers)},
                                {"{defenders}", std::to_string(payload.defenders)}}));
                            const std::string status =
                                payload.blocked ? "CONTESTED" :
                                payload.advancing ? "ADVANCING" :
                                payload.rollingBack ? "ROLLING BACK" :
                                payload.attackers > 0 ? "WAITING" : "UNATTENDED";
                            drawCentered("payloadCartStatusText", textTemplate(
                                "payloadCartStatusText", {{"{status}", status}}));
                        }
                    }

                    if (matchLayout.get("roundText")) {
                        drawCentered("roundText", textTemplate("roundText", {
                            {"{round}", std::to_string(match.roundNumber())}}));
                    }
                    if (matchLayout.get("roundOverText") &&
                        match.phase() == MimitaNet::DUEL_PHASE_RESULTS) {
                        const std::string winner = match.winnerTeam() >= 0
                            ? match.teamName(match.winnerTeam()) : "";
                        const GuiElement* roundOverElement = matchLayout.get("roundOverText");
                        const std::string configuredRoundText = roundOverElement ? roundOverElement->text : "";
                        const std::string roundText = !configuredRoundText.empty()
                            ? textTemplate("roundOverText", {
                                {"{round}", std::to_string(match.roundNumber())},
                                {"{winner}", winner},
                                {"{result}", match.matchOver() ? "MATCH OVER" : "ROUND OVER"}})
                            : (match.matchOver()
                                ? (winner + " win the match")
                                : (winner + " win the round"));
                        drawCentered("roundOverText", roundText);
                        drawCentered("scoreText", textTemplate("scoreText", {
                            {"{red_name}", leftName}, {"{red_score}", std::to_string(match.roundWins(0))},
                            {"{blue_name}", rightName}, {"{blue_score}", std::to_string(match.roundWins(1))},
                            {"{goal}", std::to_string(match.goal())}}));
                    }

                    // ── Objective prompt (bomb) ─────────────────────
                    // Only shown when a mode objective exists and is in play.
                    // 0=Inactive 1=Carried 2=Dropped 3=Planted 4=Defused 5=Exploded
                    if (objective.active &&
                        (match.phase() == MimitaNet::DUEL_PHASE_ACTIVE ||
                         match.phase() == MimitaNet::DUEL_PHASE_GO)) {
                        const glm::vec3 camPos = camera.pos;
                        const float dist = glm::length(camPos - objective.position);
                        const bool tapMode = objective.interactionMode == 1;
                        const uint32_t localId = mpContext.localPlayerId;
                        const int localTeam = (int)match.localTeam(localId);
                        const bool localCarrier =
                            objective.state == 1 && objective.carrierId == localId;
                        const bool localInSite = localCarrier &&
                            MapConfigRegistry::instance().siteIndexAt(
                                THE_PLAYER.pos) >= 0;
                        const int defenderTeam = objective.team == 0 ? 1 : 0;
                        const float objectiveRange =
                            objective.interactionRange > 0.0f
                                ? objective.interactionRange : 3.0f;
                        const bool localDefuseRange =
                            objective.state == 3 && localTeam == defenderTeam &&
                            dist <= objectiveRange;
                        const int percent = std::clamp(
                            (int)std::lround(objective.progress * 100.0f), 0, 100);
                        const int totalTaps =
                            (objective.tapTicks > 0 && objective.requiredTicks > 0)
                                ? objective.requiredTicks / objective.tapTicks : 0;
                        const int elapsedTaps = totalTaps > 0
                            ? std::clamp((int)std::lround(
                                  objective.progress * (float)totalTaps), 0, totalTaps)
                            : 0;
                        const float requiredSec = objective.requiredTicks > 0
                            ? (float)objective.requiredTicks / 60.0f : 0.0f;
                        const float elapsedSec = std::clamp(
                            objective.progress, 0.0f, 1.0f) * requiredSec;
                        auto secondsText = [](float value) {
                            char buf[24];
                            std::snprintf(buf, sizeof(buf), "%.2f", std::max(0.0f, value));
                            return std::string(buf);
                        };
                        auto interactionPrompt = [&](const char* action) {
                            std::string text = tapMode ? "TAP F TO " : "HOLD F TO ";
                            text += action;
                            if (tapMode && totalTaps > 0) {
                                text += " (";
                                text += std::to_string(elapsedTaps);
                                text += "/";
                                text += std::to_string(totalTaps);
                                text += " TAPS";
                                if (requiredSec > 0.0f) {
                                    text += " / ";
                                    text += secondsText(requiredSec);
                                    text += "s";
                                }
                                text += ")";
                            } else if (requiredSec > 0.0f) {
                                text += " (";
                                text += secondsText(requiredSec);
                                text += "s)";
                            }
                            return text;
                        };
                        auto progressText = [&](const char* verb, const char* noun) {
                            std::string text = verb;
                            text += noun;
                            text += " ";
                            text += secondsText(elapsedSec);
                            text += "s / ";
                            text += secondsText(requiredSec);
                            text += "s (";
                            text += std::to_string(percent);
                            text += "%";
                            if (tapMode && totalTaps > 0) {
                                text += ", ";
                                text += std::to_string(elapsedTaps);
                                text += "/";
                                text += std::to_string(totalTaps);
                                text += " TAPS";
                            }
                            text += ")";
                            return text;
                        };
                        if (objective.progressKind == 1 && matchLayout.get("objectivePrompt")) {
                            drawCentered("objectivePrompt", progressText("PLANTING", " BOMB"));
                        } else if (objective.progressKind == 2 &&
                                   matchLayout.get("objectivePrompt")) {
                            drawCentered("objectivePrompt", progressText("DEFUSING", " BOMB"));
                        } else if (objective.state == 3 && matchLayout.get("objectiveStatus")) {
                            // Planted: the round timer is replaced by the
                            // authoritative explosion timer.
                            const int left = std::max(0, (int)std::ceil(objective.timerLeft));
                            drawCentered("objectiveStatus", std::string("BOMB PLANTED ") +
                                std::to_string(left) + "s");
                            if (localDefuseRange && matchLayout.get("objectivePrompt"))
                                drawCentered("objectivePrompt",
                                    interactionPrompt("DEFUSE BOMB"));
                        } else if (objective.state == 2 &&
                                   matchLayout.get("objectivePrompt") &&
                                   dist <= objectiveRange) {
                            drawCentered("objectivePrompt", std::string("Pick up Bomb"));
                        } else if (objective.state == 2 && matchLayout.get("objectiveStatus")) {
                            drawCentered("objectiveStatus", std::string("BOMB DROPPED"));
                        } else if (objective.state == 1 && localInSite &&
                                   matchLayout.get("objectivePrompt")) {
                            drawCentered("objectivePrompt",
                                interactionPrompt("PLANT BOMB"));
                        } else if (objective.state == 1 && matchLayout.get("objectiveStatus")) {
                            drawCentered("objectiveStatus", std::string("BOMB CARRIED"));
                        }

                        // World-anchored progress readout visible to every
                        // client in the match (not just the local operator).
                        const GuiElement* worldEl = matchLayout.get("objectiveWorldText");
                        if (worldEl && worldEl->visible) {
                            std::string worldText;
                            if (objective.progressKind == 1) {
                                worldText = "PLANTING ";
                                worldText += secondsText(elapsedSec);
                                worldText += "s / ";
                                worldText += secondsText(requiredSec);
                                worldText += "s";
                            } else if (objective.progressKind == 2) {
                                worldText = "DEFUSING ";
                                worldText += secondsText(elapsedSec);
                                worldText += "s / ";
                                worldText += secondsText(requiredSec);
                                worldText += "s";
                            } else if (objective.state == 3) {
                                worldText = "BOMB ";
                                worldText += secondsText(objective.timerLeft);
                                worldText += "s";
                            }
                            float sx = 0.0f;
                            float sy = 0.0f;
                            if (!worldText.empty() &&
                                DebugVis::projectToScreen(
                                    camera,
                                    objective.position + glm::vec3(0.0f, 0.0f, 1.4f),
                                    sx, sy)) {
                                const float scale = worldEl->fontSize > 0.0f
                                    ? worldEl->fontSize : 0.32f;
                                const float w = uiMeasureText(worldText.c_str(), scale);
                                uiDrawText(worldText.c_str(), sx - w * 0.5f, sy,
                                           scale, worldEl->getTextColorVec());
                            }
                        }
                    }

                    // Explicit objective outcome on the round-result screen.
                    if (objective.active &&
                        match.phase() == MimitaNet::DUEL_PHASE_RESULTS &&
                        matchLayout.get("objectiveResultText")) {
                        std::string result;
                        if (objective.state == 4) result = "BOMB DEFUSED";
                        else if (objective.state == 5) result = "BOMB EXPLODED";
                        else if (match.roundEndReason() == 3) result = "TIME EXPIRED";
                        if (!result.empty())
                            drawCentered("objectiveResultText", result);
                    }
                }
            }
        }

        renderDuelQueueHud(engine.window(), dt);
        renderDuelMatchHud(engine.window(), dt);
        renderDuelTracer(camera);
    }
}

void engineTickAftermathUi(Engine& engine, float dt)
{
    (void)dt;
    MimitaNet::CommunityMatchClient& match =
        MimitaNet::CommunityMatchClient::instance();
    static bool mutedForAftermath = false;
    static bool fatalShown = false;
    static bool loggedMissingSoundList = false;

    if (!match.aftermathLocal()) {
        mutedForAftermath = false;
        fatalShown = false;
        loggedMissingSoundList = false;
        return;
    }

    if (match.aftermathMuteAudio() && !mutedForAftermath) {
        AudioManager::instance().stopAll();
        MusicManager::instance().stopModeTrack();
        mutedForAftermath = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Audio, StructuredLevel::Important,
            "horror.aftermath.audio_muted", match.mode(),
            "existing game audio stopped for the local aftermath", 0, {});
    }

    if (match.aftermathStage() >= 2) {
        const Gamemode& gm = GamemodeRegistry::instance().get(match.mode());
        if (gm.aftermath.scareSounds.empty() && !loggedMissingSoundList) {
            loggedMissingSoundList = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Audio, StructuredLevel::Errors,
                "horror.aftermath.sound_list_missing", match.mode(),
                "active mode has no resolved aftermath scare sound list",
                0, nlohmann::json{{"mode", match.mode()}});
        }
        uint8_t index = 0xFF;
        while (match.takeAftermathSound(index)) {
            if (index < gm.aftermath.scareSounds.size()) {
                const std::string& sound = gm.aftermath.scareSounds[index];
                playSound(sound, 1.0f);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Audio, StructuredLevel::Important,
                    "horror.aftermath.scare_sound", match.mode(),
                    "played one local scare sound", 0,
                    nlohmann::json{{"mode", match.mode()},
                                   {"sound_index", index},
                                   {"sound", sound},
                                   {"serial", match.aftermathSoundSerial()}});
            }
        }
    }

    if (match.aftermathStage() == 3 && !fatalShown) {
        fatalShown = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "horror.aftermath.fatal_window", match.mode(),
            "local aftermath complete; showing fatal window and closing client",
            0, {});
        const bool dialogAllowed =
            match.aftermathFatalWindow() &&
            std::getenv("MIMITA_NO_FATAL_DIALOG") == nullptr;
        if (dialogAllowed) {
            MessageBoxA(nullptr,
                "666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666666",
                "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", MB_OK | MB_ICONERROR | MB_TASKMODAL);
        }
        glfwSetWindowShouldClose(engine.window(), GLFW_TRUE);
    }
}
