// 2026-12-27
// Static world collision cache and broadphase state owned by World.
// Kept separate from world.h so collision mesh/tree types are included only by
// collision, navigation, map, and server-world consumers.
#pragma once

#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "world/world.h"
#include "physics/collision-primitives.h"
#include "physics/collision-mesh-types.h"
#include "physics/movement/collision-aabb-tree.h"

// Second-level uniform sub-grid built inside each collision chunk so broadphase
// queries only touch sub-cells overlapping their AABB (dense Blender objects that
// pack thousands of triangles into one 6-unit chunk no longer cost thousands of
// triangle tests per query).
struct CollisionSubGrid {
    float subSize = 0.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, IVec3Hash> cells;
};

struct WorldCollisionState {
    CollisionMeshCache collisionMesh;
    float collisionChunkSize = 6.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, IVec3Hash> collisionChunks;
    std::vector<int> collisionLargeTriangles;
    std::unordered_map<glm::ivec3, CollisionSubGrid, IVec3Hash> collisionSubGrids;

    // Coarse grid for triangles that span too many normal chunks to be indexed in
    // collisionChunks. Keeps large ground/floor triangles location-filtered so a
    // broadphase query only tests the ones near it instead of re-scanning every
    // large triangle every query.
    std::unordered_map<glm::ivec3, std::vector<int>, IVec3Hash> collisionLargeChunks;

    // Persistent static broadphase: one AABB tree over every collision triangle
    // (including very large ones). Built by buildCollisionChunks and queried as
    // the primary path of appendChunkTrianglesForAABB. The chunk/sub-grid
    // structures remain a fallback for worlds whose tree is not ready.
    AabbTree collisionTree;
    AabbTree streamedCollisionTree;
};
