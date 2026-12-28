// 07 21 2026, 18 32
/* purpose
* Declares process launch options for headless server and client networking.
* Keeps CLI-owned bind, coordinator, ICE, and bounded-test flags in one struct.
* Exposes small entry points used by main.cpp and process-level harnesses.
* Does NOT own socket creation, packet dispatch, rendering, or gameplay logic.
* Does NOT register rooms, validate movement, or mutate weapon behavior.
* Does NOT change the no-argument single-player launch path.
*/

#pragma once

#include <string>
#include "network/server-listen-state.h"
#include <vector>

namespace MimitaNet {

struct LaunchOptions
{
    bool server = false;
    bool client = false;
    std::string connect;
    bool connectExplicit = false;
    std::string roomCode;
    bool roomCodeExplicit = false;
    std::string bind = "0.0.0.0:1357";
    bool bindExplicit = false;
    std::string roomFilePath;
    std::string roomCodeFilePath;
    std::string name;
    std::string sessionToken;
    std::string mapName;
    std::string hostPlayerName;
    // Optional server-start mode. When set, the server starts this procedural
    // mode automatically as soon as the first client joins.
    std::string proceduralMode;
    uint32_t proceduralSeed = 0;
    uint32_t maxPlayers = 999;
    bool passwordProtected = false;
    std::string password;
    bool npcsEnabled = true;
    uint32_t npcCount = 3;
    uint32_t timeoutSecs = 0;
    bool udpEcho = false;
    bool duel = false;
    std::string gamemodeId = "duel";
    std::string gameMode = "sandbox";
    int weaponSetId = 1;
    bool weaponSetExplicit = false;
    bool autoMapRotation = true;
    uint32_t mapRotationMinutes = 15;
    bool discordNotification = true;
    std::string badconnPreset;
    // Client-only terminal commands executed once after the room connection
    // and gameplay world/player are ready.
    std::vector<std::string> startupCommands;
    // Optional dev-loop-owned JSONL command queue. The client reads requests
    // only after the connection/world readiness gate and executes them on the
    // normal client thread.
    std::string agentCommandFile;
    // R-LUAU-REMOTE-01: --luau-project <id> pins the server's Luau project
    // at startup (hosted world); empty = no pin (terminal luau_project).
    std::string luauProject;
};

LaunchOptions parseLaunchOptions(int argc, char** argv);
void printLaunchUsage();
int runServer(const LaunchOptions& options);

// Forward declaration
struct ServerLaunchSettings;
// Run server with explicit settings (from GUI process launch)
int runServerWithSettings(const ServerLaunchSettings& settings);

} // namespace MimitaNet
