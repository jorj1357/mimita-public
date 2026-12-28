// C:\important\quiet\n\mimita-priv-v7\src\gui\gui-main.h
// mar 8 2026
/**
 * purpose
 * expose ONE function:
 * guiMain(args)
 *
 * this file DOES:
 * - orchestrate gui menu flow
 *
 * this file DOES NOT:
 * - implement button drawing
 * - implement individual menus
 */

#pragma once
// Rule: R-COMMUNITY-PRESET-01 (shared preset launch entry point).
#include <GLFW/glfw3.h>
#include "network/server-listen-state.h"
#include "game/game-state.h"
#include "network/server.h"
#include <string>

struct DuelConfigResult;

enum GuiMenuState
{
    GUI_MENU_MAIN,
    GUI_MENU_SETTINGS,
    GUI_MENU_SANDBOX_MAPS,
    GUI_MENU_SERVERS,
    GUI_MENU_DUEL_CONFIG,
    GUI_MENU_SERVER_INFO,
    GUI_MENU_SIGN_IN,
    GUI_MENU_HELP,
    GUI_MENU_FRIENDS,
    GUI_MENU_PLAY,
    GUI_MENU_PRACTICE,
    GUI_MENU_REPLAY,
    GUI_MENU_AVATAR_CREATOR,
    GUI_MENU_CREATE,
    GUI_MENU_CREATE_3D,
    GUI_MENU_CREATE_VIDEO,
    GUI_MENU_CREATE_FLOW,
    GUI_MENU_VIDEO_EDITOR,
    GUI_MENU_MY_CREATIONS,
    GUI_MENU_BOMB_TAG_CONFIG,
    GUI_MENU_COMPETITIVE,
    GUI_MENU_COMPETITIVE_RESULT,
    GUI_MENU_LEADERBOARD,
    GUI_MENU_AUTH,
    GUI_MENU_LOGIN,
};

extern GuiMenuState gGuiMenuState;

void guiMain(GLFWwindow* win, GameState& state);
void guiTickPendingServerRoomCode(GameState& state);
DuelConfigResult getPendingDuelConfig();
void clearPendingDuelConfig();

#include "game/bomb-tag-config.h"
extern BombTagConfigResult gPendingBombTagConfig;
BombTagConfigResult getPendingBombTagConfig();
void clearPendingBombTagConfig();

struct SandboxMapSelection
{
    bool shouldStart = false;
    std::string mapPath;
};
SandboxMapSelection getPendingSandboxMapSelection();
void clearPendingSandboxMapSelection();
void reportSandboxMapLoadResult(const std::string& message, bool success);

// Creator project launch requested by the Create screen or a terminal command.
// The engine consumes it while entering GAME_PLAYING, loads the project map into
// the live world, and activates the Map Editor.
struct CreatorProjectLaunch
{
    bool shouldStart = false;
    bool playtest = false;
    std::string action = "create"; // create | edit | play_local
    std::string projectId;
    std::string mapId;
    std::string title;
    std::string workingPath;
    std::string baseMapPath;
    std::string initialVersion;
    std::string manifestHash;
    std::string floorId;
    std::string spawnId;
};
void requestCreatorProjectLaunch(const CreatorProjectLaunch& info);
CreatorProjectLaunch takeCreatorProjectLaunch();

// 7 22 2026 1225 
/**
 * The UI should not decide between ICE, 
 * localhost, token, or direct UDP. It should only say:
 * join this room
 */
struct MultiplayerConnectInfo
{
    bool shouldConnect = false;
    std::string roomCode;
    // Optional process-launch identity. Empty keeps the authenticated profile
    // display name used by normal GUI joins.
    std::string playerName;
    // Direct UDP join target (e.g. "127.0.0.1:1357") used by the
    // --connect launcher path. When set, the client joins directly
    // instead of doing an ICE room-code connect.
    std::string directAddress;
    // Map to load on the connecting client so it matches the server.
    std::string mapName;
    std::string serverName;
    bool passwordProtected = false;
    // Password for private servers (entered via popup).
    std::string password;
    std::string noticeId;
    std::string joinRequestId;
    std::string source;
    uint64_t activatedMs = 0;
};
MultiplayerConnectInfo getPendingMultiplayerConnect();
void setPendingMultiplayerConnect(const MultiplayerConnectInfo& info);
void clearPendingMultiplayerConnect();

struct ServerJoinRequest
{
    std::string roomCode;
    std::string serverName;
    std::string mapName;
    std::string noticeId;
    std::string joinRequestId;
    std::string source = "notice";
    bool passwordProtected = false;
    std::string password;
};
bool queueServerJoin(const ServerJoinRequest& request);
void cancelPendingServerJoin(const std::string& reason);

struct ExternalServerProcessStatus
{
    bool launched = false;
    bool running = false;
    uint32_t processId = 0;
    uint16_t port = 1357;
    uint64_t uptimeMs = 0;
    std::string roomCode;
    std::string serverName;
    std::string mapName;
};

ExternalServerProcessStatus getExternalServerProcessStatus();

// ── Duel host server helpers (used by the duels queue module) ───────
// Launch a headless duel server process with the given map. Returns false if
// a server is already running. The room code is written to a temp file that
// pollDuelServerRoomCode reads once the process registers it.
bool launchDuelHostServer(const std::string& mapName);
// Non-blocking: returns true (and fills outCode) when the launched duel server
// has written its room code file.
bool pollDuelServerRoomCode(std::string& outCode);
// Terminate a launched duel/community server process and clean up its files.
void stopExternalServerProcess();

// Start a community server through the same external-process path used by the
// Online menu, then immediately queue a localhost join for terminal callers.
// The child inherits the client's runtime identity environment so the client
// and server pass the identity guard as one launch session.
bool launchServerPresetAndJoin(const MimitaNet::ServerLaunchSettings& settings);
bool launchConfiguredServerPreset(const std::string& presetId, std::string& error);

namespace MimitaNet {
struct ListenServerState;
}
MimitaNet::ListenServerState* getListenServerState();
