// 2026-11-29
// Bounded chunks for an atomic, world-scoped RPG profile revision.
#pragma once

#include "network/schema/packet-common.h"
#include "network/schema/packet-header.h"

namespace MimitaNet {

#pragma pack(push, 1)

constexpr uint16_t RPG_PROFILE_CHUNK_BYTES = 1080;
constexpr uint32_t RPG_PROFILE_MAX_SNAPSHOT_BYTES = 256 * 1024;
constexpr uint16_t RPG_PROFILE_MAX_CHUNKS =
    (RPG_PROFILE_MAX_SNAPSHOT_BYTES + RPG_PROFILE_CHUNK_BYTES - 1) /
    RPG_PROFILE_CHUNK_BYTES;

enum RpgProfilePacketKind : uint8_t {
    RPG_PROFILE_UPLOAD = 1,
    RPG_PROFILE_BROADCAST = 2,
    RPG_PROFILE_REQUEST = 3
};

struct RpgProfileChunkPacket {
    PacketHeader header;
    // Reliable event IDs are transport-level and are rewritten per recipient.
    uint32_t eventId = 0;
    uint32_t eventSessionId = 0;
    uint32_t ownerPlayerId = 0;
    uint64_t profileRevision = 0;
    uint32_t totalBytes = 0;
    uint16_t chunkIndex = 0;
    uint16_t chunkCount = 0;
    uint16_t payloadBytes = 0;
    uint8_t kind = RPG_PROFILE_UPLOAD;
    uint8_t reserved = 0;
    uint8_t payload[RPG_PROFILE_CHUNK_BYTES] = {};
};

static_assert(sizeof(RpgProfileChunkPacket) <= MAX_GAME_DATAGRAM_BYTES,
              "RPG profile chunk exceeds safe game datagram");

#pragma pack(pop)
} // namespace MimitaNet
