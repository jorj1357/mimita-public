// 2026-12-03
/* purpose
 * Server-side freeplay seat policy and runtime car-spawn requests.
 * Kept out of server.h so the policy does not fan out to every server TU.
 * Does NOT spawn or replicate vehicles itself; vehicle-networking owns that.
 */
#pragma once

#include <cstdint>
#include <string>

namespace MimitaNet {

// Vehicle Arena and Vehicle Freeplay share the arena car rules.
bool isVehicleArenaMode(const std::string& modeId);

// Freeplay fallback: queue one driverless/teamless arena car for the player.
// Drained by serverTickVehicles, which owns npcWorld and nextEntityId.
void serverRequestPlayerCarSpawn(uint32_t playerId);

// Seat policy per life: the first Active spawn auto-seats once. An exit or a
// va_car_spawn marks it consumed so F owns entry until the next life.
void serverResetSeatPolicyForPlayer(uint32_t playerId);
void serverConsumeSeatPolicyForPlayer(uint32_t playerId);
bool serverSeatPolicyConsumed(uint32_t playerId);

} // namespace MimitaNet
