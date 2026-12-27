// Resident EXE definitions for Player's opaque state-handle destructors.
//
// Player state handle destructors are declared in entities/player.h and were
// moved out of line into the game-owned entities/player.cpp. Resident EXE
// translation units (for example network/server.cpp) instantiate ~Player(),
// which requires these destructor symbols at link time. Keeping the destructor
// definitions here preserves the opaque pImpl layout while keeping the EXE
// linkable without reintroducing gameplay implementation into the host.
#include "entities/player.h"

#include "combat/player-weapon-collision-state.h"
#include "combat/player-weapon-runtime.h"
#include "combat/weapon-collision-debug.h"
#include "entities/actor-body.h"
#include "entities/player-geometry.h"
#include "physics/movement/player-movement-state.h"
#include "gui/hud/chat-state.h"
#include "physics/movement/actor-final-pose-state.h"
#include "vip/vip-appearance.h"

struct PlayerVipState {
    MimitaVip::VipAppearance appearance;
    MimitaVip::VipStyleDetail detail;
};

PlayerFinalPoseState::~PlayerFinalPoseState() = default;
PlayerBodyState::~PlayerBodyState() = default;
PlayerVipStateHandle::~PlayerVipStateHandle() = default;
PlayerChatState::~PlayerChatState() = default;
PlayerWeaponCollisionDebug::~PlayerWeaponCollisionDebug() = default;
PlayerGeometryHandle::~PlayerGeometryHandle() = default;
PlayerMovementHandle::~PlayerMovementHandle() = default;
PlayerWeaponCollisionHandle::~PlayerWeaponCollisionHandle() = default;
PlayerWeaponRuntimeHandle::~PlayerWeaponRuntimeHandle() = default;
