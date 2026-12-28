// 2026-12-13
/* purpose
 * Narrow owner boundary for admitting a runtime-spawned NPC into the
 * authoritative ServerNpc map. Keep this out of server.h so the declaration
 * does not fan out to every server TU.
 */
#pragma once

#include <cstdint>
#include "network/server-npc.h"
#include <unordered_map>

class Npc;

namespace MimitaNet {

struct ServerNpc;

// Create or refresh the authoritative ServerNpc record for one finalized NPC
// body. Native disaster spawn_npc and Luau actor.spawn call this once after
// finalize; the roster path creates the same record directly.
void admitServerNpc(std::unordered_map<std::uint32_t, ServerNpc>& npcs,
                    const Npc& npc, const char* source);

} // namespace MimitaNet
