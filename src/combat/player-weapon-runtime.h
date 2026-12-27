// 2026-12-26
// Per-player weapon runtime map owner. Kept out of player.h so WeaponRuntime
// is included only by weapon, NPC, replay, HUD, and network consumers.
#pragma once

#include <string>
#include <unordered_map>

#include "combat/weapon-runtime-types.h"

struct PlayerWeaponRuntimeState {
    std::unordered_map<std::string, WeaponRuntime> runtimes;
};
