// 2026-12-10
/* purpose
 * Chunked reliable Luau snapshot fragments (server -> clients).
 * One packet type with a kind discriminator carries both snapshot owners:
 *   kind 1 = client-context project scripts (R-LUAU-REMOTE-01)
 *   kind 2 = script interaction targets for prompt replication
 *            (R-LUAU-PROMPT-01)
 * The payload is canonical JSON, chunked exactly like the map-config
 * snapshot because the datagram budget is 1200 B. Carries no authority:
 * clients validate and present; the server remains the owner of both the
 * scripts' server context and interaction activation.
 */
#pragma once

#include "network/schema/packet-common.h"
#include "network/schema/packet-header.h"

namespace MimitaNet {

#pragma pack(push, 1)

constexpr uint32_t LUAU_SNAPSHOT_CHUNK_BYTES = 1024;
constexpr uint32_t LUAU_SNAPSHOT_MAX_BYTES = 256 * 1024;
constexpr uint8_t LUAU_SNAPSHOT_KIND_CLIENT_PROJECT = 1;
constexpr uint8_t LUAU_SNAPSHOT_KIND_INTERACTIONS = 2;

struct LuauSnapshotPacket
{
    PacketHeader header;
    uint32_t eventId = 0;
    uint32_t eventSessionId = 0;
    uint8_t snapshotKind = 0;
    uint8_t reservedKind[3] = {};
    uint64_t revision = 0;
    uint64_t contentHash = 0;
    uint32_t totalBytes = 0;
    uint32_t offset = 0;
    uint16_t chunkBytes = 0;
    uint16_t reserved = 0;
    uint8_t data[LUAU_SNAPSHOT_CHUNK_BYTES] = {};
};

static_assert(sizeof(LuauSnapshotPacket) <= MAX_GAME_DATAGRAM_BYTES,
              "LuauSnapshotPacket exceeds the game datagram budget");

#pragma pack(pop)

} // namespace MimitaNet
