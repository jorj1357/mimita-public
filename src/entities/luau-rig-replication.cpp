// 2027-01-01
// Mode-5 Luau full-rig pose chunk assembly and server-tick interpolation.
#include "entities/luau-rig-replication.h"

#include <algorithm>
#include <unordered_map>

namespace LuauRigReplication {
namespace {

struct PendingPose
{
    bool valid = false;
    std::uint8_t total = 0;
    std::uint8_t chunksNeeded = 0;
    std::uint8_t chunksReceived = 0;
    std::uint32_t sourceTick = 0;
    std::uint32_t serverTick = 0;
    std::uint32_t ownershipRevision = 0;
    std::uint32_t ownedMask = 0;
    LuauRigPose assembled;
};

struct PoseBuffer
{
    bool hasData = false;
    bool active = false;
    LuauRigPose prev;
    LuauRigPose target;
    std::uint32_t prevServerTick = 0;
    std::uint32_t targetServerTick = 0;
};

std::unordered_map<std::uint32_t, PendingPose> gPending;
std::unordered_map<std::uint32_t, PoseBuffer> gBuffers;

void pushPose(PoseBuffer& buffer, const LuauRigPose& pose,
              std::uint32_t serverTick)
{
    if (!buffer.hasData)
    {
        buffer.prev = pose;
        buffer.target = pose;
        buffer.prevServerTick = serverTick;
        buffer.targetServerTick = serverTick;
        buffer.hasData = true;
        buffer.active = pose.active;
        return;
    }
    buffer.prev = buffer.target;
    buffer.prevServerTick = buffer.targetServerTick;
    buffer.target = pose;
    buffer.targetServerTick = serverTick;
    buffer.active = pose.active;
}

LuauRigLimbPose blendLimb(const LuauRigLimbPose& a, const LuauRigLimbPose& b,
                          float t)
{
    LuauRigLimbPose out;
    out.translation = glm::mix(a.translation, b.translation, t);
    out.orientation = glm::normalize(glm::slerp(a.orientation, b.orientation, t));
    out.scale = glm::mix(a.scale, b.scale, t);
    return out;
}

} // namespace

bool acceptChunk(std::uint32_t actorId, std::uint8_t chunkIndex,
                 std::uint8_t totalCount, std::uint32_t sourceTick,
                 std::uint32_t serverTick, std::uint32_t ownershipRevision,
                 std::uint32_t ownedMask, const LuauRigLimbPose* limbs,
                 int limbCount)
{
    if (actorId == 0 || totalCount == 0 || totalCount > kMaxLuauRigParts)
        return false;
    const int chunksNeeded = (static_cast<int>(totalCount) +
                              kLuauRigPartsPerChunk - 1) /
                             kLuauRigPartsPerChunk;
    if (chunkIndex >= chunksNeeded || !limbs || limbCount <= 0)
        return false;

    PendingPose& pending = gPending[actorId];
    if (!pending.valid || pending.sourceTick != sourceTick ||
        pending.ownershipRevision != ownershipRevision ||
        pending.total != totalCount)
    {
        pending = PendingPose{};
        pending.valid = true;
        pending.total = totalCount;
        pending.chunksNeeded = static_cast<std::uint8_t>(chunksNeeded);
        pending.sourceTick = sourceTick;
        pending.ownershipRevision = ownershipRevision;
        pending.assembled = LuauRigPose{};
        pending.assembled.active = true;
        pending.assembled.sourceTick = sourceTick;
        pending.assembled.ownershipRevision = ownershipRevision;
        pending.assembled.count = totalCount;
    }
    pending.serverTick = serverTick;
    pending.ownedMask = ownedMask;
    pending.assembled.serverTick = serverTick;
    pending.assembled.ownedMask = ownedMask;

    const int base = static_cast<int>(chunkIndex) * kLuauRigPartsPerChunk;
    const int available = std::min(kLuauRigPartsPerChunk,
                                   limbCount);
    const std::uint8_t bit = static_cast<std::uint8_t>(1u << chunkIndex);
    for (int i = 0; i < available; ++i)
    {
        const int slot = base + i;
        if (slot >= static_cast<int>(totalCount))
            break;
        pending.assembled.limbs[slot] = limbs[i];
    }
    pending.chunksReceived =
        static_cast<std::uint8_t>(pending.chunksReceived | bit);
    if (pending.chunksReceived !=
        static_cast<std::uint8_t>((1u << pending.chunksNeeded) - 1u))
        return false;

    PoseBuffer& buffer = gBuffers[actorId];
    pushPose(buffer, pending.assembled, serverTick);
    pending = PendingPose{};
    return true;
}

bool sample(std::uint32_t actorId, double serverTick, LuauRigPose& out)
{
    const auto it = gBuffers.find(actorId);
    if (it == gBuffers.end() || !it->second.hasData || !it->second.active)
        return false;
    const PoseBuffer& buffer = it->second;
    if (buffer.prevServerTick == buffer.targetServerTick ||
        buffer.targetServerTick <= buffer.prevServerTick ||
        serverTick >= static_cast<double>(buffer.targetServerTick))
    {
        out = buffer.target;
        out.active = true;
        return true;
    }
    if (serverTick <= static_cast<double>(buffer.prevServerTick))
    {
        out = buffer.prev;
        out.active = true;
        return true;
    }
    const float alpha = static_cast<float>(
        (serverTick - static_cast<double>(buffer.prevServerTick)) /
        static_cast<double>(buffer.targetServerTick - buffer.prevServerTick));
    out = buffer.target;
    out.active = true;
    out.serverTick = static_cast<std::uint32_t>(serverTick);
    const int count = std::min<int>(buffer.target.count, kMaxLuauRigParts);
    out.count = static_cast<std::uint8_t>(count);
    for (int i = 0; i < count; ++i)
        out.limbs[i] = blendLimb(buffer.prev.limbs[i], buffer.target.limbs[i],
                                 alpha);
    return true;
}

void clear(std::uint32_t actorId)
{
    gPending.erase(actorId);
    gBuffers.erase(actorId);
}

void reset()
{
    gPending.clear();
    gBuffers.clear();
}

} // namespace LuauRigReplication
