// Native vehicle AI capability layer exposed to Luau (docs/specs/gamemodes/vehicle-ai.md).
// Owns validation, authoritative control ownership, observation projection,
// team/score access, transactional mode state and event publication. Knows no
// model or game-mode rules; Luau owns scheduling, adapters and match phases.
#pragma once

#include "simulation/vehicle-ai-types.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>

namespace VehicleScriptCapabilities {

using json = nlohmann::json;

// Server tick context bridge (set each authoritative server script phase).
void setNextEntityId(uint32_t* nextEntityId);
uint32_t* nextEntityId();
void setServerVehicleState(void* vehicleState);
void setServerPlayers(void* players);

json listVehicles(uint32_t tick);
json observeVehicle(const json& handleArg, uint32_t tick, std::string* error);
bool claimController(const json& handleArg, const json& ownerArg, uint32_t tick,
                     std::string* error);
bool releaseController(const json& handleArg, const json& ownerArg, uint32_t tick,
                       std::string* error);
bool setControls(const json& handleArg, const json& controlsArg, uint32_t tick,
                 std::string* error);
bool setInputGate(const json& handleArg, bool frozen, uint32_t tick,
                  std::string* error);
bool setBoostPolicy(const json& handleArg, const std::string& policy,
                    std::string* error);
bool resetVehicle(const json& handleArg, const json& poseArg, uint32_t tick,
                  std::string* error);
json spawnVehicle(const json& specArg, uint32_t tick, std::string* error);
bool despawnVehicle(const json& handleArg, uint32_t tick, std::string* error);
json observePads(uint32_t tick);

json observeBall(std::string* error);
bool resetBall(const json& poseArg, uint32_t tick, std::string* error);
// Lua-owned Vehicle Match goal proposals live in DLL-private state (never in
// ServerVehicleState, which is allocated by the shared EXE and must stay
// ABI-stable). Native physics records one proposal per physical crossing and
// the mode script consumes it through ball.observe.
uint64_t recordGoalProposal(const std::string& goalId, int scoringTeam,
                            int goalTeam, uint32_t tick,
                            uint32_t lastTouchNetworkId);

bool setTeam(const json& targetArg, const std::string& team, uint32_t tick,
             std::string* error);
json roster(uint32_t tick);
json getScore();
bool setScore(int blue, int orange, uint32_t tick, std::string* error);

bool commitMode(const json& revisionArg, const json& stateArg, const json& eventsArg,
                uint32_t tick, std::string* error);
json readMode();

// Server-authoritative team/bot roster commands (Task 2).
json botConfig();
bool applyVehicleBotsCommand(const std::string& args, uint32_t tick, std::string* message);
bool setPlayerTeam(uint32_t actorId, const std::string& team, uint32_t tick,
                   std::string* message);
std::string vehicleRosterReport();
void setMatchTimeScale(int scale);
int matchTimeScale();
void setSoakRounds(int rounds);
// Repro-only initial-condition preset applied by the Lua match script at the
// kickoff release boundary (never mutates anything after active play begins).
bool setLabSetup(const std::string& name, std::string* error);
json labSetupState();
// Generic replicated HUD projection populated by mode.commit for the active
// Lua-owned Vehicle Match script. Read by broadcastDuelState on the server
// thread; values are copied from committed runtime state, never from tests.
json modeHud();
// Called by the script host when a script callback fails; committed state is kept.
void markModeFault(const std::string& reason);

json announce(const std::string& text, double seconds, uint32_t tick);

// Generic presentation-only world-space labels (server publishes definitions;
// clients resolve entity attachment, projection and rendering).
bool setWorldLabels(const json& labelsArg, uint32_t tick, std::string* error);

} // namespace VehicleScriptCapabilities
