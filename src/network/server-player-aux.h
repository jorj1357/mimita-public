#pragma once

// DLL-only per-player auxiliary state for ServerPlayer fields that cannot be
// added to the struct without changing the resident host EXE's private view of
// the ServerPlayer layout (see host-server-entity-adapter.cpp). Keep this map
// keyed by the stable server player id; never store pointers here.

#include <cstdint>
#include <unordered_map>

namespace MimitaNet {

struct ServerPlayerAux
{
    // Normalized secondary/aim held and press-edge state from the input
    // packet's movement flag bit (cursor-locked gameplay or recorded input).
    bool secondaryHeld = false;
    bool secondaryPressed = false;
    // Duel/host-assigned spawn facing; set by session.set_player_spawn.
    float duelSpawnYaw = 0.0f;
};

inline ServerPlayerAux& serverPlayerAux(std::uint32_t playerId)
{
    static std::unordered_map<std::uint32_t, ServerPlayerAux> states;
    return states[playerId];
}

inline void resetServerPlayerAux(std::uint32_t playerId)
{
    serverPlayerAux(playerId) = ServerPlayerAux{};
}

}  // namespace MimitaNet
