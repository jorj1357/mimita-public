// 2026-12-26
// Collision owner attribution kind used by actor final-pose contacts and mesh caches.
#pragma once

#include <cstdint>

// Compact per-triangle collision provenance. CollisionMeshCache keeps one
// interned owner record per source object and a parallel uint32 index per
// triangle so hot queries never allocate or copy strings.
enum class CollisionOwnerKind : uint32_t
{
    Unknown = 0,
    GlbObject = 1,
    GlbClone = 2,
    AuthoredBlock = 3,
    ChunkPart = 4,
    CollisionOnly = 5,
    Streamed = 6,
    Other = 7
};

inline const char* collisionOwnerKindName(CollisionOwnerKind kind)
{
    switch (kind)
    {
    case CollisionOwnerKind::GlbObject: return "glb_object";
    case CollisionOwnerKind::GlbClone: return "glb_clone";
    case CollisionOwnerKind::AuthoredBlock: return "authored_block";
    case CollisionOwnerKind::ChunkPart: return "chunk_part";
    case CollisionOwnerKind::CollisionOnly: return "collision_only";
    case CollisionOwnerKind::Streamed: return "streamed";
    case CollisionOwnerKind::Other: return "other";
    case CollisionOwnerKind::Unknown:
    default: return "unknown";
    }
}
