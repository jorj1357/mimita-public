// 2026-11-28
/* purpose
* One shared owner for arena boost pad presentation size and the local
* recharge countdown used by the world sphere, the HUD timer, and pickup.
* Does NOT own pad availability or recharge ticks; the server owns those.
*/
#pragma once

#include <cstddef>

#include "gamemode/map-config.h"

// Visible sphere radius in metres. The authored map radius is the gameplay
// pickup radius; the user-facing size is fixed so small and big pads read at a
// glance: small 0.5 m, big 1.0 m.
inline float boostPadVisualRadius(const BoostPadConfig& pad)
{
    return pad.kind == "big" ? 1.0f : 0.5f;
}

// Seconds remaining on a depleted pad, counted down locally between the 10 Hz
// server state packets. Returns 0 when the pad is collectible or the client is
// not in a multiplayer arena.
float arenaBoostPadRemainingSeconds(std::size_t index);

// Client prediction: mark a pad depleted locally and start its display timer.
// The server remains authoritative; its next state packet reconciles this.
void mpPredictBoostPadDepleted(std::size_t index, float seconds);
