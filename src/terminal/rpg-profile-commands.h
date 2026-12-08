#pragma once

#include <cstdint>

struct RpgProfileState;

void registerRpgProfileCommands();

// Called once per client render frame. Throttled internally: binds the active
// world/player scope, loads or seeds the profile, drains I/O results, and
// autosaves changed profiles. Safe to call from the engine tick only.
void rpgProfileTick();

// Publish one complete local profile revision to the connected session host.
// `automatic` suppresses the terminal line for automatic callers.
bool publishProfileSnapshot(const RpgProfileState& profile, bool automatic);
