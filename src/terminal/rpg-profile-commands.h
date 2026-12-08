#pragma once

void registerRpgProfileCommands();

// Called once per client render frame. Throttled internally: binds the active
// world/player scope, loads or seeds the profile, drains I/O results, and
// autosaves changed profiles. Safe to call from the engine tick only.
void rpgProfileTick();
