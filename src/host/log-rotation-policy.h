// 2026-12-06
/* purpose
* Declares the resident cache for the sampled hot journal rotation policy.
* The game generation registers a LogRotationPolicyV1 once; the host copies the
* value and revision so the resident journal sink never calls generation code.
* This file does NOT own the game-side policy, the journal file, or rotation.
*/

#pragma once

#include <cstdint>

namespace mimita::host {

// Effective per-segment journal cap in bytes sampled from the active
// generation. 0 means "use config/debuglogger.json".
std::uint64_t logRotationSegmentBytes();

// Generation whose policy is active, or 0 when the config fallback applies.
std::uint64_t logRotationGeneration();

// Move a pending sampled policy into effect after a successful generation
// commit. With no pending policy the active value is cleared to the config
// fallback, so a generation that does not register cannot inherit stale policy.
void applyPendingLogRotationPolicy(std::uint64_t generation);

// Drop a pending policy without applying it (failed candidate or refused swap).
void discardPendingLogRotationPolicy();

// Clear the active policy, for example before an old generation unloads.
void clearLogRotationPolicy();

}  // namespace mimita::host
