// 2026-12-27
// Render and authored-map presentation state owned by World.
// Kept separate from world.h so render mesh and authored metadata types are
// included only by render/map/editor consumers.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "map/map_common.h"
#include "map/map-mesh-types.h"

struct WorldRenderState {
    Mesh mesh;
    Mesh skyMesh;
    // Asset path of the loaded GLB, used as collision owner provenance source.
    std::string mapAssetPath;
    std::uint64_t renderRevision = 0;

    // Derived authored-map geometry appended after the GLB base. The counts
    // capture the base so an editor rebuild removes only its own tail.
    bool authoredGeometryApplied = false;
    std::vector<MapGLBObject> authoredObjects;
    // Keyed by stable GLB object id; persists across hot generation swaps.
    std::unordered_map<std::string, AuthoredGLBBase> authoredGLBBases;
    std::size_t authoredBaseVertexCount = 0;
    std::size_t authoredBaseBatchCount = 0;
};
