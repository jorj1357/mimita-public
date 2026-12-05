// 2026-10-06
// MiMITA-owned boundary around Recast/Detour. The external types stay out of
// gameplay and movement code; this backend only answers navigation queries.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

struct World;

struct NavigationAgentProfile
{
    float radius = 0.45f;
    float height = 1.8f;
    float stepHeight = 0.25f;
    float maxSlopeDegrees = 53.0f;
};

struct RecastNavigationResult
{
    bool available = false;
    bool success = false;
    // A Detour corridor that stops at a disconnected tile boundary is a
    // partial result, not a route. It must never be adopted as authoritative.
    bool partial = false;
    bool reachedDestination = false;
    std::uint64_t navmeshVersion = 0;
    std::string failure;
    std::vector<glm::vec3> points;
    float pathLength = 0.0f;
    float straightLineDistance = 0.0f;
    int polygonCount = 0;
    double queryMilliseconds = 0.0;
    double buildMilliseconds = 0.0;

    // Build diagnostics. MiMITA is Z-up while Recast expects Y-up; the adapter
    // converts geometry into Recast space. These values prove the walkable
    // surface actually exists after conversion instead of trusting the bake.
    std::string coordinateSystem;
    int sourceTriangleCount = 0;
    int walkableTriangleCount = 0;
    int recastGridWidth = 0;
    int recastGridHeight = 0;
    int walkableHeightCells = 0;
    int walkableClimbCells = 0;
    int walkableRadiusCells = 0;
    int heightfieldSpanCount = 0;
    int heightfieldWalkableSpanCount = 0;
    int afterLowHangingWalkableSpanCount = 0;
    int afterLedgeWalkableSpanCount = 0;
    int afterLowHeightWalkableSpanCount = 0;
    int postFilterSpanCount = 0;
    int postFilterWalkableSpanCount = 0;
    int compactSpanCount = 0;
    int compactWalkableSpanCount = 0;
    int compactWalkableAfterErode = 0;
    int compactWalkableAfterRegions = 0;
    int compactConnectedWalkableSpanCount = 0;
    int compactIsolatedWalkableSpanCount = 0;
    int compactMaxDistance = 0;
    int compactRegionCount = 0;
    int compactAssignedRegionSpanCount = 0;
    int contourCount = 0;
    int contourVertexCount = 0;
    int navMeshPolyCount = 0;
    int navMeshVertCount = 0;
    // Tiled-bake connectivity. A mesh with more than one component on a static
    // map cannot answer a whole-map route; the bake records it explicitly.
    int tileCount = 0;
    int linkedTileCount = 0;
    int connectedComponents = 0;
    int detailVertCount = 0;
    int detailTriCount = 0;
    int detourDataSize = 0;
    glm::vec3 recastBoundsMin{0.0f};
    glm::vec3 recastBoundsMax{0.0f};

    // Query diagnostics. These distinguish the first failing stage instead of
    // collapsing every failure into "path_not_found".
    bool startPolyFound = false;
    bool destPolyFound = false;
    std::uint64_t startPolyRef = 0;
    std::uint64_t destPolyRef = 0;
    glm::vec3 nearestStart{0.0f};
    glm::vec3 nearestDest{0.0f};
    // How far the requested point was projected onto the navmesh. A large
    // value means the goal was off the surface; the contract forbids hiding
    // that, so it is always reported.
    float startProjectionDistance = 0.0f;
    float destProjectionDistance = 0.0f;
};

class RecastNavMeshCandidate
{
public:
    RecastNavMeshCandidate();
    ~RecastNavMeshCandidate();
    RecastNavMeshCandidate(RecastNavMeshCandidate&&) noexcept;
    RecastNavMeshCandidate& operator=(RecastNavMeshCandidate&&) noexcept;
    RecastNavMeshCandidate(const RecastNavMeshCandidate&) = delete;
    RecastNavMeshCandidate& operator=(const RecastNavMeshCandidate&) = delete;

    static RecastNavMeshCandidate build(const World& world,
                                        const NavigationAgentProfile& profile);
    bool valid() const;
    const RecastNavigationResult& diagnostics() const;
    std::uint64_t contentHash() const;
    std::size_t triangleCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> mImpl;
    friend class RecastNavigationBackend;
};

std::uint64_t navMeshContentHash(const World& world,
                                 const NavigationAgentProfile& profile);

class RecastNavigationBackend
{
public:
    static RecastNavigationBackend& instance();

    // Build/load the current world representation before gameplay begins.
    // This keeps the first expensive Recast bake out of a fixed simulation
    // tick. During the compare phase no route is authoritative.
    RecastNavigationResult prepare(const World& world,
                                   const NavigationAgentProfile& profile);

    RecastNavigationResult query(const World& world,
                                 const glm::vec3& start,
                                 const glm::vec3& destination,
                                 const NavigationAgentProfile& profile);

    bool adopt(const World& world, RecastNavMeshCandidate&& candidate,
               RecastNavMeshCandidate* retired = nullptr);

    void invalidate();

    // Mark only the navmesh tiles overlapping these world-space bounds for an
    // incremental rebuild on the next prepare/query. Used by authored block
    // edits so a small block does not trigger a whole-map Recast bake.
    void markDirtyTiles(const glm::vec3& boundsMin, const glm::vec3& boundsMax);

    // Current published navmesh version (0 when nothing is built). Used by the
    // navigator to invalidate cached corridors when the navigation data changes.
    std::uint64_t navmeshVersion() const;

private:
    RecastNavigationBackend() = default;
    RecastNavigationBackend(const RecastNavigationBackend&) = delete;
    RecastNavigationBackend& operator=(const RecastNavigationBackend&) = delete;

    struct State;
    State* mState = nullptr;
};
