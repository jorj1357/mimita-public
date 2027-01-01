// 2027-01-01
// Mode-5 Luau full-rig pose replication beyond six limbs (R-ENTITY-POSE-08).
// The existing RagdollStatePacket six-slot limb layout is reused as wire
// chunks selected by PacketHeader::reserved; six-part rigs remain byte-for-byte
// identical to the original single-chunk stream. This module owns client-side
// chunk assembly and two-sample server-tick interpolation for local channels.
#pragma once

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

constexpr int kMaxLuauRigParts = 16;
constexpr int kLuauRigPartsPerChunk = 6;

struct LuauRigLimbPose
{
    glm::vec3 translation{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

struct LuauRigPose
{
    bool active = false;
    std::uint32_t sourceTick = 0;
    std::uint32_t serverTick = 0;
    std::uint32_t ownershipRevision = 0;
    std::uint32_t ownedMask = 0;
    std::uint8_t count = 0;
    LuauRigLimbPose limbs[kMaxLuauRigParts];
};

namespace LuauRigReplication {

// Client receive: merge one mode-5 wire chunk. chunkIndex is
// PacketHeader::reserved; totalCount is RagdollStatePacket::count. Returns
// true when this chunk completed a publishable pose (which is buffered for
// server-tick sampling). Chunk 0 of a <=6-part rig completes immediately.
bool acceptChunk(std::uint32_t actorId, std::uint8_t chunkIndex,
                 std::uint8_t totalCount, std::uint32_t sourceTick,
                 std::uint32_t serverTick, std::uint32_t ownershipRevision,
                 std::uint32_t ownedMask, const LuauRigLimbPose* limbs,
                 int limbCount);

// Sample the two-sample buffer on the shared server-tick render clock. Matches
// RagdollReplicationState::sampleAtServerTick (hold at ends, lerp/slerp inside).
bool sample(std::uint32_t actorId, double serverTick, LuauRigPose& out);

void clear(std::uint32_t actorId);
void reset();

} // namespace LuauRigReplication
