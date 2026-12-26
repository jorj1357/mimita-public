// 2026-12-26
// Collision mesh cache and per-triangle owner attribution types.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "physics/collision-primitives.h"
#include "physics/collision-owner-kind.h"

struct CollisionTriangleOwner
{
    CollisionOwnerKind kind = CollisionOwnerKind::Unknown;
    uint32_t solidId = 0;
    int32_t nodeIndex = -1;
    bool visible = true;
    bool collision = true;
    std::string stableId;
    std::string name;
    std::string source;
};

// Allocation-free view returned by CollisionMeshCache::ownerInfoForTriangle.
// The char pointers reference interned owner strings; they stay valid until
// the owner table is cleared or reallocated.
struct CollisionTriangleOwnerInfo
{
    CollisionOwnerKind kind = CollisionOwnerKind::Unknown;
    uint32_t solidId = 0;
    int32_t nodeIndex = -1;
    bool visible = true;
    bool collision = true;
    bool attributed = false;
    const char* stableId = "";
    const char* name = "";
    const char* source = "";
};

struct CollisionMeshCache
{
    std::vector<CollisionTriangle> triangles;
    // Optional parallel source-solid identity. A nonzero value groups triangles
    // that came from one authored solid so static hidden-face removal can avoid
    // comparing faces belonging to the same object. Zero means unknown.
    std::vector<uint32_t> solidIds;
    // Interned collision owner table. Index 0 is the reserved unknown owner.
    // triangleOwner is parallel to triangles and stores an index into ownerTable.
    std::vector<CollisionTriangleOwner> ownerTable;
    std::vector<uint32_t> triangleOwner;
    // Cached bounds per nonzero/union solid identity. Rebuilt with the chunks.
    std::unordered_map<uint32_t, AABB> solidBounds;
    // True when the solid's triangles enclose the solid volume (outward
    // normals). Enclosing room shells are inward-wound and must not classify
    // their playable interior as solid.
    std::unordered_map<uint32_t, bool> solidInteriorSolid;
    // Parallel visibility for map nodes replaced by a destructible entity.
    // Empty or size-mismatched means every triangle is visible.
    std::vector<uint8_t> hidden;
    // Cached per-triangle AABB, parallel to `triangles`. Built once when the
    // world collision mesh/chunks are built so the actor narrowphase never
    // recomputes a world triangle's bounds inside a per-pair loop.
    std::vector<AABB> triangleAABBs;
    std::vector<CollisionTriangleOBB> triangleOBBs;
    // Static smooth-seam topology. Three edge/vertex slots per triangle; -1
    // means no manifold neighbour in that slot.
    std::vector<int> smoothEdgeIndex;
    std::vector<int> smoothVertexIndex;
    std::vector<CollisionSmoothEdge> smoothEdges;
    std::vector<CollisionSmoothVertex> smoothVertices;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};

    // Counts of the streamed-chunk tail appended after the base/authored map.
    // Base rebuilds clear the mesh, which resets these to zero.
    size_t streamedTailTriangles = 0;
    size_t streamedTailSolidIds = 0;
    uint32_t streamedChunkCount = 0;
    uint64_t streamedRevision = 0;

    uint32_t internOwner(const CollisionTriangleOwner& owner)
    {
        if (ownerTable.empty())
            ownerTable.emplace_back();
        if (owner.kind == CollisionOwnerKind::Unknown && owner.solidId == 0 &&
            owner.nodeIndex < 0 && owner.stableId.empty() &&
            owner.name.empty() && owner.source.empty())
            return 0;
        for (uint32_t i = 1; i < ownerTable.size(); ++i)
        {
            const CollisionTriangleOwner& existing = ownerTable[i];
            if (existing.kind == owner.kind &&
                existing.solidId == owner.solidId &&
                existing.nodeIndex == owner.nodeIndex &&
                existing.visible == owner.visible &&
                existing.collision == owner.collision &&
                existing.stableId == owner.stableId &&
                existing.name == owner.name &&
                existing.source == owner.source)
                return i;
        }
        ownerTable.push_back(owner);
        return static_cast<uint32_t>(ownerTable.size() - 1);
    }
    const CollisionTriangleOwner* ownerForTriangle(size_t index) const
    {
        // A prefix is still valid when an older append path grew triangles
        // without extending triangleOwner; tail triangles stay unknown.
        if (ownerTable.empty() || triangleOwner.size() > triangles.size() ||
            index >= triangleOwner.size())
            return nullptr;
        const uint32_t ownerIndex = triangleOwner[index];
        if (ownerIndex == 0 || ownerIndex >= ownerTable.size())
            return nullptr;
        return &ownerTable[ownerIndex];
    }
    CollisionTriangleOwnerInfo ownerInfoForTriangle(size_t index) const
    {
        CollisionTriangleOwnerInfo info;
        if (index < solidIds.size() && index < triangles.size())
            info.solidId = solidIds[index];
        const CollisionTriangleOwner* owner = ownerForTriangle(index);
        if (!owner)
            return info;
        info.kind = owner->kind;
        if (owner->solidId != 0)
            info.solidId = owner->solidId;
        info.nodeIndex = owner->nodeIndex;
        info.visible = owner->visible;
        info.collision = owner->collision;
        info.attributed = owner->kind != CollisionOwnerKind::Unknown;
        info.stableId = owner->stableId.c_str();
        info.name = owner->name.c_str();
        info.source = owner->source.c_str();
        return info;
    }
    // Keep parallel metadata aligned after append/truncate/rebuild paths that
    // predate owner attribution. Missing entries become unknown (0).
    void normalizeOwnerMetadata(size_t triangleCount)
    {
        if (triangleOwner.size() > triangleCount)
            triangleOwner.resize(triangleCount);
        else if (triangleOwner.size() < triangleCount)
            triangleOwner.resize(triangleCount, 0);
        if (ownerTable.empty())
            ownerTable.emplace_back();
    }
    bool empty() const { return triangles.empty(); }
    bool isHidden(size_t index) const
    {
        return hidden.size() == triangles.size() && hidden[index] != 0;
    }
    void clear()
    {
        triangles.clear();
        solidIds.clear();
        ownerTable.clear();
        ownerTable.emplace_back();
        triangleOwner.clear();
        solidBounds.clear();
        solidInteriorSolid.clear();
        hidden.clear();
        triangleAABBs.clear();
        triangleOBBs.clear();
        smoothEdgeIndex.clear();
        smoothVertexIndex.clear();
        smoothEdges.clear();
        smoothVertices.clear();
        boundsMin = glm::vec3(0.0f);
        boundsMax = glm::vec3(0.0f);
        streamedTailTriangles = 0;
        streamedTailSolidIds = 0;
        streamedChunkCount = 0;
        streamedRevision = 0;
    }
};
