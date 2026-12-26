#pragma once

#include "physics/collision-primitives.h"
#include <cstdint>
#include <string>
#include <vector>


struct StaticUnionStats
{
    uint32_t inputTriangles = 0;
    uint32_t outputTriangles = 0;
    uint32_t planeGroups = 0;
    uint32_t solidGroups = 0;
    uint32_t candidatePairs = 0;
    uint32_t removedTriangles = 0;
    uint32_t unionSolids = 0;
    uint32_t unionInputTriangles = 0;
    uint32_t unionOutputTriangles = 0;
    uint32_t unionRawTriangles = 0;
    double unionMs = 0.0;
    bool unionFallback = false;
    std::string unionFallbackReason;
    double elapsedMs = 0.0;
    bool fallback = false;
    std::string fallbackReason;
};

// Optional ownerIndices is parallel to triangles (CollisionMeshCache::
// triangleOwner). When supplied, solids are unioned per owner so every output
// triangle keeps one exact owner provenance. Removed-solid sentinels are never
// unioned back into collidable output.
bool unionStaticSolidGroups(
    std::vector<CollisionTriangle>& triangles,
    std::vector<uint32_t>& solidIds,
    uint32_t maxOutputTriangles,
    StaticUnionStats* outStats = nullptr,
    uint32_t maxSolids = 0,
    std::vector<uint32_t>* ownerIndices = nullptr);

bool removeFullyCoveredStaticTriangles(
    std::vector<CollisionTriangle>& triangles,
    std::vector<uint32_t>& solidIds,
    StaticUnionStats* outStats = nullptr,
    std::vector<uint32_t>* ownerIndices = nullptr);

bool isClosedSolidTriangleRange(
    const std::vector<CollisionTriangle>& triangles,
    size_t first,
    size_t last);

bool staticFaceRemovalSelfTest(std::string& report);
bool staticSolidUnionSelfTest(std::string& report);
bool smoothSeamSelfTest(std::string& report);
