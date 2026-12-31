// 2026-12-27
// Contiguous per-player movement contact, air-debug, and sprint state.
// Kept out of player.h so movement vocabulary is included only by actual
// movement readers and Player copy/reset stays value-equivalent.
#pragma once

#include "physics/movement/movement-types.h"

struct PlayerMovementState {
    MovementContactSet movementContacts;
    MovementContactHistory movementContactHistory;
    MovementAirDebug airDebug;
    MovementSprintState sprint;
    MovementLadderState ladder;
};
