// C01 creative kernel Luau binding hook.
// Installs the reviewed "creative" global table on a sandboxed Luau state.
#pragma once

struct lua_State;

namespace MimitaCreative {
void installLuauBindings(lua_State* state);
}
