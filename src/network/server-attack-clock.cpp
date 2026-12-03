#include "network/server-attack-clock.h"

#include "network/net_common.h"

#include <algorithm>

namespace MimitaNet {
namespace {
std::uint64_t gAttackSimMs = 0;
std::uint64_t gAttackLastWallMs = 0;
}  // namespace

std::uint64_t attackSimNow() {
    if (gAttackSimMs == 0) {
        const std::uint64_t wall = nowMs();
        gAttackSimMs = wall;
        gAttackLastWallMs = wall;
    }
    return gAttackSimMs;
}

void advanceAttackSimClock() {
    const std::uint64_t wall = nowMs();
    if (gAttackLastWallMs == 0) {
        // Anchor to wall time so player deadlines survive a game-DLL reload
        // and a first shot is not delayed by a reset clock.
        gAttackSimMs = wall;
        gAttackLastWallMs = wall;
        return;
    }
    const std::uint64_t delta = wall > gAttackLastWallMs
        ? wall - gAttackLastWallMs : 0;
    gAttackLastWallMs = wall;
    // A long stall must not create a burst of due shots. The queue age is
    // 250 ms; older requests expire instead of firing late.
    gAttackSimMs += std::min<std::uint64_t>(delta, 250);
}
}  // namespace MimitaNet
