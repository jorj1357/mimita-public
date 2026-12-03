// 2026-12-03
/* purpose
* Name the two tick rates animation touches: the authored clip/keyframe rate and
* the gameplay simulation rate. Convert once here instead of hardcoding 60 in
* clip sampling, action holds, and phase timelines.
* Does NOT own clip data, the simulation loop, or wall-clock presentation.
*/
#pragma once

#include "network/simulation-constants.h"

namespace AnimTick {

// Authored animation data is exported at 60 keys per second. This is a data
// format rate, not the gameplay tick rate.
constexpr float kAuthoredHz = 60.0f;

// Gameplay simulation rate. Today it is also 60, but it is a separate clock.
constexpr float kSimHz =
    static_cast<float>(MimitaNet::GAMEPLAY_SIMULATION_HZ);

// One conversion for advancing authored clip ticks per simulation tick.
constexpr float kAuthoredTicksPerSimTick = kAuthoredHz / kSimHz;

constexpr float authoredTicksToSeconds(float ticks)
{
    return ticks / kAuthoredHz;
}

constexpr float secondsToAuthoredTicks(float seconds)
{
    return seconds * kAuthoredHz;
}

constexpr float simTicksToSeconds(float ticks)
{
    return ticks / kSimHz;
}

constexpr float secondsToSimTicks(float seconds)
{
    return seconds * kSimHz;
}

} // namespace AnimTick
