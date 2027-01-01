// 2026-12-10
/* purpose
 * Own the persistent world-script runtime: one sandbox per project script,
 * fixed-tick server execution, client presentation execution, capability
 * dispatch, project loading, and live reload.
 * Does NOT reimplement physics, damage, NPC, interaction, audio, or network
 * owners; every capability dispatches to the existing owner.
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace LuauScriptHost {

struct ServerTickContext
{
    void* players = nullptr;   // std::unordered_map<uint32_t, MimitaNet::ServerPlayer>*
    void* npcs = nullptr;      // std::unordered_map<uint32_t, MimitaNet::ServerNpc>*
    void* npcSystem = nullptr; // NpcSystem*
    void* world = nullptr;     // MimitaNet::HeadlessWorld*
    void* npcWorld = nullptr;  // World*
    void* vehicleState = nullptr; // MimitaNet::ServerVehicleState*
    std::uint32_t* nextEntityId = nullptr;
    std::uintptr_t socket = 0;
    std::uint64_t* packetsOut = nullptr;
    std::uint32_t tick = 0;
};

// Authoritative round lifecycle context. The native gamemode owns when a phase
// starts; scripts read it and register one callback per transition.
struct RoundPhaseContext
{
    std::string phase;          // intermission | countdown | active | results
    std::uint32_t round = 0;    // per-server disaster/round number
    std::string disasterId;     // selected disaster id, empty when none
    std::uint64_t tick = 0;     // native transition tick
    std::uint32_t durationTicks = 0;
    std::uint64_t seed = 0;
};

// Queue one native phase transition for the next server script phase. A phase
// is delivered at most once per round; the latest context stays readable via
// mimita.game.round().
void notifyRoundPhase(const RoundPhaseContext& phase);

// Runs the server script phase. Call once per authoritative tick after the
// gameplay owners have produced their state and before replication.
void serverTick(const ServerTickContext& context);

// Runs the client presentation script phase. Call once per client frame.
void clientTick(float dt);

// Destroys every VM. Used on world unload, project change, and module shutdown.
void reset(const char* reason);

// Closes every VM on the calling thread. Called from game shutdown after the
// server loop has stopped; do not call while a tick is executing.
void shutdown();

// True when at least one script revision is active.
bool loaded();

// Parsed, sorted and de-duplicated capabilities declared by one source file's
// @capabilities header. Shared by the runtime and project script-save owner so
// an in-game edit cannot persist a manifest that disagrees with its source.
std::vector<std::string> declaredSourceCapabilities(const std::string& source);
std::string declaredSourceContext(const std::string& source);

// Server admin/test entry points. setProject pins the authoritative runtime to
// one shared project id (used by a dedicated server that did not open the
// editor). fireForPlayer invokes the registered event callbacks for one player
// through the same dispatcher; it is not a second gameplay path.
void setProject(const std::string& projectId);
bool fireForPlayer(const std::string& event, std::uint32_t playerId);
// Accumulates one wheel delta for the player's script-visible input. Consumed
// by the next server script phase and cleared at the end of that tick.
void pushScroll(std::uint32_t playerId, float delta);
// Agent/test input override for one player. action = attack|grab|interact;
// value -1 clears, 0 releases, 1 holds. Applies to that player only.
void pushInput(std::uint32_t playerId, const std::string& action, int value);

// Presentation snapshot for the network layer. Server thread only.
struct HoldSnapshot
{
    std::uint32_t holderId = 0;
    std::uint8_t targetKind = 0; // 1 = physical part, 2 = actor
    std::uint32_t targetId = 0;
    std::uint32_t targetGeneration = 0;
    float distanceM = 0.0f;
    std::uint8_t state = 0; // 1 = active
};
std::vector<HoldSnapshot> activeHolds();

// R-LUAU-PROMPT-01 / R-LUAU-REMOTE-01 snapshot distribution. The server
// runtime caches canonical JSON payloads; the network layer sends them on
// join and drains the dirty flags to broadcast changes. Client thread:
// applyRemoteClientProject validates and installs a server-distributed
// client-context project (replacing the local store poll for that project).
bool clientProjectSnapshot(std::string& json, std::string& revision);
bool takeClientProjectChanged(std::string& json, std::string& revision);
bool interactionsSnapshot(std::string& json, std::uint64_t& revision);
bool takeInteractionsChanged(std::string& json, std::uint64_t& revision);
// R-TDM-LUAU-WEAPON-01: canonical validated Luau weapon definition snapshot.
bool weaponsSnapshot(std::string& json, std::uint64_t& revision);
bool takeWeaponsChanged(std::string& json, std::uint64_t& revision);
bool applyRemoteWeaponDefinitions(const std::string& json,
                                  std::uint64_t revision,
                                  std::uint32_t tick);
// R-AIM-MP-03..06: installs the replicated presentation-only tool visuals
// snapshot for client rendering and local camera/sensitivity modifiers.
bool applyRemoteToolVisuals(const std::string& json,
                            std::uint64_t revision,
                            std::uint32_t tick);
bool applyRemoteClientProject(const std::string& projectId,
                              const std::string& json,
                              const std::string& revision);
// R-TDM-LUAU-LIFECYCLE-01: installs the replicated authoritative map-vote
// snapshot for client-context scripts (read-only presentation state).
bool applyRemoteMapVote(const std::string& json,
                        std::uint64_t revision,
                        std::uint32_t tick);

// One-line status for the terminal/editor.
std::string status();

// Console bridge for the discoverable capability registry: runs one reviewed
// Lua capability through the same sandbox/API dispatcher using a temporary
// single-capability script. Used by `functions call <name> ...`.
bool invokeFromConsole(const std::string& capabilityName,
                       const std::string& argsText,
                       std::string& resultOut, std::string& errorOut);

// C07 Lua-authored video editor session launched from the Create -> Video
// menu. The editor script runs in the shared C03 editor runtime while the
// game is in the menu; persistent edits use the C01/C04 operation pipeline.
void editorTick(float dt);
void updaterUiTick(float dt);
void settingsUiTick(float dt);
void openSettingsUi();
void closeSettingsUi();
bool settingsUiOpen();
bool settingsUiReady();
bool tdmClientHudReady();
bool launchVideoEditorProject(const std::string& projectId,
                              const std::string& title,
                              std::string& error);
void stopVideoEditorProject(const char* reason);
bool videoEditorActive();
std::string videoEditorProjectId();
bool takeVideoEditorCloseRequested();

} // namespace LuauScriptHost

// Registered by main-systems.cpp next to registerLuauCommands().
void registerLuauScriptCommands();
