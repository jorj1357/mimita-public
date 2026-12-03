#pragma once

#include <cstdint>

namespace MimitaNet {

// Gameplay-time clock for attack cadence and the queued-fire age. It advances
// once per server tick by the measured wall delta, so it is independent of
// packet arrival jitter and of the raw steady clock. It is initialized from
// the wall clock so a hot-reloaded game DLL does not reset player deadlines
// into the future.
std::uint64_t attackSimNow();
void advanceAttackSimClock();

}  // namespace MimitaNet
