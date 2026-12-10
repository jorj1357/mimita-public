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

namespace LuauScriptHost {

struct ServerTickContext
{
    void* players = nullptr;   // std::unordered_map<uint32_t, MimitaNet::ServerPlayer>*
    void* npcs = nullptr;      // std::unordered_map<uint32_t, MimitaNet::ServerNpc>*
    void* npcSystem = nullptr; // NpcSystem*
    void* world = nullptr;     // MimitaNet::HeadlessWorld*
    void* npcWorld = nullptr;  // World*
    std::uintptr_t socket = 0;
    std::uint64_t* packetsOut = nullptr;
    std::uint32_t tick = 0;
};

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

// Server admin/test entry points. setProject pins the authoritative runtime to
// one shared project id (used by a dedicated server that did not open the
// editor). fireForPlayer invokes the registered event callbacks for one player
// through the same dispatcher; it is not a second gameplay path.
void setProject(const std::string& projectId);
bool fireForPlayer(const std::string& event, std::uint32_t playerId);
// Accumulates one wheel delta for the player's script-visible input. Consumed
// by the next server script phase and cleared at the end of that tick.
void pushScroll(std::uint32_t playerId, float delta);

// One-line status for the terminal/editor.
std::string status();

} // namespace LuauScriptHost

// Registered by main-systems.cpp next to registerLuauCommands().
void registerLuauScriptCommands();
