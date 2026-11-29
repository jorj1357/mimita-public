#pragma once

#include "network/packets.h"
#include "network/multiplayer-context.h"

#include <string>

namespace MimitaNet {

// Spawn a world-space visual effect for a server disagreement event.
// Called from engineTickNet when disagreementEvents are processed.
void spawnDisagreementEffect(const DisagreementEvent& event);

// Spawn the dedicated backlog-flush effect: a bright sky beam made of stacked
// segments plus the loud bass cue and a label. Used when the local victim had
// to apply queued damage in one step instead of in shot order.
void spawnDamageQueueFlushEffect(const glm::vec3& position, int queuedCount,
                                 float oldestAgeMs);

// Log a disagreement to the structured log and console.
void logDisagreement(const DisagreementEvent& event);

// Spawn a local-only correction indicator (arrow + text) for the corrected player.
// Does not replicate to other players.
void spawnLocalDisagreementIndicator(const DisagreementEvent& event);

// Debug flag
extern bool gDisagreementDebug;

// Hot-reload from config/serverdisagree.json
void pollDisagreementReload();

// Returns true when the server should reject all hits (debug/testing).
// Reads from the "rejectAllHits" field in config/serverdisagree.json.
bool isRejectAllHitsEnabled();

// Minimum number of server ticks between broadcast disagreement effects.
// Reads from "minTicksBetweenEffects" in config/serverdisagree.json.
int disagreementMinTicks();

} // namespace MimitaNet
