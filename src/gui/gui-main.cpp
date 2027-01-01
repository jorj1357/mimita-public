// 08 21 2026, 12 00
#include "network/multiplayer-context.h"
#include "network/server-listen-state.h"
#include "game/duel.h"
#include "game/window-bridge-module.h"
/* purpose
* Orchestrates menu rendering, menu transitions, and menu-specific 3D previews.
* Draws the avatar creator preview through the shared preview camera owner.
* Preserves menu UI behavior while the avatar preview uses free look.
* DOES NOT own avatar data, preview camera configuration, or terminal commands.
* DOES NOT update gameplay camera movement.
* DOES NOT persist avatar-creator free-look state.
* Rule: R-NET-JOIN-01 (local server startup and join ordering).
* Rule: R-COMMUNITY-PRESET-01 (configured preset launch).
*/

#include "gui-main.h"

#include <shellapi.h>
#include <ctime>
#include "game/resident-state-module.h"
#include "game/transport-session-bridge-module.h"
#include "game/socket-bridge-module.h"
#include "menus/main-menu.h"
#include "menus/menu-avatar-preview.h"
#include "menus/play-menu.h"
#include "menus/online-menu.h"
#include "menus/practice-menu.h"
#include "menus/settings-menu.h"
#include "menus/debug-menu.h"
#include "menus/duel-config-menu.h"
#include "menus/server-info-menu.h"
#include "menus/sign-in-menu.h"
#include "menus/login-menu.h"
#include "password-popup.h"
#include "auth/auth-system.h"
#include "auth/auth-controller.h"
#include "auth/auth-popup.h"
#include "duel/duel-queue.h"
#include "gamemode/gamemode-map-pool.h"
#include "gamemode/gamemode.h"
#include "menus/sandbox-map-menu.h"
#include "menus/help-menu.h"
#include "menus/friends-menu.h"
#include "social/social-client.h"
#include "network/community-server-config.h"
#include "game/bomb-tag-config.h"
#include "map/map-catalog.h"
#include "mapeditor/map-editor-projects.h"
#include "worldproject/world-project-store.h"
#include "project/project-catalog.h"
#include "config/runtime-paths.h"
#include "avatar/avatar-editor.h"
#include "avatar/avatar.h"
#include "entities/player.h"
#include "competitive/competitive.h"
#include "competitive/competitive-ui.h"
#include "competitive/competitive-match.h"
#include "leaderboard/leaderboard-ui.h"
#include "ui-system.h"
#include "gui-editor.h"
#include "notifications/notifications.h"
#include "update/update-client.h"
#include "camera.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "render/render-player.h"
#include "render/lighting-config.h"
#include "gui-layout.h"
#include "gui-element-render.h"
#include "gui-coord.h"
#include "audio/music-manager.h"
#include "analytics/analytics-manager.h"
#include "input/input-commands.h"
#include "replay/replay-factory.h"
#include "replay/replay.h"
#include "creative/creative-kernel.h"
#include "luau/luau-app-ui.h"
#include "luau/luau-script-host.h"
#include "terminal/terminal-state.h"
#include "devtools/terminal.h"
#include "renderer/renderer.h"
#include "network/server.h"
#include "network/server-presets.h"
#include "network/server-browser.h"
#include "network/coordinator-client.h"
#include "gui-bindings.h"
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include <shellapi.h>
#include <windows.h>
#include "render/render-command.h"
#include "render/world-shader.h"

namespace r = mimita::game::render;

GuiMenuState gGuiMenuState = GUI_MENU_AUTH;

extern Renderer* gRenderer;

// The game logger is a bridge. Read the resident logger's exported path
// from the Win32 environment, including values set after CRT startup.
static std::string serverLaunchEnvironmentValue(const char* name)
{
    const DWORD size = GetEnvironmentVariableA(name, nullptr, 0);
    if (!size) return {};
    std::string value(size, '\0');
    const DWORD length = GetEnvironmentVariableA(name, value.data(), size);
    if (!length || length >= size) return {};
    value.resize(length);
    return value;
}

class ScopedServerJournalEnvironment
{
public:
    ScopedServerJournalEnvironment(const std::string& eventsPath,
                                   const std::string& instanceId,
                                   const std::string& launchId,
                                   const std::string& runId,
                                   const std::string& runMetadata)
    {
        set("MIMITA_EVENTS_FILE", eventsPath.c_str());
        set("MIMITA_INSTANCE_ID", instanceId.c_str());
        set("MIMITA_PROCESS_ROLE", "server");
        set("MIMITA_LAUNCH_ID", launchId.c_str());
        set("MIMITA_RUN_ID", runId.c_str());
        set("MIMITA_RUN_METADATA", runMetadata.c_str());
    }

    ~ScopedServerJournalEnvironment()
    {
        for (auto it = previous.rbegin(); it != previous.rend(); ++it)
        {
            const char* value = it->second.first ? it->second.second.c_str() : nullptr;
            _putenv_s(it->first.c_str(), value ? value : "");
            SetEnvironmentVariableA(it->first.c_str(), value);
        }
    }

private:
    void set(const char* name, const char* value)
    {
        const std::string oldValue = serverLaunchEnvironmentValue(name);
        previous.push_back({name, {!oldValue.empty(), oldValue}});
        // CreateProcess inherits the Win32 process environment, while the
        // child's getenv() sees the CRT copy. Update both so the server journal
        // identity cannot silently fall back to the client's journal.
        _putenv_s(name, value);
        SetEnvironmentVariableA(name, value);
    }

    std::vector<std::pair<std::string, std::pair<bool, std::string>>> previous;
};

// Set up lighting uniforms for player preview rendering
static void setupPlayerPreviewLighting()
{
    if (!gRenderer) return;
    if (!r::worldShader().ensureLoaded()) return;
    auto& shader = r::worldShader();
    r::useProgram(shader.program());
    auto ul = [&](const char* name) { return shader.uniform(name); };
    r::uniform1i(ul("uUseColor"), 0);
    r::uniform1i(ul("uTex"), 0);
    r::uniform1i(ul("uDebugView"), 0);
    r::uniform1i(ul("uShadowsEnabled"), 0);
    // Brighter preview lighting (separate from world config)
    r::uniform3f(ul("uLightDir"), -0.35f, -0.1f, -1.0f);
    r::uniform3f(ul("uAmbientColor"), 1.0f, 1.0f, 1.0f);
    r::uniform1f(ul("uAmbientStrength"), 0.65f);
    r::uniform1f(ul("uDiffuseStrength"), 0.75f);
    r::uniform1f(ul("uEdgeDarkness"), 0.05f);
    r::uniform1f(ul("uEdgeWidth"), 0.8f);
    r::uniform1f(ul("uAODarkness"), 0.03f);
    r::uniform1f(ul("uAOContrast"), 0.6f);
    r::uniform1f(ul("uTextureContrast"), 1.10f);
    r::uniform1f(ul("uTextureBrightness"), 1.40f);
    r::uniform3f(ul("uTint"), 1.0f, 1.0f, 1.0f);
}

static const char* layoutFileForMenu(GuiMenuState state)
{
    switch (state) {
        case GUI_MENU_MAIN:         return "config/gui/main-menu.json";
        case GUI_MENU_PLAY:         return "config/gui/play-menu.json";
        case GUI_MENU_PRACTICE:     return "config/gui/practice-menu.json";
        case GUI_MENU_SANDBOX_MAPS: return "config/gui/sandbox-map-menu.json";
        case GUI_MENU_SETTINGS:     return "config/gui/settings-menu.json";
        case GUI_MENU_SERVERS:      return "config/gui/community-menu.json";
        case GUI_MENU_DUEL_CONFIG:  return "config/gui/duel-config-menu.json";
        case GUI_MENU_SERVER_INFO:  return "config/gui/server-info-menu.json";
        case GUI_MENU_SIGN_IN:      return "config/gui/sign-in-menu.json";
        case GUI_MENU_HELP:         return "config/gui/help-menu.json";
        case GUI_MENU_FRIENDS:      return "config/gui/friends-menu.json";
        case GUI_MENU_REPLAY:       return "config/gui/replay-menu.json";
        case GUI_MENU_AVATAR_CREATOR: return "config/gui/avatar-creator.json";
        case GUI_MENU_CREATE:         return "config/gui/create-menu.json";
        case GUI_MENU_CREATE_3D:      return "config/gui/create-3d-menu.json";
        case GUI_MENU_CREATE_VIDEO:   return "config/gui/create-video-menu.json";
        case GUI_MENU_CREATE_FLOW:    return "config/gui/create-flow-menu.json";
        case GUI_MENU_VIDEO_EDITOR:   return "config/gui/create-video-menu.json";
        case GUI_MENU_MY_CREATIONS:   return "config/gui/my-creations-menu.json";
        case GUI_MENU_BOMB_TAG_CONFIG: return "config/gui/bomb-tag-config.json";
        case GUI_MENU_COMPETITIVE:      return "config/gui/competitive-menu.json";
        case GUI_MENU_COMPETITIVE_RESULT: return "config/gui/competitive-result.json";
        case GUI_MENU_AUTH:            return "config/gui/main-menu.json";
        case GUI_MENU_LOGIN:           return "config/gui/login-menu.json";
    }
    return "config/gui/main-menu.json";
}

static DuelConfigResult gPendingDuelConfig{};
BombTagConfigResult gPendingBombTagConfig{};
BombTagConfigResult getPendingBombTagConfig() { return gPendingBombTagConfig; }
void clearPendingBombTagConfig() { gPendingBombTagConfig = BombTagConfigResult{}; }
static bool gServerRunning = false;
#ifdef MIMITA_GAME_DLL
static MimitaNet::ListenServerState& listenServerState() {
    static MimitaNet::ListenServerState* state = nullptr;
    if (!state) state = mimita::game::hostListenServerState();
    return *state;
}
#define gListenServer listenServerState()
#else
static MimitaNet::ListenServerState gListenServer;
#endif
static MimitaNet::ServerLaunchSettings gServerLaunchSettings;
static bool gServerWeaponSetAuto = true;
static char gServerAddress[64] = "127.0.0.1:1357";
static MultiplayerConnectInfo gPendingConnect{};
static ServerJoinRequest gPasswordJoinRequest{};
static SandboxMapSelection gPendingSandboxMap{};
static CreatorProjectLaunch gPendingCreatorProject{};
static PROCESS_INFORMATION gServerProcessInfo{};
static bool gServerProcessLaunched = false;
static uint64_t gServerProcessLaunchMs = 0;
static std::string gServerInstanceId;
static std::string gServerEventsPath;
static std::streamoff gServerEventsReadOffset = 0;
static std::string gServerLastStartupEvent;
static uint64_t gServerStartupProgressMs = 0;
static bool gServerLoggerReady = false;
static DWORD gLastLoggedServerExitPid = 0;
static bool gServerStartupStallReported = false;
static std::string gPendingServerRoomFilePath;
static uint64_t gPendingServerRoomFileStartMs = 0;
static uint64_t gLastServerRoomFilePollMs = 0;
static bool gWaitingForServerRoomCode = false;
static bool gServerLocalGameplayReady = false;
static bool gPendingLocalServerJoin = false;
static bool gPendingLocalServerJoinEntersGameplay = false;
static MultiplayerConnectInfo gDeferredLocalServerConnect;
static std::streamoff gServerReadinessReadOffset = 0;
static std::string gPendingLocalJoinFallbackRoomCode;
static uint64_t gPendingLocalJoinFallbackStartMs = 0;

// Resolve the online menu's map selection to the actual map file stem.
// The dropdown stores display names (e.g. "Mimita Memorial"); the engine,
// server process, and connecting clients all need the real file stem
// (e.g. "mimita-memorial"). An empty/unmatched selection falls back to the
// dropdown's displayed default (the first map in the catalog).
static std::string resolveServerMapId(const std::string& selection)
{
    MapCatalogResult catalog = scanMapCatalog();

    auto lower = [](std::string s) {
        for (char& c : s)
            c = (char)std::tolower((unsigned char)c);
        return s;
    };
    auto stem = [](const std::string& path) {
        std::string r = path;
        size_t slash = r.find_last_of("/\\");
        if (slash != std::string::npos)
            r = r.substr(slash + 1);
        if (r.size() > 4 && r.compare(r.size() - 4, 4, ".glb") == 0)
            r = r.substr(0, r.size() - 4);
        return r;
    };

    const std::string target = lower(selection);
    if (!target.empty())
    {
        for (const MapCatalogEntry& m : catalog.maps)
        {
            const std::string s = stem(m.assetPath);
            if (lower(m.displayName) == target || lower(s) == target ||
                lower(m.assetPath) == target)
                return s;
        }
    }

    if (!catalog.maps.empty())
        return stem(catalog.maps[0].assetPath);
    return "funworld3";
}

static void readServerSettingsFromBindings()
{
    GuiBindings& b = GuiBindings::instance();
    std::string name = b.get("server.name", "MiMITA Server");
    std::string mapName = resolveServerMapId(b.get("server.map"));
    std::string playerLimitStr = b.get("server.player_limit", "999");
    std::string npcsStr = b.get("server.startup_npcs", "true");
    std::string npcCountStr = b.get("server.startup_npc_count", "1");
    std::string privacy = b.get("server.privacy", "Public (no password)");
    std::string mode = b.get("server.mode", "Sandbox");
    std::string weaponSet = b.get("server.weapon_set", "Set 1: Stable weapons");
    std::string rotation = b.get("server.map_rotation_minutes", "15");

    gServerLaunchSettings.serverName = name;
    gServerLaunchSettings.mapName = mapName;
    gServerLaunchSettings.maxPlayers = (uint32_t)std::max(1, std::atoi(playerLimitStr.c_str()));
    gServerLaunchSettings.passwordProtected =
        privacy.find("Private") != std::string::npos;
    gServerLaunchSettings.password = b.get("server.password");
    gServerLaunchSettings.hostPlayerName = AuthSystem::instance().displayName();
    const MimitaNet::CommunityMode* selectedMode =
        MimitaNet::CommunityServerConfig::instance().modeByName(mode);
    gServerLaunchSettings.gameMode = selectedMode ? selectedMode->id : "sandbox";
    if (selectedMode && selectedMode->privateByDefault) {
        gServerLaunchSettings.passwordProtected = true;
        b.set("server.privacy", "Private (with password)");
    }
    if (selectedMode && selectedMode->maxPlayers > 0)
        gServerLaunchSettings.maxPlayers = std::min<uint32_t>(
            gServerLaunchSettings.maxPlayers, (uint32_t)selectedMode->maxPlayers);
    gServerWeaponSetAuto = weaponSet.rfind("Auto", 0) == 0 || weaponSet.empty();
    gServerLaunchSettings.weaponSetId = weaponSet.rfind("Set ", 0) == 0
        ? std::max(1, std::atoi(weaponSet.c_str() + 4)) : 1;
    gServerLaunchSettings.weaponSetExplicit = !gServerWeaponSetAuto;
    gServerLaunchSettings.autoMapRotation =
        b.get("server.auto_map_rotation", "true") == "true";
    gServerLaunchSettings.mapRotationMinutes =
        (uint32_t)std::clamp(std::atoi(rotation.c_str()), 1, 9999);
    gServerLaunchSettings.discordNotification =
        b.get("server.discord_notification", "true") == "true";
    gServerLaunchSettings.startupNpcsEnabled =
        npcsStr == "true" ||
        npcsStr == "1" ||
        npcsStr == "yes" ||
        npcsStr == "on";
    int npcCount = std::atoi(npcCountStr.c_str());
    if (npcCount < 1) npcCount = 1;
    if (npcCount > 999) npcCount = 999;
    gServerLaunchSettings.startupNpcCount = (uint32_t)npcCount;
    gServerLaunchSettings.port = MimitaNet::DEFAULT_PORT;
    gServerLaunchSettings.resolvedMapPath = "assets/maps/" + mapName + ".glb";

    printf("[COMMUNITY SERVER START] requestedMap=%s serverName=%s maxPlayers=%u npcs=%d count=%u\n",
           mapName.c_str(), gServerLaunchSettings.serverName.c_str(),
           gServerLaunchSettings.maxPlayers,
           (int)gServerLaunchSettings.startupNpcsEnabled, gServerLaunchSettings.startupNpcCount);

    printf(
        "[SERVER SETTINGS AUTHORITATIVE] "
        "startupNpcsBinding=\"%s\" enabled=%d count=%u\n",
        npcsStr.c_str(),
        (int)gServerLaunchSettings.startupNpcsEnabled,
        gServerLaunchSettings.startupNpcCount);
}

static uint16_t selectServerPort(uint16_t preferredPort)
{
    if (!MimitaNet::netStartup())
        return 0;

    auto probe = [](uint16_t requestedPort, uint16_t& selectedPort) {
        SOCKET socketHandle = static_cast<SOCKET>(mimita::game::openUdpSocket());
        if (socketHandle == INVALID_SOCKET)
            return false;

        const bool exclusiveSet = mimita::game::setSocketExclusive(socketHandle, true);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(requestedPort);
        bool available = exclusiveSet && mimita::game::bindSocket(socketHandle, &address);
        if (available && requestedPort == 0)
        {
            available = mimita::game::getSocketLocalAddress(socketHandle, &address);
        }
        if (available)
            selectedPort = ntohs(address.sin_port);
        mimita::game::closeSocket(socketHandle);
        return available;
    };

    uint16_t selectedPort = 0;
    if (!probe(preferredPort, selectedPort) && !probe(0, selectedPort))
        selectedPort = 0;
    MimitaNet::netShutdown();
    return selectedPort;
}

static bool launchServerProcess(MimitaNet::ServerLaunchSettings& settings)
{
    gPendingLocalJoinFallbackRoomCode.clear();
    gPendingLocalJoinFallbackStartMs = 0;
    const uint16_t requestedPort = settings.port;
    settings.port = selectServerPort(requestedPort);
    if (settings.port == 0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "network.gui-server.port-selection-failed", "",
            "could not select an exclusive UDP port for the new server", 0,
            {{"requested_port", requestedPort}}, __FILE__, __LINE__, __func__);
        return false;
    }

    char exePath[MAX_PATH];
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);

    // Generate a temp file path for the server to write its room code
    char tempPath[MAX_PATH];
    char tempFile[MAX_PATH];
    if (!GetTempPathA(MAX_PATH, tempPath) ||
        !GetTempFileNameA(tempPath, "mimita_room_", 0, tempFile))
    {
        printf("[SERVER LAUNCH] GetTempFileName failed error=%d\n", (int)GetLastError());
        return false;
    }
    std::string roomFilePath(tempFile);
    // Ensure file is empty at start
    FILE* clearFile = fopen(roomFilePath.c_str(), "w");
    if (clearFile) fclose(clearFile);

    std::string args = "\"" + std::string(exePath) + "\""
        + " --server"
        + " --bind 0.0.0.0:" + std::to_string(settings.port)
        + " --name \"" + settings.serverName + "\""
        + " --map \"" + settings.mapName + "\""
        + " --host-player \"" + settings.hostPlayerName + "\""
        + " --max-players " + std::to_string(settings.maxPlayers)
        + " --mode \"" + settings.gameMode + "\""
        + (gServerWeaponSetAuto ? std::string() :
           " --weapon-set " + std::to_string(settings.weaponSetId))
        + (settings.autoMapRotation ? "" : " --no-map-rotation")
        + " --map-rotation-minutes " + std::to_string(settings.mapRotationMinutes)
        + (settings.discordNotification ? "" : " --no-discord-notification")
        + " --password-protected " + std::string(settings.passwordProtected ? "1" : "0")
        + " --password \"" + settings.password + "\""
        + " --room-file \"" + roomFilePath + "\""
        + (settings.startupNpcsEnabled
            ? " --npcs " + std::to_string(settings.startupNpcCount)
            : " --no-npcs")
        + (settings.duelMode
            ? " --duel --gamemode \"" + settings.gamemodeId + "\""
            : "");

    STARTUPINFOA si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOW;

    // Keep the hosted server in this run but give it a separate process journal.
    const std::string clientEventsPath =
        serverLaunchEnvironmentValue("MIMITA_EVENTS_FILE");
    gServerInstanceId.clear();
    gServerEventsPath.clear();
    if (clientEventsPath.empty())
    {
        printf("[SERVER LAUNCH] host journal path unavailable\n");
        DeleteFileA(tempFile);
        return false;
    }
    if (!clientEventsPath.empty())
    {
        std::error_code pathError;
        const std::filesystem::path clientPath(clientEventsPath);
        std::filesystem::path runDirectory = clientPath.parent_path();
        const std::string parentName = runDirectory.filename().string();
        if (parentName.rfind("client-", 0) == 0 ||
            parentName.rfind("server-", 0) == 0 ||
            parentName.rfind("server-gui-", 0) == 0)
            runDirectory = runDirectory.parent_path();
        std::string runId = serverLaunchEnvironmentValue("MIMITA_RUN_ID");
        if (runId.empty()) runId = runDirectory.filename().string();
        if (runId.empty())
        {
            printf("[SERVER LAUNCH] host run identity unavailable\n");
            DeleteFileA(tempFile);
            return false;
        }
        gServerInstanceId = "server-gui-" + std::to_string(MimitaNet::nowMs());
        const std::string serverLaunchId = gServerInstanceId;
        const std::filesystem::path serverJournal =
            runDirectory / gServerInstanceId / "events.jsonl";
        std::filesystem::create_directories(serverJournal.parent_path(), pathError);
        if (!pathError)
            gServerEventsPath = std::filesystem::absolute(serverJournal, pathError).string();
        if (pathError)
        {
            printf("[SERVER LAUNCH] failed to prepare server journal error=%d\n",
                   pathError.value());
            DeleteFileA(tempFile);
            return false;
        }
        else
        {
            printf("[SERVER LAUNCH] server events file: %s\n", gServerEventsPath.c_str());
            nlohmann::json serverRunMetadata = nlohmann::json::object();
            const std::string inheritedMetadata =
                serverLaunchEnvironmentValue("MIMITA_RUN_METADATA");
            if (!inheritedMetadata.empty())
            {
                try { serverRunMetadata = nlohmann::json::parse(inheritedMetadata); }
                catch (const std::exception&) { serverRunMetadata = nlohmann::json::object(); }
            }
            serverRunMetadata["instance_id"] = gServerInstanceId;
            serverRunMetadata["role"] = "server";
            serverRunMetadata["process"] = "server";
            serverRunMetadata["process_role"] = "server";
            serverRunMetadata["journal_path"] = gServerEventsPath;
            serverRunMetadata["events_path"] = gServerEventsPath;
            serverRunMetadata["run_id"] = runId;
            serverRunMetadata["map"] = settings.mapName;
            serverRunMetadata["mode"] = settings.gameMode;
            ScopedServerJournalEnvironment serverJournalEnvironment(
                gServerEventsPath, gServerInstanceId, serverLaunchId,
                runId, serverRunMetadata.dump());
            if (!CreateProcessA(nullptr, &args[0], nullptr, nullptr, FALSE,
                                CREATE_NEW_CONSOLE, nullptr, nullptr, &si,
                                &gServerProcessInfo))
            {
                printf("[SERVER LAUNCH] CreateProcess failed error=%d\n",
                       (int)GetLastError());
                DeleteFileA(tempFile);
                return false;
            }
        }
    }

    printf("[SERVER LAUNCH] launched server process pid=%lu\n",
           (unsigned long)gServerProcessInfo.dwProcessId);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.gui-server.launch", std::to_string(gServerProcessInfo.dwProcessId),
        "launched local authoritative server on an exclusive UDP port", 0,
        {{"server_pid", gServerProcessInfo.dwProcessId},
         {"server_instance_id", gServerInstanceId},
         {"client_events_jsonl", clientEventsPath},
         {"server_events_jsonl", gServerEventsPath},
         {"requested_port", requestedPort}, {"selected_port", settings.port},
         {"map", settings.mapName}, {"mode", settings.gameMode}},
        __FILE__, __LINE__, __func__);

    printf("[SERVER LAUNCH ARGS] npcFlag=%s\n",
           settings.startupNpcsEnabled
               ? ("--npcs " + std::to_string(settings.startupNpcCount)).c_str()
               : "--no-npcs");
    gServerProcessLaunched = true;
    gServerProcessLaunchMs = MimitaNet::nowMs();
    gServerEventsReadOffset = 0;
    gServerLastStartupEvent.clear();
    gServerStartupProgressMs = MimitaNet::nowMs();
    gServerLoggerReady = false;
    gServerLocalGameplayReady = false;
    gServerReadinessReadOffset = 0;
    gLastLoggedServerExitPid = 0;
    gServerStartupStallReported = false;

    // Store the pending room file path for async polling
    gPendingServerRoomFilePath = roomFilePath;
    gPendingServerRoomFileStartMs = MimitaNet::nowMs();
    gLastServerRoomFilePollMs = 0;
    gWaitingForServerRoomCode = true;

    printf("[ROOM CODE WAIT START] path=%s processId=%lu\n",
           gPendingServerRoomFilePath.c_str(),
           (unsigned long)gServerProcessInfo.dwProcessId);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.room-code.wait.started",
        std::to_string(gServerProcessInfo.dwProcessId),
        "waiting for dedicated server room registration", 0,
        nlohmann::json{{"server_pid", gServerProcessInfo.dwProcessId},
                       {"timeout_ms", 60000},
                       {"map", settings.mapName},
                       {"mode", settings.gameMode}},
        __FILE__, __LINE__, __func__);

    return true;
}

static void stopServerProcess();

static void queueLocalServerClientJoin(
    const MimitaNet::ServerLaunchSettings& settings,
    bool enterGameplay = false)
{
    MultiplayerConnectInfo connect;
    connect.shouldConnect = true;
    connect.directAddress = "127.0.0.1:" + std::to_string(settings.port);
    connect.mapName = settings.mapName;
    connect.serverName = settings.serverName;
    connect.playerName = settings.hostPlayerName.empty()
        ? AuthSystem::instance().displayName() : settings.hostPlayerName;
    connect.passwordProtected = settings.passwordProtected;
    connect.password = settings.password;

    if (gListenServer.active || gServerLocalGameplayReady)
    {
        gPendingConnect = connect;
        gPendingLocalServerJoin = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.gui-server.local-join-queued", "",
            "queued local client join after server gameplay readiness", 0,
            {{"address", connect.directAddress}, {"map", connect.mapName},
             {"server_ready", true}},
            __FILE__, __LINE__, __func__);
        return;
    }

    gPendingConnect = {};
    gDeferredLocalServerConnect = std::move(connect);
    gPendingLocalServerJoin = true;
    gPendingLocalServerJoinEntersGameplay = enterGameplay;
    onlineMenuSetServerCode("Creating room...");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.gui-server.local-join-waiting", "",
        "local client connect is deferred while the server is being created", 0,
        {{"address", gDeferredLocalServerConnect.directAddress},
         {"map", settings.mapName}, {"phase", "creating_room"},
         {"server_pid", gServerProcessInfo.dwProcessId}},
        __FILE__, __LINE__, __func__);
}

static void pollPendingLocalServerReadiness()
{
    if (!gPendingLocalServerJoin || !gServerProcessLaunched ||
        gServerLocalGameplayReady || gServerEventsPath.empty())
        return;

    std::ifstream journal(gServerEventsPath, std::ios::binary);
    if (!journal.is_open())
        return;
    journal.seekg(gServerReadinessReadOffset);
    std::string line;
    bool incompleteLine = false;
    while (std::getline(journal, line))
    {
        const std::streampos next = journal.tellg();
        try
        {
            const auto event = nlohmann::json::parse(line);
            const std::string name = event.value("event", std::string{});
            const auto pid = event.value("pid", 0ULL);
            if (name == "network.server.local-gameplay-ready" &&
                pid == gServerProcessInfo.dwProcessId)
            {
                gServerLocalGameplayReady = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.gui-server.local-gameplay-ready",
                    std::to_string(pid),
                    "local authoritative server can now accept the client join", 0,
                    {{"server_pid", pid},
                     {"startup_elapsed_ms", MimitaNet::nowMs() - gServerProcessLaunchMs},
                     {"next_expected_event", "network.client.connect.requested"}},
                    __FILE__, __LINE__, __func__);
            }
        }
        catch (const std::exception&)
        {
            // Retry an incomplete final journal line on the next tick.
            incompleteLine = true;
            break;
        }
        if (next >= 0)
            gServerReadinessReadOffset = static_cast<std::streamoff>(next);
    }
    if (journal.eof() && !incompleteLine)
    {
        std::error_code sizeError;
        const auto size = std::filesystem::file_size(gServerEventsPath, sizeError);
        if (!sizeError)
            gServerReadinessReadOffset = static_cast<std::streamoff>(size);
    }
}

bool launchServerPresetAndJoin(const MimitaNet::ServerLaunchSettings& settings)
{
    if (MP_CONTEXT.active)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.gui-server.launch-rejected", "",
            "refused to host while a multiplayer session is active",
            MP_CONTEXT.tick,
            {{"requested_map", settings.mapName},
             {"requested_mode", settings.gameMode},
             {"server_address", MP_CONTEXT.serverAddress}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    gPendingLocalJoinFallbackRoomCode.clear();
    gPendingLocalJoinFallbackStartMs = 0;

    // A GUI-created local server is not the dev-loop's pinned server. Clear a
    // stale expected run id so the client does not compare it against the new
    // server's run. The identity check is diagnostic and never blocks, but a
    // clean local launch should not emit a misleading warning.
    _putenv_s("MIMITA_EXPECTED_RUN_ID", "");

    auto queueLocalJoin = [](const MimitaNet::ServerLaunchSettings& launchSettings) {
        queueLocalServerClientJoin(launchSettings);
    };

    // Join the local authoritative UDP server as soon as it is available; its
    // public coordinator room is registered independently in the background.
    if (gListenServer.active)
    {
        queueLocalJoin(gServerLaunchSettings);
        return true;
    }

    if (gServerProcessLaunched && gServerProcessInfo.hProcess)
    {
        DWORD exitCode = 0;
        if (GetExitCodeProcess(gServerProcessInfo.hProcess, &exitCode) &&
            exitCode == STILL_ACTIVE)
        {
            const bool samePreset =
                gServerLaunchSettings.mapName == settings.mapName &&
                gServerLaunchSettings.gameMode == settings.gameMode &&
                gServerLaunchSettings.serverName == settings.serverName &&
                gServerLaunchSettings.port == settings.port;
            if (!samePreset)
            {
                // Stop the old local server before binding/joining a different
                // preset. Leaving it alive lets its snapshots and NPCs leak into
                // the newly loaded map.
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.gui-server.replaced", "",
                    "stopping the previous local server before starting a new preset",
                    MP_CONTEXT.tick,
                    {{"old_map", gServerLaunchSettings.mapName},
                     {"old_mode", gServerLaunchSettings.gameMode},
                     {"old_port", gServerLaunchSettings.port},
                     {"new_map", settings.mapName},
                     {"new_mode", settings.gameMode},
                     {"new_port", settings.port}},
                    __FILE__, __LINE__, __func__);
                stopServerProcess();
            }
            else
            {
                queueLocalJoin(gServerLaunchSettings);
                return true;
            }
        }

        CloseHandle(gServerProcessInfo.hProcess);
        CloseHandle(gServerProcessInfo.hThread);
        gServerProcessInfo = {};
        gServerProcessLaunched = false;
        gServerLaunchSettings.serverCode.clear();
    }

    gServerLaunchSettings = settings;
    if (!launchServerProcess(gServerLaunchSettings))
    {
        // Keep the GUI's listen-server fallback and connect through its local
        // authoritative socket.
        if (!MimitaNet::startListenServer(
                gListenServer, gServerLaunchSettings.port, "", "",
                &gServerLaunchSettings))
            return false;
        queueLocalJoin(gServerLaunchSettings);
        return true;
    }

    gServerLaunchSettings.externalProcessLaunched = true;
    // Start the local client immediately. The room-file handshake only updates
    // the online listing; it is not a prerequisite for local gameplay.
    queueLocalJoin(gServerLaunchSettings);
    return true;
}

bool launchConfiguredServerPreset(const std::string& presetId, std::string& error)
{
    error.clear();
    MimitaNet::ServerPreset preset;
    if (!MimitaNet::loadServerPreset(presetId, preset, error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "community.preset.invalid", presetId,
            "community server preset failed validation", MP_CONTEXT.tick,
            {{"preset_id", presetId}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }

    MimitaNet::ServerLaunchSettings settings;
    settings.serverName = preset.serverName;
    settings.mapName = preset.mapName;
    settings.resolvedMapPath = "assets/maps/" + preset.mapName + ".glb";
    settings.gameMode = preset.gameMode;
    settings.maxPlayers = preset.maxPlayers;
    settings.startupNpcsEnabled = preset.startupNpcsEnabled;
    settings.startupNpcCount = preset.startupNpcCount;
    settings.autoMapRotation = preset.autoMapRotation;
    settings.mapRotationMinutes = preset.mapRotationMinutes;
    settings.discordNotification = preset.discordNotification;
    settings.weaponSetId = 1;
    settings.weaponSetExplicit = false;
    settings.startLocalServer = true;
    settings.hostPlayerName = AuthSystem::instance().displayName();

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "community.preset.launch_requested", preset.id,
        "launching selected community server preset", MP_CONTEXT.tick,
        {{"preset_id", preset.id}, {"category", preset.category},
         {"map", preset.mapName}, {"mode", preset.gameMode},
         {"weapon_set_policy", preset.weaponSetPolicy}},
        __FILE__, __LINE__, __func__);
    if (!launchServerPresetAndJoin(settings)) {
        error = "shared server launch path rejected preset '" + preset.id + "'";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "community.preset.launch_rejected", preset.id, error,
            MP_CONTEXT.tick,
            {{"preset_id", preset.id}, {"reason", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    return true;
}

static void stopServerProcess()
{
    if (gServerProcessLaunched &&
        gServerProcessInfo.hProcess != nullptr)
    {
        TerminateProcess(gServerProcessInfo.hProcess, 0);
        CloseHandle(gServerProcessInfo.hProcess);
        CloseHandle(gServerProcessInfo.hThread);
        gServerProcessInfo = {};
        gServerProcessLaunched = false;
        printf("[SERVER LAUNCH] server process terminated\n");
    }

    // Clean up any pending room file state
    if (!gPendingServerRoomFilePath.empty())
    {
        DeleteFileA(gPendingServerRoomFilePath.c_str());
        printf("[ROOM CODE CLEANUP] deleted path=%s\n", gPendingServerRoomFilePath.c_str());
    }
    gPendingServerRoomFilePath.clear();
    gWaitingForServerRoomCode = false;
    gServerLocalGameplayReady = false;
    gPendingLocalServerJoin = false;
    gPendingLocalServerJoinEntersGameplay = false;
    gDeferredLocalServerConnect = {};
    gServerReadinessReadOffset = 0;
    gLastServerRoomFilePollMs = 0;
    gPendingServerRoomFileStartMs = 0;
    gPendingLocalJoinFallbackRoomCode.clear();
    gPendingLocalJoinFallbackStartMs = 0;
    gServerLaunchSettings.serverCode.clear();
}

// ── Duel host server helpers (duels queue module) ─────────────────────

bool launchDuelHostServer(const std::string& mapName)
{
    if (gServerProcessLaunched || gListenServer.active)
    {
        Debug::warn(Debug::Category::Duel,
            "[DUEL HOST] already running a server; not launching a duel server\n");
        return false;
    }
    if (gServerProcessInfo.hProcess != nullptr)
    {
        TerminateProcess(gServerProcessInfo.hProcess, 0);
        CloseHandle(gServerProcessInfo.hProcess);
        CloseHandle(gServerProcessInfo.hThread);
        gServerProcessInfo = {};
    }

    MimitaNet::ServerLaunchSettings s;
    s.serverName = "Duel";
    s.mapName = mapName;
    s.maxPlayers = 2;
    s.startupNpcsEnabled = true;
    s.startupNpcCount = 1;
    s.hostPlayerName = AuthSystem::instance().displayName();
    // Random high port so multiple duel servers can run on one machine (you
    // can test with several mimita.exe instances at once). Joining is via ICE
    // room code, so the port is transport metadata only.
    {
        static std::mt19937 rng((unsigned)MimitaNet::nowMs());
        std::uniform_int_distribution<int> portDist(20000, 60000);
        s.port = (uint16_t)portDist(rng);
    }
    s.duelMode = true;
    s.gamemodeId = "duel";
    gServerLaunchSettings = s;
    return launchServerProcess(s);
}

bool pollDuelServerRoomCode(std::string& outCode)
{
    if (!gServerProcessLaunched || !gWaitingForServerRoomCode ||
        gPendingServerRoomFilePath.empty())
        return false;

    FILE* f = fopen(gPendingServerRoomFilePath.c_str(), "r");
    if (!f) return false;

    char line[256] = {};
    std::string content;
    if (fgets(line, sizeof(line), f))
    {
        content = line;
        while (!content.empty() &&
               (content.back() == '\n' || content.back() == '\r'))
            content.pop_back();
    }
    fclose(f);

    if (content.empty()) return false;

    Debug::log(Debug::Category::Duel, "[DUEL HOST] room code ready: %s\n", content.c_str());
    gServerLaunchSettings.serverCode = content;
    DeleteFileA(gPendingServerRoomFilePath.c_str());
    gPendingServerRoomFilePath.clear();
    gWaitingForServerRoomCode = false;
    gLastServerRoomFilePollMs = 0;
    outCode = content;
    return true;
}

void stopExternalServerProcess()
{
    stopServerProcess();
}

DuelConfigResult getPendingDuelConfig() { return gPendingDuelConfig; }
void clearPendingDuelConfig() { gPendingDuelConfig = DuelConfigResult{}; }

MultiplayerConnectInfo getPendingMultiplayerConnect() { return gPendingConnect; }
void setPendingMultiplayerConnect(const MultiplayerConnectInfo& info) { gPendingConnect = info; }
void clearPendingMultiplayerConnect() { gPendingConnect = {}; }

static uint64_t gJoinRequestCounter = 0;
bool queueServerJoin(const ServerJoinRequest& request)
{
    if (request.roomCode.empty()) return false;
    const uint64_t now = MimitaNet::nowMs();
    const std::string joinRequestId = request.joinRequestId.empty()
        ? "jr:" + std::to_string(gJoinRequestCounter++) + ":" + std::to_string(now)
        : request.joinRequestId;

    if (MP_CONTEXT.active && MP_CONTEXT.connected && !MP_CONTEXT.connectFailed &&
        MP_CONTEXT.currentRoomCode == request.roomCode)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.client.join.duplicate-rejected", joinRequestId,
            "join selection ignored because the client is already connected to this room",
            MP_CONTEXT.tick,
            {{"join_request_id", joinRequestId}, {"notice_id", request.noticeId},
             {"room_code", request.roomCode}, {"reason_code", "already_connected"}},
            __FILE__, __LINE__, __func__);
        NotificationSystem::instance().pushImportant(
            "Server join", "Already connected to " + request.serverName, 180);
        return false;
    }
    if (gPendingConnect.shouldConnect)
    {
        if (gPendingConnect.roomCode == request.roomCode &&
            (gPendingConnect.joinRequestId == joinRequestId ||
             gPendingConnect.noticeId == request.noticeId))
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.client.join.duplicate-rejected", joinRequestId,
                "duplicate join selection is already queued",
                MP_CONTEXT.tick,
                {{"join_request_id", gPendingConnect.joinRequestId},
                 {"notice_id", request.noticeId}, {"room_code", request.roomCode},
                 {"reason_code", "already_joining"}},
                __FILE__, __LINE__, __func__);
            return false;
        }
        clearPendingMultiplayerConnect();
    }

    MultiplayerConnectInfo connect;
    connect.shouldConnect = true;
    connect.roomCode = request.roomCode;
    connect.serverName = request.serverName;
    connect.mapName = request.mapName;
    connect.passwordProtected = request.passwordProtected;
    connect.password = request.password;
    connect.noticeId = request.noticeId;
    connect.joinRequestId = joinRequestId;
    connect.source = request.source.empty() ? "notice" : request.source;
    connect.activatedMs = now;
    connect.playerName = AuthSystem::instance().displayName();

    DWORD ownServerExitCode = 0;
    const bool ownExternalServerAlive =
        gServerProcessLaunched && gServerProcessInfo.hProcess &&
        GetExitCodeProcess(gServerProcessInfo.hProcess, &ownServerExitCode) &&
        ownServerExitCode == STILL_ACTIVE;
    const bool joiningOwnExternalServer =
        ownExternalServerAlive &&
        request.roomCode == gServerLaunchSettings.serverCode &&
        !gServerLaunchSettings.passwordProtected;
    const bool joiningOwnListenServer =
        gListenServer.active &&
        request.roomCode == gListenServer.serverCode &&
        !gListenServer.passwordProtected;
    if (joiningOwnExternalServer || joiningOwnListenServer)
    {
        const uint16_t localPort = joiningOwnExternalServer
            ? gServerLaunchSettings.port : gListenServer.port;
        connect.directAddress = "127.0.0.1:" + std::to_string(localPort);
        if (connect.mapName.empty())
            connect.mapName = joiningOwnExternalServer
                ? gServerLaunchSettings.mapName : gListenServer.mapName;
        if (connect.serverName.empty())
            connect.serverName = joiningOwnExternalServer
                ? gServerLaunchSettings.serverName : gListenServer.serverName;
    }
    gPendingConnect = connect;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.client.join.queued", joinRequestId,
        "selected server join entered the shared pending-connect queue", 0,
        {{"join_request_id", joinRequestId}, {"notice_id", connect.noticeId},
         {"room_code", connect.roomCode}, {"server_name", connect.serverName},
         {"map", connect.mapName}, {"source", connect.source},
         {"direct_address", connect.directAddress},
         {"password_protected", connect.passwordProtected},
         {"notice_to_queue_ms", connect.activatedMs >= now ? 0 : 0}},
        __FILE__, __LINE__, __func__);
    return true;
}

void cancelPendingServerJoin(const std::string& reason)
{
    const std::string joinRequestId = gPendingConnect.joinRequestId;
    const std::string noticeId = gPendingConnect.noticeId;
    const std::string roomCode = gPendingConnect.roomCode;
    clearPendingMultiplayerConnect();
    MimitaNet::mpIceConnectCancel();
    if (MP_CONTEXT.active && !MP_CONTEXT.connected)
        MimitaNet::mpShutdown(MP_CONTEXT);
    if (!noticeId.empty())
        MimitaNet::serverBrowserDismissNotice(noticeId);
    if (!joinRequestId.empty())
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.client.join.cancelled", joinRequestId,
            "user cancelled the pending server join", MP_CONTEXT.tick,
            {{"join_request_id", joinRequestId}, {"notice_id", noticeId},
             {"room_code", roomCode}, {"reason_code", reason}},
            __FILE__, __LINE__, __func__);
    }
}
SandboxMapSelection getPendingSandboxMapSelection() { return gPendingSandboxMap; }
void clearPendingSandboxMapSelection() { gPendingSandboxMap = {}; }
void requestCreatorProjectLaunch(const CreatorProjectLaunch& info)
{
    gPendingCreatorProject = info;
}
CreatorProjectLaunch takeCreatorProjectLaunch()
{
    CreatorProjectLaunch info = gPendingCreatorProject;
    gPendingCreatorProject = CreatorProjectLaunch{};
    return info;
}
void reportSandboxMapLoadResult(const std::string& message, bool success)
{
    sandboxMapMenuSetLoadResult(message, success);
}

ExternalServerProcessStatus getExternalServerProcessStatus()
{
    ExternalServerProcessStatus status;

    if (!gServerProcessLaunched)
        return status;

    status.launched = true;
    status.processId = (uint32_t)gServerProcessInfo.dwProcessId;
    status.port = gServerLaunchSettings.port;
    status.roomCode = gServerLaunchSettings.serverCode;
    status.serverName = gServerLaunchSettings.serverName;
    status.mapName = gServerLaunchSettings.mapName;
    status.uptimeMs = MimitaNet::nowMs() - gServerProcessLaunchMs;

    if (!gServerProcessInfo.hProcess)
        return status;

    DWORD exitCode = 0;
    if (!GetExitCodeProcess(gServerProcessInfo.hProcess, &exitCode))
        return status;

    if (exitCode == STILL_ACTIVE)
    {
        status.running = true;
    }
    else
    {
        static uint64_t lastExitLogMs = 0;
        uint64_t now = MimitaNet::nowMs();
        if (gLastLoggedServerExitPid != gServerProcessInfo.dwProcessId)
        {
            gLastLoggedServerExitPid = gServerProcessInfo.dwProcessId;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "network.gui-server.process-exited",
                std::to_string(gServerProcessInfo.dwProcessId),
                "hosted server process exited", 0,
                {{"server_pid", gServerProcessInfo.dwProcessId},
                 {"exit_code", exitCode},
                 {"uptime_ms", status.uptimeMs},
                 {"logger_ready", gServerLoggerReady},
                 {"last_startup_stage", gServerLastStartupEvent},
                 {"server_instance_id", gServerInstanceId},
                 {"server_events_jsonl", gServerEventsPath},
                 {"map", gServerLaunchSettings.mapName},
                 {"mode", gServerLaunchSettings.gameMode}},
                __FILE__, __LINE__, __func__);
        }
        if (now - lastExitLogMs >= 5000)
        {
            printf("[SERVER PROCESS STATUS] exited pid=%lu exitCode=%lu\n",
                   (unsigned long)gServerProcessInfo.dwProcessId, (unsigned long)exitCode);
            lastExitLogMs = now;
        }
        status.running = false;
    }

    return status;
}

MimitaNet::ListenServerState* getListenServerState()
{
    return &gListenServer;
}

static bool pollPendingServerRoomCode()
{
    if (!gWaitingForServerRoomCode)
        return false;

    bool loggerReadyNow = false;
    if (!gServerEventsPath.empty())
    {
        std::ifstream journal(gServerEventsPath, std::ios::binary);
        if (journal.is_open())
        {
            journal.seekg(gServerEventsReadOffset);
            std::string line;
            while (std::getline(journal, line))
            {
                const std::streampos next = journal.tellg();
                if (next >= 0)
                    gServerEventsReadOffset = static_cast<std::streamoff>(next);
                try
                {
                    const auto event = nlohmann::json::parse(line);
                    const std::string name = event.value("event", std::string{});
                    const auto fields = event.value("fields", nlohmann::json::object());
                    if (name == "server.startup.stage")
                    {
                        const std::string stage =
                            fields.value("stage", std::string{}) + ":" +
                            fields.value("result", std::string{});
                        if (stage != gServerLastStartupEvent)
                        {
                            gServerLastStartupEvent = stage;
                            gServerStartupProgressMs = MimitaNet::nowMs();
                        }
                    }
                    else if (name == "logger.started" &&
                             event.value("pid", 0ULL) == gServerProcessInfo.dwProcessId)
                    {
                        gServerLoggerReady = true;
                        loggerReadyNow = true;
                    }
                }
                catch (const std::exception&)
                {
                    // A partially written final line is retried next poll.
                }
            }
            if (journal.eof())
            {
                std::error_code sizeError;
                const auto size = std::filesystem::file_size(gServerEventsPath, sizeError);
                if (!sizeError)
                    gServerEventsReadOffset = static_cast<std::streamoff>(size);
            }
        }
    }
    if (loggerReadyNow)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.gui-server.logger-readiness",
            std::to_string(gServerProcessInfo.dwProcessId),
            "dedicated server wrote logger.started to its own journal", 0,
            {{"server_pid", gServerProcessInfo.dwProcessId},
             {"server_instance_id", gServerInstanceId},
             {"server_events_jsonl", gServerEventsPath},
             {"startup_stage_before_ready", gServerLastStartupEvent},
             {"elapsed_ms", MimitaNet::nowMs() - gServerProcessLaunchMs}},
            __FILE__, __LINE__, __func__);
    }
    const uint64_t serverWaitElapsedMs =
        MimitaNet::nowMs() - gServerProcessLaunchMs;
    DWORD stallCheckExitCode = 0;
    const bool serverAliveForStall = gServerProcessInfo.hProcess &&
        GetExitCodeProcess(gServerProcessInfo.hProcess, &stallCheckExitCode) &&
        stallCheckExitCode == STILL_ACTIVE;
    if (!gServerLoggerReady && !gServerStartupStallReported &&
        serverWaitElapsedMs >= 20000 && serverAliveForStall)
    {
        gServerStartupStallReported = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "network.gui-server.startup-stalled",
            std::to_string(gServerProcessInfo.dwProcessId),
            "server has not written logger.started within twenty seconds", 0,
            {{"server_pid", gServerProcessInfo.dwProcessId},
             {"elapsed_ms", serverWaitElapsedMs},
             {"server_alive", serverAliveForStall},
             {"last_startup_stage", gServerLastStartupEvent},
             {"server_instance_id", gServerInstanceId},
             {"server_events_jsonl", gServerEventsPath},
             {"map", gServerLaunchSettings.mapName},
             {"mode", gServerLaunchSettings.gameMode}},
            __FILE__, __LINE__, __func__);
    }

    if (!gServerProcessLaunched)
    {
        printf("[ROOM CODE WAIT CANCEL] reason=server-process-not-running path=%s\n",
               gPendingServerRoomFilePath.c_str());
        if (!gPendingServerRoomFilePath.empty())
            DeleteFileA(gPendingServerRoomFilePath.c_str());
        gPendingServerRoomFilePath.clear();
        gWaitingForServerRoomCode = false;
        gPendingLocalServerJoin = false;
        gPendingLocalServerJoinEntersGameplay = false;
        gDeferredLocalServerConnect = {};
        return false;
    }

    {
        DWORD exitCode = 0;
        if (gServerProcessInfo.hProcess &&
            GetExitCodeProcess(gServerProcessInfo.hProcess, &exitCode) &&
            exitCode != STILL_ACTIVE)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "network.gui-server.startup-failed",
                std::to_string(gServerProcessInfo.dwProcessId),
                "dedicated server exited before producing a room code", 0,
                {{"server_pid", gServerProcessInfo.dwProcessId},
                 {"exit_code", exitCode},
                 {"logger_ready", gServerLoggerReady},
                 {"last_startup_stage", gServerLastStartupEvent},
                 {"server_instance_id", gServerInstanceId},
                 {"server_events_jsonl", gServerEventsPath},
                 {"elapsed_ms", MimitaNet::nowMs() - gServerProcessLaunchMs},
                 {"map", gServerLaunchSettings.mapName},
                 {"mode", gServerLaunchSettings.gameMode}},
                __FILE__, __LINE__, __func__);
            printf("[ROOM CODE WAIT FAILED] reason=server-exited exitCode=%lu path=%s\n",
                   exitCode, gPendingServerRoomFilePath.c_str());
            gServerLaunchSettings.serverCode.clear();
            gPendingLocalJoinFallbackRoomCode.clear();
            gPendingLocalJoinFallbackStartMs = 0;
            onlineMenuSetServerCode("");
            onlineMenuSetServerRunning(false);
            if (!gPendingServerRoomFilePath.empty())
                DeleteFileA(gPendingServerRoomFilePath.c_str());
            gPendingServerRoomFilePath.clear();
            gWaitingForServerRoomCode = false;
            gServerLocalGameplayReady = false;
            gPendingLocalServerJoin = false;
            gPendingLocalServerJoinEntersGameplay = false;
            gDeferredLocalServerConnect = {};
            gLastServerRoomFilePollMs = 0;
            onlineMenuSetServerCode("Server failed to start");
            return false;
        }
    }

    const uint64_t now = MimitaNet::nowMs();

    if (gLastServerRoomFilePollMs != 0 &&
        now - gLastServerRoomFilePollMs < 100)
        return false;

    gLastServerRoomFilePollMs = now;

    FILE* f = fopen(gPendingServerRoomFilePath.c_str(), "r");
    if (f)
    {
        char line[256] = {};
        std::string content;

        if (fgets(line, sizeof(line), f))
        {
            content = line;
            while (!content.empty() &&
                   (content.back() == '\n' || content.back() == '\r'))
                content.pop_back();
        }

        fclose(f);

        if (!content.empty())
        {
            printf("[ROOM CODE SYNC] path=%s code=%s previous=%s\n",
                   gPendingServerRoomFilePath.c_str(),
                   content.c_str(),
                   gServerLaunchSettings.serverCode.c_str());

            gServerLaunchSettings.serverCode = content;
            onlineMenuSetServerCode(content);
            if (MP_CONTEXT.currentRoomCode != content)
            {
                MP_CONTEXT.currentRoomCode = content;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.room-code.hud-source-updated", content,
                    "newly registered local server code was applied to the gameplay HUD",
                    MP_CONTEXT.tick,
                    {{"room_code", content},
                     {"source", "gui-server-room-file"}},
                    __FILE__, __LINE__, __func__);
            }

            printf("[ROOM DISPLAY] source=headless-server code=%s\n",
                   content.c_str());

            const uint64_t waitElapsedMs = now - gPendingServerRoomFileStartMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.room-code.wait.completed",
                std::to_string(gServerProcessInfo.dwProcessId),
                "dedicated server room code received", 0,
                nlohmann::json{{"server_pid", gServerProcessInfo.dwProcessId},
                               {"wait_elapsed_ms", waitElapsedMs},
                               {"timeout_ms", 60000},
                               {"logger_ready", gServerLoggerReady},
                               {"last_startup_stage", gServerLastStartupEvent},
                               {"server_instance_id", gServerInstanceId},
                               {"server_events_jsonl", gServerEventsPath},
                               {"map", gServerLaunchSettings.mapName},
                               {"mode", gServerLaunchSettings.gameMode}},
                __FILE__, __LINE__, __func__);

            DeleteFileA(gPendingServerRoomFilePath.c_str());
            gPendingServerRoomFilePath.clear();
            gWaitingForServerRoomCode = false;
            return true;
        }
    }

    constexpr uint64_t ROOM_CODE_MIN_TIMEOUT_MS = 60000;
    constexpr uint64_t ROOM_CODE_STALL_TIMEOUT_MS = 45000;
    constexpr uint64_t ROOM_CODE_MAX_TIMEOUT_MS = 300000;
    const uint64_t waitElapsedMs = now - gPendingServerRoomFileStartMs;
    const uint64_t progressMs = gServerStartupProgressMs != 0
        ? gServerStartupProgressMs : gPendingServerRoomFileStartMs;
    const uint64_t stalledForMs = now - progressMs;
    const bool timedOut = waitElapsedMs >= ROOM_CODE_MAX_TIMEOUT_MS ||
        (waitElapsedMs >= ROOM_CODE_MIN_TIMEOUT_MS &&
         stalledForMs >= ROOM_CODE_STALL_TIMEOUT_MS);
    if (timedOut)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.room-code.wait.timed-out",
            std::to_string(gServerProcessInfo.dwProcessId),
            "dedicated server room code did not arrive before the progress-aware deadline", 0,
            nlohmann::json{{"server_pid", gServerProcessInfo.dwProcessId},
                           {"wait_elapsed_ms", waitElapsedMs},
                           {"stalled_for_ms", stalledForMs},
                           {"min_timeout_ms", ROOM_CODE_MIN_TIMEOUT_MS},
                           {"stall_timeout_ms", ROOM_CODE_STALL_TIMEOUT_MS},
                           {"max_timeout_ms", ROOM_CODE_MAX_TIMEOUT_MS},
                           {"logger_ready", gServerLoggerReady},
                           {"last_startup_stage", gServerLastStartupEvent},
                           {"server_instance_id", gServerInstanceId},
                           {"server_events_jsonl", gServerEventsPath},
                           {"map", gServerLaunchSettings.mapName},
                           {"mode", gServerLaunchSettings.gameMode}},
            __FILE__, __LINE__, __func__);
        printf("[ROOM CODE WAIT TIMEOUT] path=%s elapsedMs=%llu stalledMs=%llu\n",
               gPendingServerRoomFilePath.c_str(),
               (unsigned long long)waitElapsedMs,
               (unsigned long long)stalledForMs);

        // Local gameplay joins directly over UDP and must not inherit an error
        // string as a room code. Clear the display/fallback only; keep the
        // already-started local join and the server process alive.
        gServerLaunchSettings.serverCode.clear();
        gPendingLocalJoinFallbackRoomCode.clear();
        gPendingLocalJoinFallbackStartMs = 0;
        onlineMenuSetServerCode("");

        DeleteFileA(gPendingServerRoomFilePath.c_str());
        gPendingServerRoomFilePath.clear();
        gWaitingForServerRoomCode = false;
    }
    return false;
}

void guiTickPendingServerRoomCode(GameState& state)
{
    pollPendingLocalServerReadiness();
    if (gPendingLocalServerJoin && gServerLocalGameplayReady)
    {
        gPendingConnect = gDeferredLocalServerConnect;
        gDeferredLocalServerConnect = {};
        gPendingLocalServerJoin = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.gui-server.local-join-queued", "",
            "queued local client join after server gameplay readiness", 0,
            {{"address", gPendingConnect.directAddress},
             {"map", gPendingConnect.mapName}, {"server_ready", true}},
            __FILE__, __LINE__, __func__);
        if (gPendingLocalServerJoinEntersGameplay)
        {
            onlineMenuSetActive(false);
            state = GAME_PLAYING;
        }
        gPendingLocalServerJoinEntersGameplay = false;
    }

    if (pollPendingServerRoomCode())
    {
        const bool localDirectJoinPending =
            MP_CONTEXT.active && !MP_CONTEXT.connected &&
            MP_CONTEXT.serverAddress.rfind("127.0.0.1:", 0) == 0;
        if (localDirectJoinPending)
        {
            constexpr uint64_t LOCAL_JOIN_GRACE_MS = 1500;
            gPendingLocalJoinFallbackRoomCode = gServerLaunchSettings.serverCode;
            gPendingLocalJoinFallbackStartMs = MimitaNet::nowMs();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.gui-server.local-join-grace-started",
                gServerLaunchSettings.serverCode,
                "room registration completed; allowing local UDP handshake retries before coordinator fallback",
                MP_CONTEXT.tick,
                {{"server_address", MP_CONTEXT.serverAddress},
                 {"room_code", gServerLaunchSettings.serverCode},
                 {"wait_elapsed_ms", MimitaNet::nowMs() - gPendingServerRoomFileStartMs},
                 {"local_join_grace_ms", LOCAL_JOIN_GRACE_MS}},
                __FILE__, __LINE__, __func__);
            return;
        }

        if (!MP_CONTEXT.active)
        {
            Debug::log(
                Debug::Category::Networking,
                "[COMMUNITY AUTO CONNECT] room=%s source=coordinator-fallback\n",
                gServerLaunchSettings.serverCode.c_str());

            gPendingConnect = {};
            gPendingConnect.shouldConnect = true;
            gPendingConnect.roomCode = gServerLaunchSettings.serverCode;

            onlineMenuSetActive(false);
            state = GAME_PLAYING;
            return;
        }
    }

    if (gPendingLocalJoinFallbackRoomCode.empty())
        return;

    if (MP_CONTEXT.connected ||
        (MP_CONTEXT.active &&
         MP_CONTEXT.serverAddress.rfind("127.0.0.1:", 0) != 0))
    {
        gPendingLocalJoinFallbackRoomCode.clear();
        gPendingLocalJoinFallbackStartMs = 0;
        return;
    }

    constexpr uint64_t LOCAL_JOIN_GRACE_MS = 1500;
    if (MimitaNet::nowMs() - gPendingLocalJoinFallbackStartMs <
        LOCAL_JOIN_GRACE_MS)
        return;

    if (MP_CONTEXT.active)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.gui-server.local-join-fallback",
            gPendingLocalJoinFallbackRoomCode,
            "local UDP handshake did not connect during its retry window; joining through coordinator",
            MP_CONTEXT.tick,
            {{"server_address", MP_CONTEXT.serverAddress},
             {"room_code", gPendingLocalJoinFallbackRoomCode},
             {"grace_elapsed_ms", MimitaNet::nowMs() - gPendingLocalJoinFallbackStartMs}},
            __FILE__, __LINE__, __func__);
        MimitaNet::mpShutdown(MP_CONTEXT);
    }

    if (!MP_CONTEXT.active)
    {
        gPendingConnect = {};
        gPendingConnect.shouldConnect = true;
        gPendingConnect.roomCode = gPendingLocalJoinFallbackRoomCode;
        onlineMenuSetActive(false);
        state = GAME_PLAYING;
    }
    gPendingLocalJoinFallbackRoomCode.clear();
    gPendingLocalJoinFallbackStartMs = 0;
}

struct CreateMenuResult
{
    bool startBlank = false;
    bool goBack = false;
};

static std::string gCreateStatus;

static std::string creatorProjectIdFromName(const std::string& name)
{
    std::string id;
    bool lastUnderscore = false;
    for (char c : name) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc) || c == '.' || c == '_' || c == '-') {
            id.push_back(static_cast<char>(std::tolower(uc)));
            lastUnderscore = c == '_';
        } else if (std::isspace(uc) && !id.empty() && !lastUnderscore) {
            id.push_back('_');
            lastUnderscore = true;
        }
        if (id.size() >= 60) break;
    }
    while (!id.empty() && id.back() == '_') id.pop_back();
    if (id.empty()) return {};
    if (!std::isalnum(static_cast<unsigned char>(id.front()))) id.insert(0, "p_");
    return id;
}

static std::string gCreateNamePrefix;
static std::string gCreateTemplate = "Empty";

static std::string utcProjectPrefix()
{
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char buffer[40] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ-", &utc);
    return buffer;
}

static std::string uniqueCreatorProjectId(const std::string& suffix)
{
    const std::string base = creatorProjectIdFromName(suffix);
    if (base.empty()) return {};
    MimitaWorldProject::WorldProjectManifest existing;
    std::string candidate = base;
    for (int index = 2; index < 1000; ++index) {
        if (!MimitaWorldProject::WorldProjectStore::instance().readManifest(
                candidate, existing, nullptr))
            return candidate;
        candidate = base + "-" + std::to_string(index);
    }
    return candidate;
}

static void setCreatePrefix()
{
    gCreateNamePrefix = utcProjectPrefix();
    GuiBindings::instance().set("creator.project_prefix", gCreateNamePrefix);
    GuiBindings::instance().set("creator.project_suffix", "");
}

static void drawCreateStatus(GuiLayout& layout)
{
    const GuiElement* status = layout.get("statusText");
    if (status && !gCreateStatus.empty()) {
        GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
        uiDrawText(gCreateStatus.c_str(), cs.designToScreenX(status->x),
                   cs.designToScreenY(status->y), status->fontSize,
                   {0.7f, 0.9f, 1.0f, 1.0f});
    }
}

static CreateMenuResult drawCreateMenu(GLFWwindow* win)
{
    CreateMenuResult result;
    GuiLayout& layout =
        GuiLayoutManager::instance().getLayout("config/gui/create-menu.json");
    for (const std::string& id : layout.elementIds()) {
        const GuiElement* elem = layout.get(id);
        if (!elem || !elem->visible) continue;
        if (elem->type == "panel" || elem->type == "text" ||
            elem->type == "label") {
            drawGuiElement(win, *elem);
            continue;
        }
        UIButtonState s = drawGuiElement(win, *elem);
        if (!s.clicked) continue;
        if (id == "backButton") {
            result.goBack = true;
        } else if (id == "threeDButton") {
            setCreatePrefix();
            gCreateStatus.clear();
            gGuiMenuState = GUI_MENU_CREATE_3D;
        } else if (id == "videoButton") {
            setCreatePrefix();
            GuiBindings::instance().set("creator.project_suffix", "video");
            gCreateStatus.clear();
            gGuiMenuState = GUI_MENU_CREATE_VIDEO;
        } else if (id == "audioButton" || id == "twoDButton") {
            gCreateStatus = "this creator is not implemented yet";
        }
    }
    drawCreateStatus(layout);
    return result;
}

static void drawCreate3DMenu(GLFWwindow* win)
{
    GuiLayout& layout =
        GuiLayoutManager::instance().getLayout("config/gui/create-3d-menu.json");
    for (const std::string& id : layout.elementIds()) {
        const GuiElement* elem = layout.get(id);
        if (!elem || !elem->visible) continue;
        if (elem->type == "panel" || elem->type == "text" ||
            elem->type == "label") {
            drawGuiElement(win, *elem);
            continue;
        }
        UIButtonState s = drawGuiElement(win, *elem);
        if (!s.clicked) continue;
        if (id == "backButton") {
            gGuiMenuState = GUI_MENU_CREATE;
        } else if (id == "flowButton" || id == "mapEditorButton" ||
                   id == "gameMakerButton" || id == "blenderButton" ||
                   id == "animationButton") {
            if (gCreateNamePrefix.empty()) setCreatePrefix();
            gCreateTemplate = "Empty";
            gCreateStatus = "name the project, then create to start running";
            gGuiMenuState = GUI_MENU_CREATE_FLOW;
        }
    }
    drawCreateStatus(layout);
}

static std::string videoProjectSlug(const std::string& name)
{
    std::string id;
    bool lastUnderscore = false;
    for (char c : name)
    {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc)) {
            id.push_back(static_cast<char>(std::tolower(uc)));
            lastUnderscore = false;
        } else if ((std::isspace(uc) || c == '-' || c == '_') &&
                   !id.empty() && !lastUnderscore) {
            id.push_back('_');
            lastUnderscore = true;
        }
        if (id.size() >= 48) break;
    }
    while (!id.empty() && id.back() == '_') id.pop_back();
    if (id.empty()) return {};
    if (!std::isalnum(static_cast<unsigned char>(id.front())))
        id.insert(0, "p_");
    return id;
}

static std::string uniqueVideoProjectId(const std::string& suffix)
{
    std::string slug = videoProjectSlug(suffix);
    if (slug.empty()) return {};
    const std::string base = "video-" + slug;
    MimitaCreative::CreativeKernel& kernel =
        MimitaCreative::CreativeKernel::instance();
    for (int index = 1; index < 1000; ++index)
    {
        std::string candidate = index == 1 ? base
                                           : base + "-" + std::to_string(index);
        if (candidate.size() > 64) candidate.resize(64);
        std::error_code ec;
        if (kernel.projectExists(candidate)) continue;
        if (std::filesystem::exists(
                std::filesystem::path("replays") / "video-projects" / candidate,
                ec))
            continue;
        return candidate;
    }
    return {};
}

static void drawCreateVideoMenu(GLFWwindow* win)
{
    GuiLayout& layout = GuiLayoutManager::instance().getLayout(
        "config/gui/create-video-menu.json");
    if (gCreateNamePrefix.empty()) setCreatePrefix();
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    for (const std::string& id : layout.elementIds())
    {
        const GuiElement* elem = layout.get(id);
        if (!elem || !elem->visible) continue;
        if (id == "prefixText" || id == "previewText" || id == "statusText")
            continue;
        if (elem->type == "panel" || elem->type == "text" ||
            elem->type == "label" || elem->type == "text_input")
        {
            drawGuiElement(win, *elem);
            continue;
        }
        UIButtonState s = drawGuiElement(win, *elem);
        if (!s.clicked) continue;
        if (id == "backButton")
        {
            gCreateStatus.clear();
            gGuiMenuState = GUI_MENU_CREATE;
        }
        else if (id == "createButton")
        {
            std::string clean =
                GuiBindings::instance().get("creator.project_suffix");
            while (!clean.empty() && std::isspace(
                       static_cast<unsigned char>(clean.back())))
                clean.pop_back();
            while (!clean.empty() && std::isspace(
                       static_cast<unsigned char>(clean.front())))
                clean.erase(clean.begin());
            if (clean.empty())
            {
                gCreateStatus = "enter a project name";
                continue;
            }
            const std::string projectId = uniqueVideoProjectId(clean);
            if (projectId.empty())
            {
                gCreateStatus = "enter a project name";
                continue;
            }
            const std::string title = gCreateNamePrefix + clean;
            std::string error;
            if (!LuauScriptHost::launchVideoEditorProject(projectId, title,
                                                           error))
            {
                gCreateStatus = error;
                continue;
            }
            gCreateStatus.clear();
            gGuiMenuState = GUI_MENU_VIDEO_EDITOR;
        }
    }
    const std::string suffix =
        GuiBindings::instance().get("creator.project_suffix");
    const std::string fullTitle = gCreateNamePrefix + suffix;
    const GuiElement* prefix = layout.get("prefixText");
    if (prefix)
        uiDrawText(gCreateNamePrefix.c_str(), cs.designToScreenX(prefix->x),
                   cs.designToScreenY(prefix->y), prefix->fontSize,
                   {0.7f, 0.9f, 1.0f, 1.0f});
    const GuiElement* preview = layout.get("previewText");
    if (preview)
        uiDrawText(("Project: " + fullTitle).c_str(),
                   cs.designToScreenX(preview->x),
                   cs.designToScreenY(preview->y), preview->fontSize,
                   {0.62f, 0.78f, 0.9f, 1.0f});
    drawCreateStatus(layout);
}

static CreateMenuResult drawCreateFlowMenu(GLFWwindow* win)
{
    CreateMenuResult result;
    GuiLayout& layout =
        GuiLayoutManager::instance().getLayout("config/gui/create-flow-menu.json");
    if (gCreateNamePrefix.empty()) setCreatePrefix();
    const std::string suffix =
        GuiBindings::instance().get("creator.project_suffix");
    const std::string fullTitle = gCreateNamePrefix + suffix;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    for (const std::string& id : layout.elementIds()) {
        const GuiElement* elem = layout.get(id);
        if (!elem || !elem->visible) continue;
        if (elem->type == "panel" || elem->type == "text" ||
            elem->type == "label") {
            drawGuiElement(win, *elem);
            continue;
        }
        UIButtonState s = drawGuiElement(win, *elem);
        if (!s.clicked) continue;
        if (id == "backButton") {
            result.goBack = true;
            gGuiMenuState = GUI_MENU_CREATE_3D;
        } else if (id == "createButton") {
            std::string clean =
                GuiBindings::instance().get("creator.project_suffix");
            while (!clean.empty() && std::isspace(
                       static_cast<unsigned char>(clean.back())))
                clean.pop_back();
            while (!clean.empty() && std::isspace(
                       static_cast<unsigned char>(clean.front())))
                clean.erase(clean.begin());
            if (clean.empty()) {
                gCreateStatus = "enter a project name";
                continue;
            }
            const std::string projectId = uniqueCreatorProjectId(clean);
            if (projectId.empty()) {
                gCreateStatus = "enter a project name";
                continue;
            }
            const std::string title = gCreateNamePrefix + clean;
            CreatorProjectResult created;
            if (!creatorProjectCreate(projectId, title, created)) {
                gCreateStatus = created.error;
                continue;
            }
            CreatorProjectLaunch launch;
            launch.shouldStart = true;
            launch.action = "create";
            launch.playtest = true;
            launch.projectId = created.projectId;
            launch.mapId = created.mapId;
            launch.title = created.title;
            launch.workingPath = created.workingPath;
            launch.baseMapPath = created.baseMapPath;
            launch.initialVersion = created.initialVersion;
            launch.manifestHash = created.manifestHash;
            launch.floorId = created.floorId;
            launch.spawnId = created.spawnId;
            requestCreatorProjectLaunch(launch);
            gCreateStatus = "creating and running " + title;
            result.startBlank = true;
        }
    }
    const GuiElement* prefix = layout.get("prefixText");
    if (prefix) {
        uiDrawText(gCreateNamePrefix.c_str(), cs.designToScreenX(prefix->x),
                   cs.designToScreenY(prefix->y), prefix->fontSize,
                   {0.7f, 0.9f, 1.0f, 1.0f});
    }
    const GuiElement* preview = layout.get("previewText");
    if (preview) {
        uiDrawText(("Display name: " + fullTitle).c_str(),
                   cs.designToScreenX(preview->x),
                   cs.designToScreenY(preview->y), preview->fontSize,
                   {0.62f, 0.78f, 0.9f, 1.0f});
    }
    const GuiElement* templateText = layout.get("templateText");
    if (templateText) {
        uiDrawText(("Template: " + gCreateTemplate + " (default)").c_str(),
                   cs.designToScreenX(templateText->x),
                   cs.designToScreenY(templateText->y),
                   templateText->fontSize, {0.62f, 0.78f, 0.9f, 1.0f});
    }
    drawCreateStatus(layout);
    return result;
}

struct MyCreationsMenuResult
{
    bool edit = false;
    bool playLocal = false;
    bool goBack = false;
};

static std::vector<MimitaProjectCatalog::Project> gMyProjects;
static std::string gMySelectedProject;
static std::string gMyStatus;
static int gMyPage = 0;
static bool gMyActive = false;
static bool gMyShowAllOwners = false;
static std::string gMyTypeFilter = "all";
static std::string gMySortMode = "updated";
static std::string gMyScopeFilter = "my";
static std::string gMyQueryLast;
static std::string gMyQuery;
static constexpr int kMyRowsPerPage = 7;

static const MimitaProjectCatalog::Project* selectedProjectSummary()
{
    for (const auto& project : gMyProjects)
        if (project.id == gMySelectedProject)
            return &project;
    return nullptr;
}

static std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    return value;
}

static void refreshMyCreations()
{
    gMyProjects.clear();
    MimitaProjectCatalog::ListResult listed = MimitaProjectCatalog::list(false);
    if (!listed.ok) {
        gMyStatus = "project list failed: " + listed.error;
        return;
    }
    const std::string query = lowerCopy(GuiBindings::instance().get("creator.search_query"));
    gMyQuery = query;
    gMyQueryLast = query;
    for (auto& project : listed.projects) {
        if (gMyScopeFilter == "my" && project.scope != "my") continue;
        if (gMyTypeFilter != "all" && project.kind != gMyTypeFilter) continue;
        if (!query.empty()) {
            const std::string hay = lowerCopy(project.title + " " + project.sourceId + " " +
                                              project.kind + " " + project.owner);
            if (hay.find(query) == std::string::npos) continue;
        }
        gMyProjects.push_back(std::move(project));
    }
    std::stable_sort(gMyProjects.begin(), gMyProjects.end(),
                     [](const MimitaProjectCatalog::Project& a,
                        const MimitaProjectCatalog::Project& b) {
        if (gMySortMode == "name") return lowerCopy(a.title) < lowerCopy(b.title);
        if (gMySortMode == "kind") {
            if (a.kind != b.kind) return a.kind < b.kind;
            return lowerCopy(a.title) < lowerCopy(b.title);
        }
        return a.updatedAtUtc > b.updatedAtUtc;
    });
    GuiBindings::instance().set("creator.type_filter_label",
                                "TYPE: " + (gMyTypeFilter == "all" ? std::string("ALL") : gMyTypeFilter));
    GuiBindings::instance().set("creator.sort_label",
                                "SORT: " + (gMySortMode == "updated" ? std::string("UPDATED") :
                                 (gMySortMode == "name" ? std::string("NAME") : std::string("TYPE"))));
    GuiBindings::instance().set("creator.scope_filter_label",
                                "SCOPE: " + (gMyScopeFilter == "all" ? std::string("ALL LOCAL") : std::string("MINE")));
    if (gMySelectedProject.empty() ||
        !selectedProjectSummary()) {
        gMySelectedProject = gMyProjects.empty() ? "" : gMyProjects.front().id;
    }
    const int pages = std::max(1, ((int)gMyProjects.size() +
                                   kMyRowsPerPage - 1) / kMyRowsPerPage);
    gMyPage = std::clamp(gMyPage, 0, pages - 1);
    if (const auto* selected = selectedProjectSummary())
        GuiBindings::instance().set("creator.rename_name", selected->title);
    if (listed.rootMissing)
        gMyStatus = "projects folder was missing; created an empty collection";
    else if (!listed.warnings.empty())
        gMyStatus = "projects could not be read: " + listed.warnings.front();
    else
        gMyStatus.clear();
}

static void myCreationsMenuSetActive(bool active)
{
    if (active && !gMyActive) {
        gMyPage = 0;
        gMySelectedProject.clear();
        refreshMyCreations();
    }
    gMyActive = active;
}

static bool renameCreativeCatalogProject(const MimitaProjectCatalog::Project& project,
                                         const std::string& title,
                                         std::string& error)
{
    const std::string manifestPath = project.location + "/project.json";
    std::ifstream in(manifestPath, std::ios::binary);
    if (!in.is_open()) {
        error = "cannot open manifest: " + manifestPath;
        return false;
    }
    nlohmann::json doc;
    try { in >> doc; } catch (const std::exception& e) {
        error = std::string("invalid manifest: ") + e.what();
        return false;
    }
    doc["name"] = title.empty() ? project.title : title;
    if (!MimitaPaths::writeTextAtomic(manifestPath, doc.dump(2) + "\n", &error))
        return false;
    return true;
}

static std::string uniqueCreativeCatalogId(const std::string& sourceId)
{
    for (int index = 1; index < 1000; ++index) {
        const std::string candidate = sourceId + "-copy" +
            (index == 1 ? std::string() : "-" + std::to_string(index));
        if (!MimitaCreative::CreativeKernel::instance().projectExists(candidate))
            return candidate;
    }
    return sourceId + "-copy";
}

static void setCreatorLaunchFromProject(const MimitaProjectCatalog::Project& project,
                                        const CreatorProjectResult& opened,
                                        const char* action,
                                        bool playtest,
                                        MyCreationsMenuResult& result)
{
    CreatorProjectLaunch launch;
    launch.shouldStart = true;
    launch.action = action;
    launch.playtest = playtest;
    launch.projectId = opened.projectId;
    launch.mapId = opened.mapId;
    launch.title = opened.title;
    launch.workingPath = opened.workingPath;
    launch.baseMapPath = opened.baseMapPath;
    launch.initialVersion = opened.initialVersion;
    launch.manifestHash = opened.manifestHash;
    launch.floorId = opened.floorId;
    launch.spawnId = opened.spawnId;
    requestCreatorProjectLaunch(launch);
    if (playtest) result.playLocal = true;
    else result.edit = true;
}

static MyCreationsMenuResult drawMyCreationsMenu(GLFWwindow* win)
{
    MyCreationsMenuResult result;
    GuiLayout& layout = GuiLayoutManager::instance().getLayout(
        "config/gui/my-creations-menu.json");
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    for (const std::string& id : layout.elementIds()) {
        const GuiElement* elem = layout.get(id);
        if (!elem || !elem->visible) continue;
        if (elem->type == "panel" || elem->type == "text" ||
            elem->type == "label") {
            drawGuiElement(win, *elem);
            continue;
        }
        UIButtonState s = drawGuiElement(win, *elem);
        if (!s.clicked) continue;
        if (id == "backButton") result.goBack = true;
        else if (id == "refreshButton") refreshMyCreations();
        else if (id == "prevPage") {
            if (gMyPage > 0) --gMyPage;
        } else if (id == "nextPage") {
            const int pages = std::max(1, ((int)gMyProjects.size() +
                                           kMyRowsPerPage - 1) / kMyRowsPerPage);
            if (gMyPage + 1 < pages) ++gMyPage;
        } else if (id == "editButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else if (selected->kind == "video") {
                std::string error;
                if (!LuauScriptHost::launchVideoEditorProject(
                        selected->sourceId, selected->title, error)) {
                    gMyStatus = "open failed: " + error;
                } else {
                    gMyStatus.clear();
                    result.edit = true;
                }
            } else if (selected->kind == "map" || selected->kind == "game") {
                CreatorProjectResult opened;
                if (!creatorProjectOpen(selected->sourceId, "", opened)) {
                    gMyStatus = opened.error;
                } else {
                    setCreatorLaunchFromProject(*selected, opened, "edit", false, result);
                }
            } else {
                gMyStatus = "no editor is available for this project type yet";
            }
        } else if (id == "hostPublicButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else if (selected->kind == "map" || selected->kind == "game") {
                CreatorProjectResult opened;
                if (!creatorProjectOpen(selected->sourceId, "", opened)) {
                    gMyStatus = opened.error;
                } else {
                    setCreatorLaunchFromProject(*selected, opened, "host_public", true, result);
                }
            } else {
                gMyStatus = "HOST PUBLIC is only available for map/game projects";
            }
        } else if (id == "playLocalButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else if (selected->kind == "map" || selected->kind == "game") {
                CreatorProjectResult opened;
                if (!creatorProjectOpen(selected->sourceId, "", opened)) {
                    gMyStatus = opened.error;
                } else {
                    setCreatorLaunchFromProject(*selected, opened, "play_local", true, result);
                }
            } else {
                gMyStatus = "PLAY LOCAL is only available for map/game projects";
            }
        } else if (id == "renameButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else if (selected->source == "legacy-video") {
                gMyStatus = "legacy video project: open it once to create its C01 manifest, then rename";
            } else {
                std::string title =
                    GuiBindings::instance().get("creator.rename_name");
                if (title.empty()) title = selected->title;
                std::string error;
                bool renamed = false;
                if (selected->source == "world") {
                    MimitaWorldProject::WorldProjectManifest manifest;
                    if (!MimitaWorldProject::WorldProjectStore::instance()
                             .readManifest(selected->sourceId, manifest, &error)) {
                        gMyStatus = "rename failed: " + error;
                    } else {
                        manifest.title = title;
                        manifest.updatedUtc =
                            MimitaWorldProject::WorldProjectStore::utcNow();
                        renamed = MimitaWorldProject::WorldProjectStore::instance()
                            .writeManifest(manifest, &error);
                        if (!renamed) gMyStatus = "rename failed: " + error;
                    }
                } else if (selected->source == "creative") {
                    renamed = renameCreativeCatalogProject(*selected, title, error);
                    if (!renamed) gMyStatus = "rename failed: " + error;
                } else {
                    gMyStatus = "rename is not available for " + selected->kind + " projects";
                }
                if (renamed) {
                    gMyStatus = "renamed to " + title;
                    refreshMyCreations();
                }
            }
        } else if (id == "duplicateButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else if (selected->source == "creative") {
                const std::string newId = uniqueCreativeCatalogId(selected->sourceId);
                const auto fork = MimitaCreative::CreativeKernel::instance().forkProject(
                    selected->sourceId, newId, "local", "main", "main",
                    "gui", "my_creations");
                if (!fork.accepted) {
                    gMyStatus = "duplicate failed: " +
                        (fork.reason.empty() ? fork.reason_code : fork.reason);
                } else {
                    // Give the copy a distinguishable human-readable name.
                    MimitaProjectCatalog::Project copied = *selected;
                    copied.sourceId = newId;
                    copied.location = (std::filesystem::path(
                        MimitaPaths::creativeProjectsRoot()) / newId).string();
                    std::string renameError;
                    renameCreativeCatalogProject(copied,
                        selected->title + " copy", renameError);
                    gMyStatus = "duplicated as " + newId;
                    refreshMyCreations();
                    gMySelectedProject = selected->kind + ":" + newId;
                }
            } else if (selected->kind == "map" || selected->kind == "game") {
                const std::string newId = uniqueCreatorProjectId(selected->sourceId + "-copy");
                CreatorProjectResult cloned;
                if (newId.empty() ||
                    !creatorProjectClone(selected->sourceId, newId,
                                         selected->title + " copy", cloned)) {
                    gMyStatus = "duplicate failed: " + cloned.error;
                } else {
                    gMyStatus = "duplicated as " + cloned.projectId;
                    refreshMyCreations();
                    gMySelectedProject = "map:" + cloned.projectId;
                }
            } else if (selected->source == "legacy-video") {
                gMyStatus = "legacy video project: open it once to create its C01 manifest, then duplicate";
            } else {
                gMyStatus = "duplicate is not available for " + selected->kind + " projects";
            }
        } else if (id == "typeFilterButton") {
            static const char* kinds[] = {"all", "video", "map", "game", "audio", "image", "animation", "other", nullptr};
            int next = 1;
            for (int i = 0; kinds[i]; ++i) if (gMyTypeFilter == kinds[i]) { next = i + 1; break; }
            if (!kinds[next]) next = 0;
            gMyTypeFilter = kinds[next];
            refreshMyCreations();
        } else if (id == "sortButton") {
            gMySortMode = gMySortMode == "updated" ? "name" : (gMySortMode == "name" ? "kind" : "updated");
            refreshMyCreations();
        } else if (id == "scopeButton") {
            gMyScopeFilter = gMyScopeFilter == "my" ? "all" : "my";
            refreshMyCreations();
        } else if (id == "openFolderButton") {
            const auto* selected = selectedProjectSummary();
            if (!selected) {
                gMyStatus = "select a project";
            } else {
                ShellExecuteA(nullptr, "open", selected->location.c_str(),
                              nullptr, nullptr, SW_SHOWNORMAL);
                gMyStatus = "opened " + selected->location;
            }
        }
    }

    {
        const std::string currentQuery =
            lowerCopy(GuiBindings::instance().get("creator.search_query"));
        if (currentQuery != gMyQueryLast)
            refreshMyCreations();
    }
    const int pages = std::max(1, ((int)gMyProjects.size() +
                                   kMyRowsPerPage - 1) / kMyRowsPerPage);
    const int first = gMyPage * kMyRowsPerPage;
    const int last = std::min(first + kMyRowsPerPage, (int)gMyProjects.size());
    float y = 230.0f;
    for (int i = first; i < last; ++i) {
        const auto& project = gMyProjects[i];
        const bool selected = project.id == gMySelectedProject;
        std::string displayTitle = project.title.empty() ? project.sourceId : project.title;
        if (displayTitle.size() > 40)
            displayTitle = displayTitle.substr(0, 37) + "...";
        const std::string label = displayTitle + "  [" + project.kind + " | " +
            project.owner + "]";
        if (uiButton(win, label.c_str(), {360.0f, y, 1200.0f, 48.0f},
                     selected ? glm::vec4(0.35f, 0.58f, 0.95f, 1.0f)
                              : glm::vec4(0.17f, 0.22f, 0.3f, 1.0f)).clicked) {
            gMySelectedProject = project.id;
            GuiBindings::instance().set("creator.rename_name", project.title);
            gMyStatus.clear();
        }
        y += 56.0f;
    }

    char pageText[64];
    std::snprintf(pageText, sizeof(pageText), "Page %d / %d", gMyPage + 1, pages);
    uiDrawText(pageText, cs.designToScreenX(960.0f), cs.designToScreenY(930.0f),
               0.28f, {0.72f, 0.78f, 0.88f, 1.0f});
    if (const auto* selected = selectedProjectSummary()) {
        const std::string pathLine = "Path: " + selected->location;
        char metaLine[384];
        std::snprintf(metaLine, sizeof(metaLine),
                      "Type: %s   Owner: %s   Scope: %s   Sync: %s   Updated: %s%s",
                      selected->kind.c_str(), selected->owner.c_str(),
                      selected->scope.c_str(), selected->syncStatus.c_str(),
                      selected->updatedAtUtc.c_str(),
                      selected->missingDetail.empty() ? "" :
                          ("   Missing: " + selected->missingDetail).c_str());
        uiDrawText(pathLine.c_str(), cs.designToScreenX(560.0f),
                   cs.designToScreenY(730.0f), 0.22f,
                   {0.62f, 0.76f, 0.9f, 1.0f});
        uiDrawText(metaLine, cs.designToScreenX(560.0f),
                   cs.designToScreenY(758.0f), 0.22f,
                   {0.62f, 0.76f, 0.9f, 1.0f});
    }
    if (!gMyStatus.empty()) {
        uiDrawText(gMyStatus.c_str(), cs.designToScreenX(560.0f),
                   cs.designToScreenY(192.0f), 0.26f,
                   {1.0f, 0.45f, 0.3f, 1.0f});
    } else if (gMyProjects.empty()) {
        uiDrawText("No local projects yet. Use CREATE to make one.",
                   cs.designToScreenX(560.0f), cs.designToScreenY(192.0f), 0.26f,
                   {0.75f, 0.8f, 0.9f, 1.0f});
    }
    return result;
}

void guiMain(GLFWwindow* win, GameState& state)
{
    AuthSystem& auth = AuthSystem::instance();
    AuthController& authCtrl = AuthController::instance();

    if (auth.state() == AuthState::Checking)
        auth.tickValidate();

    if (gGuiMenuState == GUI_MENU_AUTH)
    {
        bool sessionFound = (auth.state() == AuthState::Authenticated);
        bool sessionOffline = (auth.state() == AuthState::Offline);

        if (sessionFound || sessionOffline)
        {
            gGuiMenuState = GUI_MENU_MAIN;
        }
        else
        {
            if (authCtrl.runtime().state == AuthState::SignedOut ||
                authCtrl.runtime().state == AuthState::CheckingStoredSession)
            {
                authCtrl.checkStoredSession();
            }
            if (authCtrl.runtime().state == AuthState::SignedIn)
            {
                gGuiMenuState = GUI_MENU_MAIN;
            }
            else
            {
                gGuiMenuState = GUI_MENU_LOGIN;
                loginMenuSetActive(true);
            }
        }
    }

    GuiLayoutManager::instance().pollReload();
    uiBeginFrame(win, "menu", true);
    GuiEditor::instance().setActiveLayout(layoutFileForMenu(gGuiMenuState));
    bool mainMenuFrameRendered = false;

    switch (gGuiMenuState)
    {
        case GUI_MENU_AUTH:
        case GUI_MENU_MAIN:
        {
            MainMenuResult r = drawMainMenu(win);
            mainMenuFrameRendered = true;
            // Shared Luau app windows (including the updater UI) render above
            // the main menu. No duplicate native prompt is drawn while this
            // script is live.
            LuauAppUi::render(win);

            if (r.goPlay)
            {
                // Play now opens the community server browser/create flow.
                // Duel queue remains disabled until it is intentionally restored.
                onlineMenuSetActive(true);
                gGuiMenuState = GUI_MENU_SERVERS;
            }
            else if (r.goCreate)
            {
                gCreateStatus.clear();
                GuiBindings::instance().set("creator.project_name", "");
                gGuiMenuState = GUI_MENU_CREATE;
            }
            else if (r.goMyCreations)
            {
                myCreationsMenuSetActive(true);
                gGuiMenuState = GUI_MENU_MY_CREATIONS;
            }
            else if (r.goSettings)
            {
                AnalyticsManager::instance().trackUi("settings_opened");
                LuauScriptHost::openSettingsUi();
                gGuiMenuState = GUI_MENU_SETTINGS;
            }
            else if (r.goReplays)
            {
                printf("[MAIN MENU] switching to replay menu\n");
                AnalyticsManager::instance().trackUi("replay_viewed");
                gGuiMenuState = GUI_MENU_REPLAY;
            }
            else if (r.goAvatarCreator)
            {
                printf("[MAIN MENU] switching to avatar creator\n");
                AnalyticsManager::instance().trackUi("outfit_editor_opened");
                gGuiMenuState = GUI_MENU_AVATAR_CREATOR;
            }
            else if (r.goExit)
                glfwSetWindowShouldClose(win, GLFW_TRUE);
            else if (r.switchAccount)
            {
                printf("[MAIN MENU] switching account\n");
                auth.clearSession();
                authPopupReset();
                ShellExecuteA(nullptr, "open",
                    "https://mimita.fun/clientsignin",
                    nullptr, nullptr, SW_SHOWNORMAL);
            }
            else if (r.logOut)
            {
                printf("[MAIN MENU] logging out\n");
                auth.logout();
            }
            else if (r.enterSignInCode)
            {
                printf("[MAIN MENU] Enter Sign-In Code clicked\n");
                authPopupStartCodeInput();
            }
            else if (r.goLogin)
            {
                printf("[MAIN MENU] switching to login screen\n");
                loginMenuSetActive(true);
                gGuiMenuState = GUI_MENU_LOGIN;
            }
            else if (r.goHelp)
            {
                gGuiMenuState = GUI_MENU_HELP;
            }
            else if (r.goFriends)
            {
                socialRefreshNow();
                gGuiMenuState = GUI_MENU_FRIENDS;
            }

            break;
        }

        case GUI_MENU_FRIENDS:
        {
            FriendsMenuResult r = drawFriendsMenu(win);
            if (r.goBack)
                gGuiMenuState = GUI_MENU_MAIN;
            break;
        }

        case GUI_MENU_PLAY:
        {
            PlayMenuResult r = drawPlayMenu(win);

            if (r.goCompetitive)
            {
                LoadCompetitiveProfile("default");
                RefreshCompetitiveProfileFromApi();
                printf("[COMP] Opening competitive menu, MMR=%d\n",
                       GetCompetitiveProfile().mmr);
                gGuiMenuState = GUI_MENU_COMPETITIVE;
            }
            else if (r.goCompetitiveSignIn)
            {
                gGuiMenuState = GUI_MENU_SIGN_IN;
            }
            else if (r.goDuels)
            {
                gGuiMenuState = GUI_MENU_DUEL_CONFIG;
            }
            else if (r.goQueueDuels)
            {
                // Enter the duels queue: sandbox practice + matchmaking.
                DuelQueue::instance().startQueue(
                    DuelQueue::defaultProfileId(),
                    AuthSystem::instance().displayName(),
                    "", GamemodeMapPool::instance().list());
                if (mimita::game::gameStatePtr()) *mimita::game::gameStatePtr() = GAME_PLAYING;
            }
            else if (r.goBombTag)
            {
                gGuiMenuState = GUI_MENU_BOMB_TAG_CONFIG;
            }
            else if (r.goOnline)
            {
                onlineMenuSetActive(true);
                gGuiMenuState = GUI_MENU_SERVERS;
            }
            else if (r.goPractice)
            {
                gGuiMenuState = GUI_MENU_PRACTICE;
            }
            else if (r.goBack)
            {
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_COMPETITIVE:
        {
            // Refresh MMR animation each frame
            updateMmrAnimation(0.016f);

            auto action = drawCompetitiveMenu(win);
            if (action == CompetitiveMenuAction::FindMatch)
            {
                // Mark as competitive match before starting
                setCompetitiveMatchActive(true, 5000);
                // Start a competitive duel vs NPCs (first to 5 kills)
                DuelConfig cfg;
                cfg.numNpcs = 1;
                cfg.killsToWin = 5;
                cfg.duelLengthSeconds = 300;
                cfg.npcDifficulty = 5.0f;
                cfg.npcNames = {"Competitive Bot"};
                cfg.enabled = true;
                gPendingDuelConfig.startDuel = true;
                gPendingDuelConfig.numNpcs = cfg.numNpcs;
                gPendingDuelConfig.killsToWin = cfg.killsToWin;
                gPendingDuelConfig.duelLengthSeconds = cfg.duelLengthSeconds;
                gPendingDuelConfig.npcDifficulty = cfg.npcDifficulty;

                if (mimita::game::gameStatePtr()) *mimita::game::gameStatePtr() = GAME_PLAYING;
            }
            else if (action == CompetitiveMenuAction::GoBack)
            {
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_LEADERBOARD:
        {
            if (drawLeaderboardMenu(win) == LeaderboardMenuAction::GoBack)
            {
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_COMPETITIVE_RESULT:
        {
            updateMmrAnimation(0.016f);
            auto action = drawCompetitiveResultScreen(win);
            if (action == CompetitiveResultAction::PlayAgain)
            {
                DuelConfig cfg;
                cfg.numNpcs = 1;
                cfg.killsToWin = 5;
                cfg.duelLengthSeconds = 300;
                cfg.npcDifficulty = 5.0f;
                cfg.npcNames = {"Competitive Bot"};
                cfg.enabled = true;
                gPendingDuelConfig.startDuel = true;
                gPendingDuelConfig.numNpcs = cfg.numNpcs;
                gPendingDuelConfig.killsToWin = cfg.killsToWin;
                gPendingDuelConfig.duelLengthSeconds = cfg.duelLengthSeconds;
                gPendingDuelConfig.npcDifficulty = cfg.npcDifficulty;

                if (mimita::game::gameStatePtr()) *mimita::game::gameStatePtr() = GAME_PLAYING;
                gGuiMenuState = GUI_MENU_MAIN;
            }
            else if (action == CompetitiveResultAction::ExitToMenu)
            {
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_PRACTICE:
        {
            PracticeMenuResult r = drawPracticeMenu(win);

            if (r.goSandbox)
            {
                sandboxMapMenuSetActive(true);
                gGuiMenuState = GUI_MENU_SANDBOX_MAPS;
            }
            else if (r.goBack)
            {
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_SANDBOX_MAPS:
        {
            SandboxMapMenuResult r = drawSandboxMapMenu(win);
            if (r.startSandbox)
            {
                gPendingSandboxMap.shouldStart = true;
                gPendingSandboxMap.mapPath = r.mapPath;
                sandboxMapMenuSetActive(false);
                state = GAME_PLAYING;
            }
            else if (r.goBack)
            {
                sandboxMapMenuSetActive(false);
                gGuiMenuState = GUI_MENU_PRACTICE;
            }
            break;
        }

        case GUI_MENU_SETTINGS:
        {
            if (LuauScriptHost::settingsUiReady())
            {
                // R-GUI-LUAU-SETTINGS-01: the live-editable Luau Settings app
                // replaces the native/JSON presentation; native remains the
                // fallback only while the script has not loaded.
                LuauAppUi::render(win);
                if (!LuauScriptHost::settingsUiOpen())
                    gGuiMenuState = GUI_MENU_MAIN;
                break;
            }
            SettingsMenuResult r = drawSettingsMenu(win);
            LuauAppUi::render(win);

            if (r.signOut)
            {
                AuthSystem::instance().logout();
                gGuiMenuState = GUI_MENU_AUTH;
            }
            else if (r.goBack)
            {
                LuauScriptHost::closeSettingsUi();
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_SERVERS:
        {
            // Sync display with server state (external process or listen server)
            bool serverActive = gListenServer.active || gServerProcessLaunched;
            onlineMenuSetServerRunning(serverActive);
            if (gListenServer.active)
                onlineMenuSetServerCode(gListenServer.serverCode);
            else if (gServerProcessLaunched && !gServerLaunchSettings.serverCode.empty())
                onlineMenuSetServerCode(gServerLaunchSettings.serverCode);

            // Keep the browser aware of the locally hosted room so it pings
            // the host's own server via 127.0.0.1 instead of the external IP.
            {
                const std::string ownCode = gListenServer.active
                    ? gListenServer.serverCode
                    : gServerLaunchSettings.serverCode;
                MimitaNet::serverBrowserSetOwnRoomCode(
                    serverActive && !ownCode.empty() ? ownCode : std::string());
            }

            OnlineMenuResult r = drawOnlineMenu(win);
            if (!r.serverPresetId.empty())
            {
                std::string error;
                if (launchConfiguredServerPreset(r.serverPresetId, error))
                {
                    onlineMenuSetServerCode("");
                    onlineMenuSetActive(false);
                    state = GAME_PLAYING;
                }
                else
                    onlineMenuSetServerCode(error);
            }
            else if (r.startServer)
            {
                onlineMenuSetServerCode("");
                if (!gListenServer.active && !gServerProcessLaunched)
                {
                    // Read settings from UI bindings before starting
                    readServerSettingsFromBindings();
                    if (gServerLaunchSettings.passwordProtected &&
                        gServerLaunchSettings.password.empty()) {
                        onlineMenuSetServerCode("Enter a private password");
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network, StructuredLevel::Errors,
                            "network.gui-server.password-required", "",
                            "private server start blocked until a password is entered",
                            0,
                            {{"mode", gServerLaunchSettings.gameMode}},
                            __FILE__, __LINE__, __func__);
                        break;
                    }

                    // Coordinator is the single source of truth — clear so we wait for it
                    gServerLaunchSettings.serverCode.clear();
                    onlineMenuSetServerCode("Creating room...");

                    // Launch server as separate process with a visible CMD window
                    const bool processLaunched = launchServerProcess(gServerLaunchSettings);

                    if (processLaunched)
                    {
                        gServerLaunchSettings.externalProcessLaunched = true;
                        printf("[ONLINE MENU] External server process launched port=%u code=%s map=%s\n",
                               gServerLaunchSettings.port, gServerLaunchSettings.serverCode.c_str(),
                               gServerLaunchSettings.mapName.c_str());
                        printf("[ONLINE MENU] waiting for local server gameplay readiness before joining\n");
                        queueLocalServerClientJoin(gServerLaunchSettings, true);
                    }
                    else
                    {
                        // Fallback: listen server only (in-process)
                        if (MimitaNet::startListenServer(gListenServer, gServerLaunchSettings.port,
                            "", "", &gServerLaunchSettings))
                        {
                            printf("[ONLINE MENU] Listen server started (fallback) port=%u code=%s map=%s\n",
                                   gServerLaunchSettings.port, gListenServer.serverCode.c_str(),
                                   gServerLaunchSettings.mapName.c_str());

                            Debug::log(
                                Debug::Category::Networking,
                                "[COMMUNITY AUTO CONNECT] room=%s source=listen-server\n",
                                gListenServer.serverCode.c_str());

                            queueLocalServerClientJoin(gServerLaunchSettings, true);
                            onlineMenuSetActive(false);
                            state = GAME_PLAYING;
                        }
                    }
                }
            }
            else if (r.stopServer)
            {
                if (gListenServer.active || gServerProcessLaunched)
                {
                    if (MP_CONTEXT.active)
                        MimitaNet::mpShutdown(MP_CONTEXT);

                    stopServerProcess();
                    if (gListenServer.active)
                        MimitaNet::stopListenServer(gListenServer);
                    onlineMenuSetServerRunning(false);
                    onlineMenuSetServerCode("");
                }
            }
            else if (r.connectToServer)
                {
                    if (r.roomCode.empty())
                    {
                        Debug::warn(
                            Debug::Category::Networking,
                            "[ROOM JOIN FAILED] reason=empty-room-code\n");

                        onlineMenuSetServerCode("Enter a room code");
                    }
                    else
                    {
                        ServerJoinRequest request;
                        request.roomCode = r.roomCode;
                        request.serverName = r.serverName;
                        request.mapName = r.mapName;
                        request.passwordProtected = r.passwordProtected;
                        request.source = "browser";
                        if (r.passwordProtected)
                        {
                            gPasswordJoinRequest = request;
                            PasswordPopup::open(r.roomCode, r.serverName);
                        }
                        else
                        {
                            queueServerJoin(request);
                            onlineMenuSetActive(false);
                            // Temporary until there is a dedicated GAME_CONNECTING state.
                            state = GAME_PLAYING;
                        }
                    }
                }
            else if (r.goBack)
            {
                onlineMenuSetActive(false);
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_DUEL_CONFIG:
        {
            DuelConfigResult r = drawDuelConfigMenu(win);
            if (r.startDuel) {
                gPendingDuelConfig = r;
                state = GAME_PLAYING;
            }
            else if (r.goBack)
            {
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_BOMB_TAG_CONFIG:
        {
            BombTagConfigResult r = drawBombTagConfigMenu(win);
            if (r.start) {
                gPendingBombTagConfig = r;
                state = GAME_PLAYING;
            }
            else if (r.goBack)
            {
                gGuiMenuState = GUI_MENU_PLAY;
            }
            break;
        }

        case GUI_MENU_SERVER_INFO:
        {
            ServerInfoResult r = drawServerInfoMenu(win, gServerAddress, gServerRunning);
            if (r.startServer)
            {
                if (!gListenServer.active)
                {
                    MimitaNet::startListenServer(gListenServer, MimitaNet::DEFAULT_PORT);
                    gServerRunning = gListenServer.active;
                }
            }
            if (r.connect)
            {
                serverInfoMenuSetActive(false);
                gPendingConnect.shouldConnect = true;
                gPendingConnect.roomCode = gListenServer.active ? gListenServer.serverCode : onlineMenuGetServerCode();
                state = GAME_PLAYING;
            }
            else if (r.goBack)
                gGuiMenuState = GUI_MENU_SERVERS;
            break;
        }

        case GUI_MENU_SIGN_IN:
        {
            SignInMenuResult r = drawSignInMenu(win);
            if (r.signedIn || r.goBack)
            {
                signInMenuSetActive(false);
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_LOGIN:
        {
            LoginMenuResult r = drawLoginMenu(win);
            if (r.signedIn)
            {
                loginMenuSetActive(false);
                gGuiMenuState = GUI_MENU_MAIN;
            }
            else if (r.goBack)
            {
                loginMenuSetActive(false);
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_HELP:
        {
            HelpMenuResult r = drawHelpMenu(win);
            if (r.goBack)
                gGuiMenuState = GUI_MENU_MAIN;
            break;
        }

        case GUI_MENU_REPLAY:
        {
            ReplayBrowser& browser = REPLAY_BROWSER;
            browser.setOpen(true);
            browser.draw();

            // Back button using layout
            GuiLayout& rl = GuiLayoutManager::instance().getLayout("config/gui/replay-menu.json");
            const GuiElement* bb = rl.get("backButton");
            if (bb && uiButton(win, "BACK", {bb->x, bb->y, bb->w, bb->h}, {0.7f, 0.2f, 0.2f, 1.0f}).clicked)
            {
                browser.setOpen(false);
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_CREATE:
        {
            CreateMenuResult r = drawCreateMenu(win);
            if (r.startBlank)
            {
                gGuiMenuState = GUI_MENU_MAIN;
                state = GAME_PLAYING;
            }
            else if (r.goBack)
            {
                gCreateStatus.clear();
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_CREATE_3D:
            drawCreate3DMenu(win);
            break;

        case GUI_MENU_CREATE_VIDEO:
            drawCreateVideoMenu(win);
            break;

        case GUI_MENU_VIDEO_EDITOR:
        {
            static auto lastEditorTick = std::chrono::steady_clock::now();
            const auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - lastEditorTick).count();
            lastEditorTick = now;
            if (dt < 0.0f || dt > 0.25f) dt = 1.0f / 60.0f;
            if (LuauScriptHost::videoEditorActive())
                LuauScriptHost::editorTick(dt);
            LuauAppUi::render(win);
            if (LuauScriptHost::takeVideoEditorCloseRequested())
            {
                LuauScriptHost::stopVideoEditorProject("closed_by_user");
                gGuiMenuState = GUI_MENU_MAIN;
            }
            else if (!LuauScriptHost::videoEditorActive())
            {
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_CREATE_FLOW:
        {
            CreateMenuResult r = drawCreateFlowMenu(win);
            if (r.startBlank)
            {
                gGuiMenuState = GUI_MENU_MAIN;
                state = GAME_PLAYING;
            }
            break;
        }

        case GUI_MENU_MY_CREATIONS:
        {
            MyCreationsMenuResult r = drawMyCreationsMenu(win);
            if (r.edit || r.playLocal)
            {
                myCreationsMenuSetActive(false);
                gGuiMenuState = GUI_MENU_MAIN;
                state = GAME_PLAYING;
            }
            else if (r.goBack)
            {
                myCreationsMenuSetActive(false);
                gGuiMenuState = GUI_MENU_MAIN;
            }
            break;
        }

        case GUI_MENU_AVATAR_CREATOR:
        {
            // ── 3D Avatar Preview (center panel viewport) ──────────
            // Uses the MenuAvatarPreview player so the character is always
            // centered, animated and fully visible regardless of gameplay.
            MenuAvatarPreview& av = MenuAvatarPreview::instance();
            av.pollHotReload();
            av.update(1.0f / 60.0f, glm::vec3(0.0f, 1.0f, 0.0f));
            av.updateAvatarFreecamInput(win, 1.0f / 60.0f,
                                        !Terminal::instance().isOpen());

            Player* previewPlayer = av.ensurePlayer();
            if (previewPlayer)
            {
                setupPlayerPreviewLighting();

                GuiLayout& layout = GuiLayoutManager::instance().getLayout("config/gui/avatar-creator.json");
                const GuiElement* prevPanel = layout.get("panelPreview");
                int fbW = 0, fbH = 0;
                mimita::game::hostFramebufferSize(fbW, fbH);
                float scaleX = (float)fbW / 1920.0f;
                float scaleY = (float)fbH / 1080.0f;

                float vpX = prevPanel ? prevPanel->x * scaleX : 900.0f * scaleX;
                float vpY = prevPanel ? (1080.0f - prevPanel->y - prevPanel->h) * scaleY : 50.0f * scaleY;
                float vpW = prevPanel ? prevPanel->w * scaleX : 600.0f * scaleX;
                float vpH = prevPanel ? prevPanel->h * scaleY : 900.0f * scaleY;

                // A transient zero-sized framebuffer can occur while the window
                // is being resized. Keep projection and OpenGL viewport inputs valid.
                vpW = std::max(1.0f, vpW);
                vpH = std::max(1.0f, vpH);

                namespace r = mimita::game::render;
                r::pushState();
                r::viewport((int)vpX, (int)vpY, (int)vpW, (int)vpH);
                r::enable(r::Capability::DepthTest);

                int prevRW = gRenderer->width;
                int prevRH = gRenderer->height;
                gRenderer->width = (int)vpW;
                gRenderer->height = (int)vpH;

                r::clearColor(0.035f, 0.040f, 0.055f, 1.0f);
                r::clear(true, true, false);

                const auto& cfg = av.config();

                // Position + rotate the preview character (idle animation runs
                // in av.update above).
                glm::vec3 basePos = cfg.characterPosition + cfg.modelOffset;
                float yaw = cfg.characterRotationDeg.z;
                if (cfg.rotationAxis == "z") yaw += av.rotationAngle();
                if (cfg.lookAtCamera) yaw = 180.0f + (cfg.rotationAxis == "z" ? av.rotationAngle() : 0.0f);
                previewPlayer->pos = basePos;
                previewPlayer->yaw = yaw;
                previewPlayer->meshScale = cfg.characterScale;

                Camera previewCam;
                av.setupCamera(previewCam, previewPlayer->pos, (int)vpW, (int)vpH, true);

                renderPlayer(*previewPlayer, previewCam);

                gRenderer->width = prevRW;
                gRenderer->height = prevRH;
                r::popState();
            }

            AvatarSystem::instance().autosaveUpdate(1.0f / 60.0f);  // ~60fps dt approximation
            AvatarEditorResult r = drawAvatarEditor(win);
            if (r.goBack) {
                gGuiMenuState = GUI_MENU_MAIN;
            }
            if (r.goApply) {
                if (mimita::game::playerPtr()) {
                    AvatarSystem::instance().applyToPlayer(*mimita::game::playerPtr(), true);
                    Terminal::instance().addLog("[AVATAR] Applied to player");
                }
            }
            if (r.goSave) {
                if (mimita::game::playerPtr()) {
                    AvatarSystem::instance().applyToPlayer(*mimita::game::playerPtr(), true);
                    Terminal::instance().addLog("[AVATAR] Saved and applied to player");
                }
            }
            break;
        }
    }

    // Handle password popup result: when user submits password, start the connect
    if (!PasswordPopup::isOpen() && !PasswordPopup::getPassword().empty())
    {
        ServerJoinRequest request = gPasswordJoinRequest;
        request.roomCode = PasswordPopup::getRoomCode();
        request.serverName = PasswordPopup::getServerName();
        request.passwordProtected = true;
        request.password = PasswordPopup::getPassword();
        if (request.source.empty()) request.source = "password_popup";
        gPasswordJoinRequest = {};
        PasswordPopup::clearResult();
        queueServerJoin(request);
        onlineMenuSetActive(false);
        state = GAME_PLAYING;
        printf("[PASSWORD POPUP] connect room=%s\n", request.roomCode.c_str());
    }

    // Draw code login dialog if active (from Enter Sign-In Code button)
    drawAuthCodeDialog(win);

    // Draw password popup on top of everything
    if (PasswordPopup::isOpen())
        PasswordPopup::render(win);

    MusicManager::instance().drawAllOverlay();
    NotificationSystem::instance().render(false);
    UpdateClient::renderPrompt();
    InputCommandSystem::instance().drawInputDebug();
    AnalyticsManager::instance().drawFirstLaunchPopup(win);
    uiRenderFrameDebugOverlay(win, "MENU", false);
    uiEndFrame();
    if (mainMenuFrameRendered)
        UpdateClient::notifyMainMenuFrameRendered();

    GuiEditor::instance().update(win);
}
