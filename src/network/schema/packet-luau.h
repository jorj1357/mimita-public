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
// kind 5: authoritative Luau-owned map vote state (R-TDM-LUAU-LIFECYCLE-01)
constexpr uint8_t LUAU_SNAPSHOT_KIND_MAP_VOTE = 5;
// kind 6: presentation-only replicated tool visuals (AimTools owner)
constexpr uint8_t LUAU_SNAPSHOT_KIND_TOOL_VISUALS = 6;
// kind 7: server-authorized revisioned Luau session state (issue-61d8a9f0c427)
constexpr uint8_t LUAU_SNAPSHOT_KIND_SESSION_STATE = 7;
// kind 8: validated editable Luau weapon definitions (R-TDM-LUAU-WEAPON-01)
constexpr uint8_t LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS = 8;

// Client -> server bounded request kinds for PACKET_LUAU_CLIENT_REQUEST.
constexpr uint8_t LUAU_CLIENT_REQUEST_VOTE_MAP = 1;

// Client -> server generic session request chunks. Payload JSON is bounded to
// 2 KiB and reassembled by the server; the server derives player identity from
// the authenticated connection, never from the payload.
constexpr uint32_t LUAU_SESSION_ACTION_BYTES = 64;
constexpr uint32_t LUAU_SESSION_CHUNK_BYTES = 1024;
constexpr uint32_t LUAU_SESSION_MAX_PAYLOAD_BYTES = 2048;
constexpr uint32_t LUAU_SESSION_MAX_RESULT_BYTES = 960;

struct LuauSessionRequestPacket
{
    PacketHeader header;
    uint32_t requestId = 0;
    uint32_t totalBytes = 0;
    uint32_t offset = 0;
    uint16_t chunkBytes = 0;
    uint16_t reserved = 0;
    char action[LUAU_SESSION_ACTION_BYTES] = {};
    uint8_t data[LUAU_SESSION_CHUNK_BYTES] = {};
};

static_assert(sizeof(LuauSessionRequestPacket) <= MAX_GAME_DATAGRAM_BYTES,
              "LuauSessionRequestPacket exceeds the game datagram budget");

struct LuauSessionResultPacket
{
    PacketHeader header;
    uint32_t eventId = 0;
    uint32_t eventSessionId = 0;
    uint32_t requestId = 0;
    uint64_t revision = 0;
    uint8_t accepted = 0;
    char reason[96] = {};
    uint16_t resultBytes = 0;
    char resultJson[LUAU_SESSION_MAX_RESULT_BYTES] = {};
};

static_assert(sizeof(LuauSessionResultPacket) <= MAX_GAME_DATAGRAM_BYTES,
              "LuauSessionResultPacket exceeds the game datagram budget");

struct LuauClientRequestPacket
{
    PacketHeader header;
    uint32_t requestId = 0;
    uint8_t requestKind = 0;
    uint8_t reserved[3] = {};
    char mapId[MAX_MAP_ID_BYTES] = {};
};

static_assert(sizeof(LuauClientRequestPacket) <= MAX_GAME_DATAGRAM_BYTES,
              "LuauClientRequestPacket exceeds the game datagram budget");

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
