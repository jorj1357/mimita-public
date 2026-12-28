#include "main-init.h"
#include <nlohmann/json.hpp>
#include "game/window-bridge-module.h"
#include "main-systems.h"
#include "host/host-runtime.h"
#include "gui/ui-system-internal.h"
#include "gui/gui-bindings.h"
#include "gui/hud/chat-window.h"
#include "auth/auth-popup.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <random>
#include <memory>
#include "engine/engine.h"
#include "world/world.h"
#include "world/world-loader.h"
#include "world/world-gltf-loader.h"
#include "entities/player.h"
#include "npc/npc.h"
#include "npc/npc-combat.h"
#include "camera.h"
#include "input/input-state.h"
#include "input/input-poll.h"
#include "input/input-frame.h"
#include "input/input-commands.h"
#include "input/mouse-lock.h"
#include "render/render-world.h"
#include "render/post-fx.h"
#include "render/render-player.h"
#include "physics/physics-mini.h"
#include "physics/physics-debug-movement.h"
#include "physics/ray-utils.h"
#include "physics/movement/physics-collision.h"
#include "audio/audio.h"
#include "audio/hitmarker-audio.h"
#include "audio/music-manager.h"
#include "analytics/analytics-manager.h"
#include "gui/gui-main.h"
#include "gui/ui-system.h"
#include "gui/ui-scale.h"
#include "gui/gui-layout.h"
#include "gui/gui-editor.h"
#include "mapeditor/map-editor.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "gui/font-stuff/font-loader.h"
#include "game/game-state.h"
#include "game/game-cli.h"
#include "debug/debug-visuals.h"
#include "debug/debug-log.h"
#include "debug/transform-debug.h"
#include "debug/transform-debug-commands.h"
#include "debug/debug-diag.h"
#include "debug/log-manager.h"
#include "utils/pak-file.h"
#include "network/net_mode.h"
#include "network/multiplayer-context.h"
#include "devtools/dev-config.h"
#include "devtools/dev-overlay.h"
#include "devtools/dev-npc-selection.h"
#include "devtools/dev-teleport.h"
#include "devtools/dev-commands.h"
#include "devtools/terminal.h"
#include "devtools/account-config.h"
#include "devtools/npc-spawn-commands.h"
#include "devtools/dev-log-commands.h"
#include "devtools/dev-overlay-commands.h"
#include "ui/hitmarker.h"
#include "gui/hud/chat-bubble.h"
#include "effects/effect-part.h"
#include "replay/replay.h"
#include "replay/replay-export-ui.h"
#include "replay/replay-factory.h"
#include "shadow/shadow-config.h"
#include "shadow/shadow-render.h"
#include "shadow/shadow-commands.h"
#include "video/video-settings.h"
#include "video/outro.h"
#include "video/frame-pacer.h"
#include "video/video-commands.h"
#include "sim/sim-context.h"
#include "engine/engine-tick.h"
#include "combat/weapon-hit.h"
#include "combat/weapon-system.h"
#include "combat/weapon-registry.h"
#include "combat/death-system.h"
#include "void-death/void-death.h"
#include "crosshair/crosshair-commands.h"
#include "crosshair/crosshair-config.h"
#include "crosshair/crosshair-render.h"
#include "config/player-settings.h"
#include "avatar/avatar.h"
#include "avatar/avatar-commands.h"
#include "avatar/avatar-editor.h"
#include "avatar/avatar-drop-target.h"
#include "render/lighting-config.h"
#include "render/lighting-commands.h"
#include "render/postfx-commands.h"
#include "hot-reload/hot-reload-system.h"
#include "profile/local-profile-system.h"
#include "gui/menus/sign-in-menu.h"
#include "gui/menus/server-info-menu.h"
#include "gui/menus/online-menu.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <windows.h>
#include "game/duel.h"
#include "gui/menus/duel-config-menu.h"
#include "terminal/terminal-state.h"
#include "terminal/replay-commands.h"
#include "terminal/debug-commands.h"
#include "terminal/player-commands.h"
#include "terminal/weapon-commands.h"
#include "terminal/npc-commands.h"
#include "terminal/duel-commands.h"
#include "terminal/editor-commands.h"
#include "terminal/network-commands.h"
#include "perf/perf.h"
#include "replay/replay-export.h"
#include "debug/structured-log.h"
#include "effects/hitfx-commands.h"
#include "effects/hit-effects.h"
#include "game/gamemode-manager.h"
#include "gui/gui-editor-commands.h"
#include "camera/camera-commands.h"
#include "audio/music-commands.h"
#include "notifications/notifications.h"
#include "utils/tips.h"
#include <windows.h>

// Forward declaration from player-commands.cpp
void requestSendChatMessage(const std::string& message);

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;
extern Player* gpPlayer;
extern Camera* gpCamera;
extern World* gpWorld;
extern NpcSystem* gpNpcSystem;
extern WeaponSystem* gpWeapons;
extern bool* gpFreecamEnabled;
extern glm::vec3* gpDeathPosition;
extern int* gpSelectedEditorObject;
extern bool* gpEditorMode;
extern std::string* gpActiveGameMode;
extern std::string* gpActiveMapPath;
extern bool* gpWorldLoaded;
extern ReplayRingBuffer* gpReplayRecorder;
extern ReplayPlayer* gpReplayPlayer;
extern ReplayFactory* gpReplayFactory;
extern ReplayBrowser* gpReplayBrowser;
extern ReplayTimeline* gpReplayTimeline;
extern std::unordered_map<std::string, ActorChatState>* gpReplayChatStates;
extern std::vector<std::string>* gpReplayClipsCache;
extern std::unordered_map<int, std::string>* gpCommandBinds;
extern std::unordered_map<int, bool>* gpBindPrev;
extern DuelConfig* gpDuelConfig;
extern MimitaNet::MultiplayerContext* gpMpContext;
extern GameState* gpGameState;
extern bool gReplayExportRenderMode;
extern bool gReplayCinematicMode;
extern bool gNetPresentationDebug;
extern bool gNetDebugEntities;
extern bool gMainmenuDebug;

extern std::unordered_map<std::string, std::unique_ptr<Player>>* gpReplayActorModels;
extern std::unordered_map<std::string, WeaponViewModel>* gpReplayWeaponModels;

extern Renderer* gRenderer;
extern bool gAiLaunchMode;
extern bool gUnlockCursorOnLaunch;

void gameInit(int argc, char** argv, Engine& engine)
{
    printf("[MAIN] start\n");

    
    StructuredLogger::instance().init();
    AnalyticsManager::instance().init(LocalProfileSystem::instance().currentUsername());
#ifndef MIMITA_GAME_DLL
    mimita::host::HostRuntime::instance().startFromEnvironment();
    printf("[LOG] Active log path: %s\n", LogManager::instance().path().c_str());
#endif
    printf("[LOG] Console output enabled\n");
    printf("[LOG] File logging enabled\n");
    printf("[LOG] Mirroring console -> file\n");

    if (!engine.renderer) {
        printf("[MAIN] before engine.init\n");
        engine.init(1024, 768, "mimita.exe");
        printf("[MAIN] after engine.init\n");
    }

    mimita::game::hostSetCursorMode(0);

    guiBindingsSetWindow(engine.window());
    glfwSetWindowUserPointer(engine.window(), &engine);
#ifndef MIMITA_GAME_DLL
    glfwSetCharCallback(engine.window(), [](GLFWwindow*, unsigned int codepoint) {
        authPopupHandleChar(codepoint);
        signInMenuHandleChar(codepoint);
        if (avatarEditorHandleChar(codepoint)) return;
        serverInfoMenuHandleChar(codepoint);
        onlineMenuHandleChar(codepoint);
        handleChatWindowChar(gChatWindowState, codepoint);
        if (MapEditor::instance().handleChar(codepoint)) return;
        guiBindingsHandleChar(codepoint);
        Terminal::instance().handleChar(codepoint);
        GuiEditor::instance().handleChar(codepoint);
    });
    glfwSetKeyCallback(engine.window(), [](GLFWwindow* win, int key, int scancode, int action, int mods) {
        (void)scancode;
        if (action == GLFW_PRESS || action == GLFW_REPEAT) {
            authPopupHandleKey(key, action);
            signInMenuHandleKey(key, action);
            if (avatarEditorHandleKey(key, action, mods)) return;
            serverInfoMenuHandleKey(key, action, mods);
            onlineMenuHandleKey(key, action);
            std::string chatMsg;
            bool consumed = handleChatWindowKey(gChatWindowState, key, action, mods,
                win, gChatUiTickClock, chatMsg);
            if (!chatMsg.empty())
                requestSendChatMessage(chatMsg);
            if (consumed) return;
            guiBindingsHandleKey(key, action, mods);
            Terminal::instance().handleKey(key, mods);
        }
    });
    glfwSetScrollCallback(engine.window(), [](GLFWwindow* win, double, double yOffset) {
        const bool ctrlHeld =
            glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
            glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
        if (ctrlHeld) {
            UiScale::adjustWheel(yOffset, "ctrl_wheel");
            return;
        }
        Terminal::instance().handleScroll(yOffset);
        UISys::gScrollYOffset = yOffset;
    });
    glfwSetDropCallback(engine.window(), [](GLFWwindow*, int count, const char** paths) {
        avatarEditorHandleDrop(count, paths);
    });
#endif

    printf("[MAIN] after glfwSetInputMode\n");

    fontInit();
    printf("[MAIN] after fontInit()\n");
    uiInit(engine.window());
    initAvatarDropTarget(engine.window());
    printf("[MAIN] after uiInit()\n");
    DebugVis::init(engine.window());
    DebugVis::loadConfig();
    Debug::startupReport();
    printf("[MAIN] after DebugVis::init()\n");

    gameInitSubsystems(engine);

    NotificationSystem::instance().loadConfig();
    NotificationSystem::instance().loadGuiConfig();
    NotificationSystem::instance().loadTipsConfig();
    NotificationSystem::instance().loadDevTimerTipsConfig();
    Tips::load();
    NotificationSystem::instance().pushBuildNotice();

    if (gUnlockCursorOnLaunch) {
        MouseLock::set(engine.window(), false);
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::Gui, StructuredLevel::Important)) {
            nlohmann::json fields = {
                {"unlock_cursor_on_launch", true},
                {"mouse_lock_locked", MouseLock::locked()},
                {"cursor_mode", mimita::game::hostCursorMode()}
            };
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "cursor.launch_policy", "CURSOR_LAUNCH",
                "Startup flag requested an unlocked gameplay cursor", 0,
                fields, __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Apply the AI/dev launch preference after all normal client startup work
    // has finished. Earlier iconification can be undone by later window/UI
    // initialization; doing it here leaves the window restorable and playable
    // without taking over the desktop.
    if (gAiLaunchMode) {
        HWND hwnd = glfwGetWin32Window(engine.window());
        if (hwnd)
            ShowWindow(hwnd, SW_SHOWMINIMIZED);
        glfwPollEvents();
    }
}

