// 2026-12-03
/* purpose
* Compiled disaster primitive runtime: validate a disaster package, spawn and
* tick its physical bodies, contact damage, NPCs, fog, and cleanup.
*
* Owned by the survive-disaster-primitives lane. The core mode loop calls only
* these hooks: validate at selection, begin at GO, tick once per fixed tick
* while ACTIVE, end before RESULTS/intermission.
*
* Does NOT own the mode loop, roster, selection, points, result, or arena.
* Does NOT create a second physics world or a client-authoritative hit.
* Does NOT change the physical entity solver; it only calls its public API.
*/
#pragma once

#include <cstdint>
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "gamemode/disaster-package.h"
#include "network/server.h"

class NpcSystem;

namespace MimitaNet {
struct ServerGamemodeState;
}

namespace MimitaGamemode {

// Everything the primitive runtime needs from the authoritative server tick.
// Passed explicitly instead of reading a second copy of the match state. The
// window pointers are valid only for the duration of the hook call.
struct DisasterPrimitiveContext
{
    std::unordered_map<uint32_t, MimitaNet::ServerPlayer>* players = nullptr;
    std::unordered_map<uint32_t, MimitaNet::ServerNpc>* npcs = nullptr;
    const MimitaNet::HeadlessWorld* world = nullptr;
    NpcSystem* npcSystem = nullptr;
    std::unordered_set<uint32_t>* npcIdsAlive = nullptr;
    SOCKET sock = INVALID_SOCKET;
    uint64_t* packetsOut = nullptr;
    uint32_t tick = 0;
};

struct DisasterRuntimeBody
{
    uint32_t entityId = 0;
    uint32_t primitiveIndex = 0;
    uint32_t spawnTick = 0;
    uint32_t expireTick = 0;
};

struct DisasterRuntimeNpc
{
    uint32_t npcId = 0;
    uint32_t primitiveIndex = 0;
};

struct DisasterContactEpisode
{
    uint32_t bodyEntityId = 0;
    uint32_t actorId = 0;
    uint8_t actorKind = 0; // MimitaNet::ENTITY_PLAYER / ENTITY_NPC
    uint32_t startTick = 0;
    uint32_t nextDamageTick = 0;
    uint32_t lastSeenTick = 0;
};

// One resident primitive state. Stored on ServerGamemodeState so the whole
// match keeps one authoritative copy across ticks.
struct DisasterPrimitiveState
{
    bool initialized = false;
    bool active = false;
    std::string disasterId;
    std::string catalog;
    uint32_t startTick = 0;
    uint32_t endTick = 0;
    uint64_t rng = 0;

    // Copy of the validated package for this round. A catalog reload can never
    // swap content under an active round.
    DisasterPackage package;

    std::vector<uint32_t> nextSpawnTick;   // index-aligned with primitives
    std::vector<int> spawnedCount;         // index-aligned with primitives

    std::vector<DisasterRuntimeBody> bodies;
    std::vector<DisasterRuntimeNpc> npcs;
    std::vector<DisasterContactEpisode> contacts;

    bool fogApplied = false;
    bool fogSent = false;
    uint32_t fogStartTick = 0;
    uint32_t lastEnvironmentTick = 0;
    DisasterEnvironment appliedFog;

    uint32_t bodiesCreated = 0;
    uint32_t bodiesRemoved = 0;
    uint32_t npcsCreated = 0;
    uint32_t npcsRemoved = 0;
    uint32_t orphans = 0;
    uint32_t contactBegins = 0;
    uint32_t contactDamageEvents = 0;
};

struct DisasterPrimitiveReport
{
    bool active = false;
    std::string disasterId;
    size_t bodies = 0;
    size_t npcs = 0;
    size_t contacts = 0;
    uint32_t bodiesCreated = 0;
    uint32_t bodiesRemoved = 0;
    uint32_t npcsCreated = 0;
    uint32_t npcsRemoved = 0;
    uint32_t orphans = 0;
    bool fogApplied = false;
};

// Resolves the disaster id to a validated package. Returns nullptr for a legacy
// inline disaster (no primitives) so the no-op path stays valid.
const DisasterPackage* disasterPrimitivesPackage(const std::string& disasterId);

// True when the selected disaster is either a validated primitive package or a
// legacy inline disaster with no primitive requirements.
bool disasterPrimitivesValidate(const DisasterDefinition& disaster,
                                std::string& error);

void disasterPrimitivesBegin(MimitaNet::ServerGamemodeState& state, uint32_t tick);

void disasterPrimitivesTick(MimitaNet::ServerGamemodeState& state,
                            const DisasterPrimitiveContext& context);

void disasterPrimitivesEnd(MimitaNet::ServerGamemodeState& state,
                           const DisasterPrimitiveContext& context);

DisasterPrimitiveReport disasterPrimitivesReport(
    const MimitaNet::ServerGamemodeState& state);

// Pure validation/scheduling self-test (no world, no network).
bool disasterPrimitivesSelfTest(std::string& report);

} // namespace MimitaGamemode
