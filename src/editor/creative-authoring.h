// 2026-12-20
// R-EDITOR-AGENT-01/02/03: discoverable external-agent editor requests over the
// existing host terminal/command queue, shared live buffer access, shared
// authored world operations, and authoritative authored rope runtime sync.
#pragma once

#include <cstdint>
#include <string>

namespace MimitaEditor {

void registerCreativeAuthoringCommands();
// R-MAP-EDITOR-AGENT-01: last structured result JSON from the synchronous
// editor request bridge, used by Luau bindings without duplicating dispatch.
std::string lastEditorResultJson();
// R-MAP-EDITOR-AGENT-01: invoke the same registered `editor` request owner from
// terminal facades without re-tokenizing JSON through the terminal parser.
std::string invokeEditorRequest(const std::string& requestJson);

// Called from the authoritative server gamemode tick. Spawns/refreshes dynamic
// authored blocks and rope constraints and emits bounded physics samples.
void tickAuthoredPhysicsRuntime(std::uint32_t tick);
// Runtime objects cleared (play test/listen-server/map switch): forget tracked
// authored body/constraint ids so the next sync respawns them at authored pose.
void resetAuthoredPhysicsRuntime(const char* reason);

} // namespace MimitaEditor
