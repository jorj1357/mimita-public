// 2026-10-06
// Initial Recast/Detour integration proof. This is deliberately query-only:
// MiMITA still owns goals, movement intent, physics, collision, and traversal.
//
// Coordinate note: MiMITA is Z-up (gravity acts on .z, floors have normal
// (0,0,1)). Recast assumes Y-up and marks a triangle walkable when norm[1]
// exceeds cos(slope). Feeding raw Z-up geometry makes every floor look like a
// vertical wall, leaving no walkable surface and producing path_not_found. The
// adapter therefore converts Z-up -> Y-up on input with the handedness-
// preserving rotation (x,y,z) -> (x, z, -y) and converts query results back
// with (x,y,z) -> (x, -z, y). Recorded in RecastNavigationResult.
#include "physics/collision-primitives.h"
#include "npc/recast-navigation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "Recast.h"
#include "DetourCommon.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "world/world-render.h"
#include "perf/perf.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/navigation-policy-api.h"

namespace {

constexpr const char* kCoordinateSystem = "mimita_z_up_to_recast_y_up";

size_t baseCollisionTriangleCount(const World& world)
{
    const size_t total = world.collision().collisionMesh.triangles.size();
    const size_t tail = world.collision().collisionMesh.streamedTailTriangles;
    return tail > 0 && tail <= total ? total - tail : total;
}

void logFixedTickRebuildDeferred(const char* operation, bool hasMesh,
                                 bool contentSame, std::size_t dirtyTiles)
{
    static auto lastDiagnostic = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (lastDiagnostic != std::chrono::steady_clock::time_point{} &&
        now - lastDiagnostic < std::chrono::seconds(1))
        return;
    lastDiagnostic = now;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.navmesh.rebuild-deferred", "fixed-tick",
        "full navmesh rebuild deferred outside authoritative fixed tick", 0,
        nlohmann::json{{"operation", operation},
                       {"inside_fixed_tick", true},
                       {"has_published_mesh", hasMesh},
                       {"collision_content_same", contentSame},
                       {"dirty_tile_count", dirtyTiles}},
        __FILE__, __LINE__, __FUNCTION__);
}

glm::vec3 toRecast(const glm::vec3& v)
{
    return glm::vec3(v.x, v.z, -v.y);
}

glm::vec3 fromRecast(const glm::vec3& v)
{
    return glm::vec3(v.x, -v.z, v.y);
}

class SilentBuildContext final : public rcContext
{
public:
    SilentBuildContext() : rcContext(false) {}
};

struct BuildData
{
    rcHeightfield* heightfield = nullptr;
    rcCompactHeightfield* compact = nullptr;
    rcContourSet* contours = nullptr;
    rcPolyMesh* polyMesh = nullptr;
    rcPolyMeshDetail* detail = nullptr;
    int walkableTriangleCount = 0;

    ~BuildData()
    {
        if (detail) rcFreePolyMeshDetail(detail);
        if (polyMesh) rcFreePolyMesh(polyMesh);
        if (contours) rcFreeContourSet(contours);
        if (compact) rcFreeCompactHeightfield(compact);
        if (heightfield) rcFreeHeightField(heightfield);
    }
};

struct HeightfieldMetrics
{
    int spanCount = 0;
    int walkableSpanCount = 0;
};

HeightfieldMetrics measureHeightfield(const rcHeightfield& heightfield)
{
    HeightfieldMetrics metrics;
    const int cellCount = heightfield.width * heightfield.height;
    for (int i = 0; i < cellCount; ++i) {
        for (const rcSpan* span = heightfield.spans[i]; span; span = span->next) {
            ++metrics.spanCount;
            if (span->area != RC_NULL_AREA)
                ++metrics.walkableSpanCount;
        }
    }
    return metrics;
}

int countCompactWalkableSpans(const rcCompactHeightfield& compact)
{
    int count = 0;
    for (int i = 0; i < compact.spanCount; ++i) {
        if (compact.areas[i] != RC_NULL_AREA)
            ++count;
    }
    return count;
}

int countCompactAssignedRegions(const rcCompactHeightfield& compact,
                                int& regionCount)
{
    std::vector<unsigned char> seen(compact.maxRegions + 1, 0);
    int assignedSpanCount = 0;
    regionCount = 0;
    for (int i = 0; i < compact.spanCount; ++i) {
        const unsigned short region = compact.spans[i].reg;
        if (region == 0)
            continue;
        ++assignedSpanCount;
        if (region < seen.size() && !seen[region]) {
            seen[region] = 1;
            ++regionCount;
        }
    }
    return assignedSpanCount;
}

void measureCompactConnections(const rcCompactHeightfield& compact,
                               int& connectedWalkable,
                               int& isolatedWalkable)
{
    connectedWalkable = 0;
    isolatedWalkable = 0;
    for (int i = 0; i < compact.spanCount; ++i) {
        if (compact.areas[i] == RC_NULL_AREA)
            continue;
        bool hasConnection = false;
        for (int direction = 0; direction < 4; ++direction) {
            if (rcGetCon(compact.spans[i], direction) != RC_NOT_CONNECTED) {
                hasConnection = true;
                break;
            }
        }
        if (hasConnection)
            ++connectedWalkable;
        else
            ++isolatedWalkable;
    }
}

float horizontalLength(const glm::vec3& a, const glm::vec3& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) +
                     (a.y - b.y) * (a.y - b.y) +
                     (a.z - b.z) * (a.z - b.z));
}

// findNearestPoly with a bounded ascending search box. Tactical destinations
// are often a few units above the floor or slightly past the navmesh edge, and
// the default agent-sized box is too tight for them. The escalation is finite
// and the final projection distance is reported so a bad goal is visible
// rather than silently accepted.
dtPolyRef nearestPolyEscalated(dtNavMeshQuery* query, const dtQueryFilter* filter,
                               const float* point,
                               const NavigationAgentProfile& profile,
                               float* nearestOut, float* projectionDistance,
                               int* attemptsUsed)
{
    if (attemptsUsed)
        *attemptsUsed = 0;
    const float baseH = std::max(profile.radius * 4.0f, 1.5f);
    const float baseV = std::max(profile.height, 1.5f);
    const float attempts[3][3] = {
        {baseH, baseV, baseH},
        {baseH * 3.0f, baseV * 3.0f, baseH * 3.0f},
        {40.0f, 40.0f, 40.0f},
    };
    for (const auto& extents : attempts) {
        if (attemptsUsed)
            ++*attemptsUsed;
        float nearest[3]{};
        dtPolyRef ref = 0;
        const dtStatus status =
            query->findNearestPoly(point, extents, filter, &ref, nearest);
        if (dtStatusSucceed(status) && ref != 0) {
            if (nearestOut) {
                nearestOut[0] = nearest[0];
                nearestOut[1] = nearest[1];
                nearestOut[2] = nearest[2];
            }
            if (projectionDistance) {
                const float dx = nearest[0] - point[0];
                const float dy = nearest[1] - point[1];
                const float dz = nearest[2] - point[2];
                *projectionDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
            }
            return ref;
        }
    }
    return 0;
}

[[maybe_unused]] bool buildNavMesh(const World& world,
                                  const NavigationAgentProfile& profile,
                  dtNavMesh*& outMesh, RecastNavigationResult& diag,
                  std::string& error)
{
    if (world.collision().collisionMesh.triangles.empty()) {
        error = "collision_mesh_empty";
        return false;
    }

    float cellSize = 0.25f;
    float cellHeight = 0.20f;
    const float agentHeight = std::max(0.2f, profile.height);
    const float agentRadius = std::max(0.05f, profile.radius);
    const float stepHeight = std::max(0.01f, profile.stepHeight);

    glm::vec3 bmin = toRecast(world.collision().collisionMesh.boundsMin);
    glm::vec3 bmax = toRecast(world.collision().collisionMesh.boundsMax);
    // Recompute from converted vertices when the cached bounds are absent, so
    // the conversion is always applied exactly once to authoritative data.
    glm::vec3 vmin(1.0e30f), vmax(-1.0e30f);
    const size_t sourceTriangleCount = baseCollisionTriangleCount(world);
    for (size_t i = 0; i < sourceTriangleCount; ++i) {
        const CollisionTriangle& tri = world.collision().collisionMesh.triangles[i];
        for (const glm::vec3& raw : {tri.a, tri.b, tri.c}) {
            const glm::vec3 v = toRecast(raw);
            vmin = glm::min(vmin, v);
            vmax = glm::max(vmax, v);
        }
    }
    if (sourceTriangleCount > 0) {
        // Base geometry owns the navigation extent. Streamed collision may sit
        // far away and must not rescale or move the published navmesh grid.
        bmin = vmin;
        bmax = vmax;
    }
    if (!(bmin.x < bmax.x && bmin.y < bmax.y && bmin.z < bmax.z)) {
        error = "collision_bounds_invalid";
        return false;
    }

    // A single Recast grid is capped at 8192 cells per axis. Large MiMITA maps
    // exceed that at the 0.25 m default and previously failed the entire bake
    // (recast_grid_out_of_bounds), forcing every elite NPC back to the weak
    // local planner. Scale the cell size to the world instead so the bake stays
    // bounded and navigation remains available. The scale is logged so the
    // precision tradeoff is explicit rather than silent.
    const float maxAxisExtent = std::max(bmax.x - bmin.x, bmax.y - bmin.y);
    const float requiredCell = maxAxisExtent / 8192.0f;
    if (requiredCell > cellSize) {
        const float scale = std::ceil((requiredCell / cellSize) * 4.0f) / 4.0f;
        cellSize = 0.25f * scale;
        cellHeight = 0.20f * scale;
    }

    std::vector<float> verts;
    std::vector<int> tris;
    const auto& source = world.collision().collisionMesh.triangles;
    verts.reserve(sourceTriangleCount * 9);
    tris.reserve(sourceTriangleCount * 3);
    for (size_t sourceIndex = 0; sourceIndex < sourceTriangleCount;
         ++sourceIndex) {
        const CollisionTriangle& tri = source[sourceIndex];
        const int base = static_cast<int>(verts.size() / 3);
        for (const glm::vec3& raw : {tri.a, tri.b, tri.c}) {
            const glm::vec3 v = toRecast(raw);
            verts.push_back(v.x);
            verts.push_back(v.y);
            verts.push_back(v.z);
        }
        tris.push_back(base);
        tris.push_back(base + 1);
        tris.push_back(base + 2);
    }

    rcConfig cfg{};
    cfg.cs = cellSize;
    cfg.ch = cellHeight;
    cfg.walkableSlopeAngle = std::clamp(profile.maxSlopeDegrees, 1.0f, 89.0f);
    cfg.walkableHeight = static_cast<int>(std::ceil(agentHeight / cellHeight));
    cfg.walkableClimb = static_cast<int>(std::floor(stepHeight / cellHeight));
    cfg.walkableRadius = static_cast<int>(std::ceil(agentRadius / cellSize));
    cfg.maxEdgeLen = static_cast<int>(12.0f / cellSize);
    cfg.maxSimplificationError = 1.3f;
    cfg.minRegionArea = 8;
    cfg.mergeRegionArea = 20;
    cfg.maxVertsPerPoly = 6;
    cfg.detailSampleDist = cellSize * 6.0f;
    cfg.detailSampleMaxError = cellHeight * 1.0f;
    rcVcopy(cfg.bmin, &bmin.x);
    rcVcopy(cfg.bmax, &bmax.x);
    rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);
    diag.sourceTriangleCount = static_cast<int>(sourceTriangleCount);
    diag.recastBoundsMin = bmin;
    diag.recastBoundsMax = bmax;
    diag.recastGridWidth = cfg.width;
    diag.recastGridHeight = cfg.height;
    diag.walkableHeightCells = cfg.walkableHeight;
    diag.walkableClimbCells = cfg.walkableClimb;
    diag.walkableRadiusCells = cfg.walkableRadius;
    if (cfg.width <= 0 || cfg.height <= 0 || cfg.width > 8192 || cfg.height > 8192) {
        error = "recast_grid_out_of_bounds";
        return false;
    }

    SilentBuildContext context;
    BuildData data;
    data.heightfield = rcAllocHeightfield();
    if (!data.heightfield || !rcCreateHeightfield(&context, *data.heightfield,
                                                   cfg.width, cfg.height,
                                                   cfg.bmin, cfg.bmax,
                                                   cfg.cs, cfg.ch)) {
        error = "heightfield_create_failed";
        return false;
    }

    std::vector<unsigned char> areas(sourceTriangleCount, 0);
    rcMarkWalkableTriangles(&context, cfg.walkableSlopeAngle,
                            verts.data(), static_cast<int>(verts.size() / 3),
                            tris.data(), static_cast<int>(sourceTriangleCount),
                            areas.data());
    for (unsigned char a : areas)
        if (a != 0) ++data.walkableTriangleCount;
    diag.walkableTriangleCount = data.walkableTriangleCount;
    if (!rcRasterizeTriangles(&context, verts.data(),
                              static_cast<int>(verts.size() / 3), tris.data(),
                              areas.data(), static_cast<int>(sourceTriangleCount),
                              *data.heightfield, cfg.walkableClimb)) {
        error = "rasterization_failed";
        return false;
    }
    const HeightfieldMetrics beforeFilters = measureHeightfield(*data.heightfield);
    diag.heightfieldSpanCount = beforeFilters.spanCount;
    diag.heightfieldWalkableSpanCount = beforeFilters.walkableSpanCount;
    rcFilterLowHangingWalkableObstacles(&context, cfg.walkableClimb,
                                        *data.heightfield);
    diag.afterLowHangingWalkableSpanCount =
        measureHeightfield(*data.heightfield).walkableSpanCount;
    rcFilterLedgeSpans(&context, cfg.walkableHeight, cfg.walkableClimb,
                       *data.heightfield);
    diag.afterLedgeWalkableSpanCount =
        measureHeightfield(*data.heightfield).walkableSpanCount;
    rcFilterWalkableLowHeightSpans(&context, cfg.walkableHeight,
                                   *data.heightfield);
    diag.afterLowHeightWalkableSpanCount =
        measureHeightfield(*data.heightfield).walkableSpanCount;
    const HeightfieldMetrics afterFilters = measureHeightfield(*data.heightfield);
    diag.postFilterSpanCount = afterFilters.spanCount;
    diag.postFilterWalkableSpanCount = afterFilters.walkableSpanCount;

    data.compact = rcAllocCompactHeightfield();
    if (!data.compact || !rcBuildCompactHeightfield(&context,
                                                     cfg.walkableHeight,
                                                     cfg.walkableClimb,
                                                     *data.heightfield,
                                                     *data.compact)) {
        error = "compact_build_failed";
        return false;
    }
    diag.compactSpanCount = data.compact->spanCount;
    diag.compactWalkableSpanCount = countCompactWalkableSpans(*data.compact);
    if (!rcErodeWalkableArea(&context, cfg.walkableRadius, *data.compact)) {
        error = "compact_erosion_failed";
        return false;
    }
    diag.compactWalkableAfterErode = countCompactWalkableSpans(*data.compact);
    if (!rcBuildDistanceField(&context, *data.compact)) {
        error = "distance_field_failed";
        return false;
    }
    if (!rcBuildRegions(&context, *data.compact, 0, cfg.minRegionArea,
                        cfg.mergeRegionArea)) {
        error = "region_build_failed";
        return false;
    }
    diag.compactWalkableAfterRegions = countCompactWalkableSpans(*data.compact);
    diag.compactMaxDistance = data.compact->maxDistance;
    measureCompactConnections(*data.compact,
                              diag.compactConnectedWalkableSpanCount,
                              diag.compactIsolatedWalkableSpanCount);
    diag.compactAssignedRegionSpanCount =
        countCompactAssignedRegions(*data.compact, diag.compactRegionCount);

    data.contours = rcAllocContourSet();
    if (!data.contours || !rcBuildContours(&context, *data.compact,
                                           cfg.maxSimplificationError,
                                           cfg.maxEdgeLen, *data.contours)) {
        error = "contour_build_failed";
        return false;
    }
    diag.contourCount = data.contours->nconts;
    for (int i = 0; i < data.contours->nconts; ++i)
        diag.contourVertexCount += data.contours->conts[i].nverts;
    data.polyMesh = rcAllocPolyMesh();
    if (!data.polyMesh || !rcBuildPolyMesh(&context, *data.contours,
                                           cfg.maxVertsPerPoly,
                                           *data.polyMesh)) {
        error = "polygon_mesh_failed";
        return false;
    }
    data.detail = rcAllocPolyMeshDetail();
    if (!data.detail || !rcBuildPolyMeshDetail(&context, *data.polyMesh,
                                               *data.compact,
                                               cfg.detailSampleDist,
                                               cfg.detailSampleMaxError,
                                               *data.detail)) {
        error = "detail_mesh_failed";
        return false;
    }

    diag.navMeshPolyCount = data.polyMesh->npolys;
    diag.navMeshVertCount = data.polyMesh->nverts;
    diag.detailVertCount = data.detail->nverts;
    diag.detailTriCount = data.detail->ntris;

    for (int i = 0; i < data.polyMesh->npolys; ++i) {
        if (data.polyMesh->areas[i] == RC_WALKABLE_AREA) {
            data.polyMesh->areas[i] = 1;
            data.polyMesh->flags[i] = 1;
        }
    }

    dtNavMeshCreateParams params{};
    params.verts = data.polyMesh->verts;
    params.vertCount = data.polyMesh->nverts;
    params.polys = data.polyMesh->polys;
    params.polyAreas = data.polyMesh->areas;
    params.polyFlags = data.polyMesh->flags;
    params.polyCount = data.polyMesh->npolys;
    params.nvp = data.polyMesh->nvp;
    params.detailMeshes = data.detail->meshes;
    params.detailVerts = data.detail->verts;
    params.detailVertsCount = data.detail->nverts;
    params.detailTris = data.detail->tris;
    params.detailTriCount = data.detail->ntris;
    params.walkableHeight = agentHeight;
    params.walkableRadius = agentRadius;
    params.walkableClimb = stepHeight;
    rcVcopy(params.bmin, data.polyMesh->bmin);
    rcVcopy(params.bmax, data.polyMesh->bmax);
    params.cs = cfg.cs;
    params.ch = cfg.ch;
    params.buildBvTree = true;

    unsigned char* navData = nullptr;
    int navDataSize = 0;
    if (!dtCreateNavMeshData(&params, &navData, &navDataSize)) {
        error = "detour_data_failed";
        return false;
    }
    diag.detourDataSize = navDataSize;
    dtNavMesh* mesh = dtAllocNavMesh();
    if (!mesh) {
        dtFree(navData);
        error = "detour_mesh_alloc_failed";
        return false;
    }
    if (dtStatusFailed(mesh->init(navData, navDataSize, DT_TILE_FREE_DATA))) {
        dtFreeNavMesh(mesh);
        error = "detour_mesh_init_failed";
        return false;
    }
    outMesh = mesh;

    return true;
}

constexpr float kNavTileSize = 32.0f;

uint64_t navTileKey(int x, int y)
{
    return (uint64_t(uint32_t(x)) << 32) | uint64_t(uint32_t(y));
}

bool buildTileNavData(const World& world, const NavigationAgentProfile& profile,
                      int tileX, int tileY, const glm::vec3& tileMin,
                      const glm::vec3& tileMax, unsigned char*& outData,
                      int& outSize, RecastNavigationResult& diag,
                      std::string& error)
{
    outData = nullptr;
    outSize = 0;
    const size_t sourceTriangleCount = baseCollisionTriangleCount(world);
    if (sourceTriangleCount == 0) {
        error = "collision_mesh_empty";
        return false;
    }

    float cellSize = 0.25f;
    float cellHeight = 0.20f;
    const float agentHeight = std::max(0.2f, profile.height);
    const float agentRadius = std::max(0.05f, profile.radius);
    const float stepHeight = std::max(0.01f, profile.stepHeight);

    rcConfig cfg{};
    cfg.cs = cellSize;
    cfg.ch = cellHeight;
    cfg.walkableSlopeAngle = std::clamp(profile.maxSlopeDegrees, 1.0f, 89.0f);
    cfg.walkableHeight = static_cast<int>(std::ceil(agentHeight / cellHeight));
    cfg.walkableClimb = static_cast<int>(std::floor(stepHeight / cellHeight));
    cfg.walkableRadius = static_cast<int>(std::ceil(agentRadius / cellSize));
    cfg.maxEdgeLen = static_cast<int>(12.0f / cellSize);
    cfg.maxSimplificationError = 1.3f;
    cfg.minRegionArea = 8;
    cfg.mergeRegionArea = 20;
    cfg.maxVertsPerPoly = 6;
    cfg.detailSampleDist = cellSize * 6.0f;
    cfg.detailSampleMaxError = cellHeight * 1.0f;
    // Tiled Recast needs an overlap border. Without it every tile erodes its
    // own edge, so neighbouring tiles never share a polygon edge and Detour
    // can only answer local stubs (measured max 32*sqrt(2) m on dust2). The
    // reference tiled build uses walkableRadius + 3 cells: expand the build
    // box, rasterize the overlap, and let contour building strip the pad.
    cfg.borderSize = cfg.walkableRadius + 3;
    const float borderPad = static_cast<float>(cfg.borderSize) * cfg.cs;
    const glm::vec3 buildMin(tileMin.x - borderPad, tileMin.y,
                             tileMin.z - borderPad);
    const glm::vec3 buildMax(tileMax.x + borderPad, tileMax.y,
                             tileMax.z + borderPad);

    std::vector<float> verts;
    std::vector<int> tris;
    const AABB tileBox{buildMin, buildMax};
    for (size_t i = 0; i < sourceTriangleCount; ++i) {
        const CollisionTriangle& rawTri = world.collision().collisionMesh.triangles[i];
        CollisionTriangle tri;
        tri.a = toRecast(rawTri.a);
        tri.b = toRecast(rawTri.b);
        tri.c = toRecast(rawTri.c);
        tri.normal = toRecast(rawTri.normal);
        const AABB triBox{
            glm::min(tri.a, glm::min(tri.b, tri.c)),
            glm::max(tri.a, glm::max(tri.b, tri.c))};
        if (triBox.max.x < buildMin.x - 1.0f ||
            triBox.min.x > buildMax.x + 1.0f ||
            triBox.max.z < buildMin.z - 1.0f ||
            triBox.min.z > buildMax.z + 1.0f)
            continue;
        const int base = static_cast<int>(verts.size() / 3);
        for (const glm::vec3& v : {tri.a, tri.b, tri.c}) {
            verts.push_back(v.x);
            verts.push_back(v.y);
            verts.push_back(v.z);
        }
        tris.push_back(base);
        tris.push_back(base + 1);
        tris.push_back(base + 2);
    }
    if (tris.empty())
        return false;

    rcVcopy(cfg.bmin, &buildMin.x);
    rcVcopy(cfg.bmax, &buildMax.x);
    rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);
    if (cfg.width <= 0 || cfg.height <= 0 || cfg.width > 8192 ||
        cfg.height > 8192) {
        error = "recast_tile_grid_out_of_bounds";
        return false;
    }

    SilentBuildContext context;
    BuildData data;
    data.heightfield = rcAllocHeightfield();
    if (!data.heightfield ||
        !rcCreateHeightfield(&context, *data.heightfield, cfg.width, cfg.height,
                             cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) {
        error = "heightfield_create_failed";
        return false;
    }
    const int triCount = static_cast<int>(tris.size() / 3);
    std::vector<unsigned char> areas(triCount, 0);
    rcMarkWalkableTriangles(&context, cfg.walkableSlopeAngle, verts.data(),
                            static_cast<int>(verts.size() / 3), tris.data(),
                            triCount, areas.data());
    // Tiled bakes must report the same walkable-triangle evidence as the
    // single-mesh bake; without this the bake-success record always claimed 0
    // walkable triangles, which hid whether a map produced usable navmesh.
    for (unsigned char a : areas)
        if (a != 0) ++data.walkableTriangleCount;
    if (!rcRasterizeTriangles(&context, verts.data(),
                              static_cast<int>(verts.size() / 3), tris.data(),
                              areas.data(), triCount, *data.heightfield,
                              cfg.walkableClimb)) {
        error = "rasterization_failed";
        return false;
    }
    rcFilterLowHangingWalkableObstacles(&context, cfg.walkableClimb,
                                        *data.heightfield);
    rcFilterLedgeSpans(&context, cfg.walkableHeight, cfg.walkableClimb,
                       *data.heightfield);
    rcFilterWalkableLowHeightSpans(&context, cfg.walkableHeight,
                                   *data.heightfield);

    data.compact = rcAllocCompactHeightfield();
    if (!data.compact ||
        !rcBuildCompactHeightfield(&context, cfg.walkableHeight,
                                   cfg.walkableClimb, *data.heightfield,
                                   *data.compact) ||
        !rcErodeWalkableArea(&context, cfg.walkableRadius, *data.compact) ||
        !rcBuildDistanceField(&context, *data.compact) ||
        !rcBuildRegions(&context, *data.compact, cfg.borderSize,
                        cfg.minRegionArea, cfg.mergeRegionArea)) {
        error = "compact_build_failed";
        return false;
    }
    data.contours = rcAllocContourSet();
    if (!data.contours ||
        !rcBuildContours(&context, *data.compact, cfg.maxSimplificationError,
                         cfg.maxEdgeLen, *data.contours)) {
        error = "contour_build_failed";
        return false;
    }
    data.polyMesh = rcAllocPolyMesh();
    if (!data.polyMesh ||
        !rcBuildPolyMesh(&context, *data.contours, cfg.maxVertsPerPoly,
                         *data.polyMesh)) {
        error = "polygon_mesh_failed";
        return false;
    }
    data.detail = rcAllocPolyMeshDetail();
    if (!data.detail ||
        !rcBuildPolyMeshDetail(&context, *data.polyMesh, *data.compact,
                               cfg.detailSampleDist,
                               cfg.detailSampleMaxError, *data.detail)) {
        error = "detail_mesh_failed";
        return false;
    }
    for (int i = 0; i < data.polyMesh->npolys; ++i) {
        if (data.polyMesh->areas[i] == RC_WALKABLE_AREA) {
            data.polyMesh->areas[i] = 1;
            data.polyMesh->flags[i] = 1;
        }
    }

    dtNavMeshCreateParams params{};
    params.verts = data.polyMesh->verts;
    params.vertCount = data.polyMesh->nverts;
    params.polys = data.polyMesh->polys;
    params.polyAreas = data.polyMesh->areas;
    params.polyFlags = data.polyMesh->flags;
    params.polyCount = data.polyMesh->npolys;
    params.nvp = data.polyMesh->nvp;
    params.detailMeshes = data.detail->meshes;
    params.detailVerts = data.detail->verts;
    params.detailVertsCount = data.detail->nverts;
    params.detailTris = data.detail->tris;
    params.detailTriCount = data.detail->ntris;
    params.walkableHeight = agentHeight;
    params.walkableRadius = agentRadius;
    params.walkableClimb = stepHeight;
    rcVcopy(params.bmin, data.polyMesh->bmin);
    rcVcopy(params.bmax, data.polyMesh->bmax);
    params.cs = cfg.cs;
    params.ch = cfg.ch;
    params.buildBvTree = true;
    params.tileX = tileX;
    params.tileY = tileY;
    params.tileLayer = 0;
    if (!dtCreateNavMeshData(&params, &outData, &outSize)) {
        error = "detour_tile_data_failed";
        return false;
    }
    diag.navMeshPolyCount += data.polyMesh->npolys;
    diag.navMeshVertCount += data.polyMesh->nverts;
    diag.sourceTriangleCount += triCount;
    diag.walkableTriangleCount += data.walkableTriangleCount;
    return true;
}

bool buildTiledNavMesh(const World& world, const NavigationAgentProfile& profile,
                       dtNavMesh*& outMesh,
                       std::unordered_map<uint64_t, dtTileRef>& tileRefs,
                       glm::vec3& tileOrigin, int& tileCountX, int& tileCountY,
                       RecastNavigationResult& diag, std::string& error)
{
    const size_t sourceTriangleCount = baseCollisionTriangleCount(world);
    if (sourceTriangleCount == 0) {
        error = "collision_mesh_empty";
        return false;
    }
    glm::vec3 bmin(1.0e30f), bmax(-1.0e30f);
    for (size_t i = 0; i < sourceTriangleCount; ++i) {
        const CollisionTriangle& tri = world.collision().collisionMesh.triangles[i];
        for (const glm::vec3& raw : {tri.a, tri.b, tri.c}) {
            const glm::vec3 v = toRecast(raw);
            bmin = glm::min(bmin, v);
            bmax = glm::max(bmax, v);
        }
    }
    if (!(bmin.x < bmax.x && bmin.y < bmax.y && bmin.z < bmax.z)) {
        error = "collision_bounds_invalid";
        return false;
    }
    tileOrigin = bmin;
    // Detour indexes tiles in the horizontal (x,z) plane with y up, so the
    // second tile axis must be the recast z extent, not the vertical y extent.
    // Indexing y here made every tile live in the z=0 grid row, so any query
    // away from that row (nearest polygon) failed and actors could not path.
    tileCountX = std::max(1, static_cast<int>(std::ceil(
        (bmax.x - bmin.x) / kNavTileSize)));
    tileCountY = std::max(1, static_cast<int>(std::ceil(
        (bmax.z - bmin.z) / kNavTileSize)));

    dtNavMeshParams params{};
    rcVcopy(params.orig, &tileOrigin.x);
    params.tileWidth = kNavTileSize;
    params.tileHeight = kNavTileSize;
    params.maxTiles = tileCountX * tileCountY + 8;
    params.maxPolys = 4096;
    dtNavMesh* mesh = dtAllocNavMesh();
    if (!mesh || dtStatusFailed(mesh->init(&params))) {
        if (mesh) dtFreeNavMesh(mesh);
        error = "detour_tiled_mesh_init_failed";
        return false;
    }

    tileRefs.clear();
    for (int ty = 0; ty < tileCountY; ++ty) {
        for (int tx = 0; tx < tileCountX; ++tx) {
            const glm::vec3 tileMin(
                tileOrigin.x + tx * kNavTileSize,
                bmin.y - 1.0f,
                tileOrigin.z + ty * kNavTileSize);
            const glm::vec3 tileMax(
                tileMin.x + kNavTileSize,
                bmax.y + 1.0f,
                tileMin.z + kNavTileSize);
            unsigned char* data = nullptr;
            int dataSize = 0;
            std::string tileError;
            if (!buildTileNavData(world, profile, tx, ty, tileMin, tileMax,
                                  data, dataSize, diag, tileError))
                continue;
            dtTileRef ref = 0;
            if (dtStatusFailed(mesh->addTile(data, dataSize,
                                             DT_TILE_FREE_DATA, 0, &ref)))
                dtFree(data);
            else
                tileRefs[navTileKey(tx, ty)] = ref;
        }
    }
    if (tileRefs.empty()) {
        dtFreeNavMesh(mesh);
        error = "detour_tiled_mesh_empty";
        return false;
    }

    // Tile connectivity diagnostics. A static map must be one component; a
    // multi-component mesh produced the 8 m "successful" routes that stalled
    // every long objective route.
    diag.tileCount = 0;
    diag.linkedTileCount = 0;
    diag.connectedComponents = 0;
    {
        std::unordered_map<uint64_t, std::pair<int, int>> coords;
        std::vector<std::pair<int, int>> tiles;
        // dtNavMesh::getTile(index) is private in this Detour version; the
        // public grid lookup is the supported iteration path.
        for (int ty = 0; ty < tileCountY; ++ty) {
            for (int tx = 0; tx < tileCountX; ++tx) {
                const dtMeshTile* tile = mesh->getTileAt(tx, ty, 0);
                if (!tile || !tile->header) continue;
                coords.emplace(navTileKey(tx, ty), std::make_pair(tx, ty));
                tiles.emplace_back(tx, ty);
            }
        }
        diag.tileCount = static_cast<int>(tiles.size());
        for (const auto& xy : tiles) {
            const dtMeshTile* tile = mesh->getTileAt(xy.first, xy.second, 0);
            if (!tile || !tile->header) continue;
            bool linked = false;
            for (int p = 0; p < tile->header->polyCount && !linked; ++p) {
                for (int e = 0; e < tile->polys[p].vertCount; ++e) {
                    if (tile->polys[p].neis[e] & DT_EXT_LINK) {
                        linked = true;
                        break;
                    }
                }
            }
            if (linked) ++diag.linkedTileCount;
        }
        std::unordered_set<uint64_t> visited;
        std::vector<std::pair<int, int>> stack;
        for (const auto& start : tiles) {
            if (!visited.insert(navTileKey(start.first, start.second)).second)
                continue;
            ++diag.connectedComponents;
            stack.clear();
            stack.push_back(start);
            while (!stack.empty()) {
                const auto [cx, cy] = stack.back();
                stack.pop_back();
                const int neighbours[4][2] = {
                    {cx - 1, cy}, {cx + 1, cy}, {cx, cy - 1}, {cx, cy + 1}};
                for (const auto& n : neighbours) {
                    if (!coords.count(navTileKey(n[0], n[1]))) continue;
                    if (visited.insert(navTileKey(n[0], n[1])).second)
                        stack.emplace_back(n[0], n[1]);
                }
            }
        }
    }
    outMesh = mesh;
    return true;
}

} // namespace

struct RecastNavigationBackend::State
{
    dtNavMesh* mesh = nullptr;
    dtNavMeshQuery* query = nullptr;
    const World* world = nullptr;
    std::uint64_t geometryRevision = 0;
    std::uint64_t collisionHash = 0;
    std::size_t triangleCount = 0;
    std::uint64_t version = 0;
    NavigationAgentProfile buildProfile;
    bool profileMismatchLogged = false;
    int sourceTriangleCount = 0;
    int walkableTriangleCount = 0;
    int navMeshPolyCount = 0;
    int navMeshVertCount = 0;
    glm::vec3 recastBoundsMin{0.0f};
    glm::vec3 recastBoundsMax{0.0f};
    std::unordered_map<uint64_t, dtTileRef> tileRefs;
    std::unordered_set<uint64_t> dirtyTiles;
    bool explicitDirtyTiles = false;
    glm::vec3 tileOrigin{0.0f};
    int tileCountX = 0;
    int tileCountY = 0;
    bool tiled = false;

    bool rebuildDirtyTiles(const World& world,
                           const NavigationAgentProfile& profile,
                           int maxTiles, RecastNavigationResult& diag,
                           std::string& error)
    {
        if (!mesh || !tiled || maxTiles <= 0)
            return false;
        int rebuilt = 0;
        for (auto it = dirtyTiles.begin();
             it != dirtyTiles.end() && rebuilt < maxTiles;) {
            const uint64_t key = *it;
            const int tx = static_cast<int>(key >> 32);
            const int ty = static_cast<int>(key & 0xffffffffu);
            const glm::vec3 tileMin(
                tileOrigin.x + tx * kNavTileSize,
                recastBoundsMin.y - 1.0f,
                tileOrigin.z + ty * kNavTileSize);
            const glm::vec3 tileMax(
                tileMin.x + kNavTileSize,
                recastBoundsMax.y + 1.0f,
                tileMin.z + kNavTileSize);
            unsigned char* data = nullptr;
            int dataSize = 0;
            std::string tileError;
            const bool built = buildTileNavData(
                world, profile, tx, ty, tileMin, tileMax, data, dataSize,
                diag, tileError);
            auto refIt = tileRefs.find(key);
            if (refIt != tileRefs.end()) {
                mesh->removeTile(refIt->second, nullptr, nullptr);
                tileRefs.erase(refIt);
            }
            if (built) {
                dtTileRef ref = 0;
                if (dtStatusSucceed(mesh->addTile(
                        data, dataSize, DT_TILE_FREE_DATA, 0, &ref))) {
                    tileRefs[key] = ref;
                    ++rebuilt;
                } else {
                    dtFree(data);
                }
            }
            it = dirtyTiles.erase(it);
        }
        if (rebuilt > 0)
            ++version;
        return rebuilt > 0;
    }

    ~State()
    {
        if (query) dtFreeNavMeshQuery(query);
        if (mesh) dtFreeNavMesh(mesh);
    }
};

RecastNavigationBackend& RecastNavigationBackend::instance()
{
    static RecastNavigationBackend backend;
    if (!backend.mState) backend.mState = new State();
    return backend;
}

std::uint64_t RecastNavigationBackend::navmeshVersion() const
{
    return mState ? mState->version : 0;
}

void RecastNavigationBackend::invalidate()
{
    if (!mState) mState = new State();
    if (mState->query) {
        dtFreeNavMeshQuery(mState->query);
        mState->query = nullptr;
    }
    if (mState->mesh) {
        dtFreeNavMesh(mState->mesh);
        mState->mesh = nullptr;
    }
    mState->world = nullptr;
    mState->geometryRevision = 0;
    mState->triangleCount = 0;
    mState->tileRefs.clear();
    mState->dirtyTiles.clear();
    mState->explicitDirtyTiles = false;
    mState->tileCountX = 0;
    mState->tileCountY = 0;
    mState->tiled = false;
}

void RecastNavigationBackend::markDirtyTiles(const glm::vec3& boundsMin,
                                             const glm::vec3& boundsMax)
{
    if (!mState) mState = new State();
    if (!mState->mesh || !mState->tiled || mState->tileCountX <= 0 ||
        mState->tileCountY <= 0)
        return;
    const auto toTile = [](float value, float origin) {
        return static_cast<int>(std::floor(
            (value - origin) / kNavTileSize));
    };
    const int maxX = mState->tileCountX - 1;
    const int maxY = mState->tileCountY - 1;
    // Tile rows are the recast z axis (world -y); the caller passes world
    // bounds, so convert before deriving the row range. Using world y here
    // addressed the vertical axis and marked the wrong tiles.
    const float recastZ0 = std::min(-boundsMin.y, -boundsMax.y);
    const float recastZ1 = std::max(-boundsMin.y, -boundsMax.y);
    const int x0 = std::max(0, std::min(maxX,
        toTile(boundsMin.x, mState->tileOrigin.x)));
    const int x1 = std::max(0, std::min(maxX,
        toTile(boundsMax.x, mState->tileOrigin.x)));
    const int y0 = std::max(0, std::min(maxY,
        toTile(recastZ0, mState->tileOrigin.z)));
    const int y1 = std::max(0, std::min(maxY,
        toTile(recastZ1, mState->tileOrigin.z)));
    const int64_t count = static_cast<int64_t>(x1 - x0 + 1) *
                          static_cast<int64_t>(y1 - y0 + 1);
    if (count <= 0)
        return;
    if (count <= 256) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                mState->dirtyTiles.insert(navTileKey(x, y));
    } else {
        for (int y = 0; y <= maxY; ++y)
            for (int x = 0; x <= maxX; ++x)
                mState->dirtyTiles.insert(navTileKey(x, y));
    }
    mState->explicitDirtyTiles = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Verbose,
        "npc.navmesh.tiles.marked", "recast",
        "authored edit marked navmesh tiles for incremental rebuild", 0,
        nlohmann::json{{"x0", x0}, {"x1", x1}, {"y0", y0}, {"y1", y1},
                       {"marked", count},
                       {"dirty_total", mState->dirtyTiles.size()}},
        __FILE__, __LINE__, __FUNCTION__);
}

namespace {

void hashBytes(std::uint64_t& hash, const void* data, std::size_t size)
{
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
}

std::uint64_t collisionContentHash(const World& world,
                                   const NavigationAgentProfile& profile)
{
    std::uint64_t hash = 1469598103934665603ull;
    (void)profile;
    const size_t baseTriangles = baseCollisionTriangleCount(world);
    for (size_t i = 0; i < baseTriangles; ++i) {
        const CollisionTriangle& triangle =
            world.collision().collisionMesh.triangles[i];
        hashBytes(hash, &triangle, sizeof(triangle));
    }
    if (!world.collision().collisionMesh.solidIds.empty()) {
        const size_t solidCount =
            std::min(baseTriangles, world.collision().collisionMesh.solidIds.size());
        hashBytes(hash, world.collision().collisionMesh.solidIds.data(),
                  solidCount * sizeof(world.collision().collisionMesh.solidIds[0]));
    }
    return hash;
}

} // namespace

std::uint64_t navMeshContentHash(const World& world,
                                 const NavigationAgentProfile& profile)
{
    return collisionContentHash(world, profile);
}

struct RecastNavMeshCandidate::Impl
{
    dtNavMesh* mesh = nullptr;
    dtNavMeshQuery* query = nullptr;
    RecastNavigationResult diagnostics;
    NavigationAgentProfile profile;
    std::uint64_t contentHash = 0;
    std::size_t triangleCount = 0;
    std::unordered_map<uint64_t, dtTileRef> tileRefs;
    glm::vec3 tileOrigin{0.0f};
    int tileCountX = 0;
    int tileCountY = 0;

    ~Impl()
    {
        if (query) dtFreeNavMeshQuery(query);
        if (mesh) dtFreeNavMesh(mesh);
    }
};

RecastNavMeshCandidate::RecastNavMeshCandidate()
    : mImpl(std::make_unique<Impl>())
{
}

RecastNavMeshCandidate::~RecastNavMeshCandidate() = default;

RecastNavMeshCandidate::RecastNavMeshCandidate(
    RecastNavMeshCandidate&& other) noexcept = default;

RecastNavMeshCandidate& RecastNavMeshCandidate::operator=(
    RecastNavMeshCandidate&& other) noexcept = default;

RecastNavMeshCandidate RecastNavMeshCandidate::build(
    const World& world, const NavigationAgentProfile& profile)
{
    RecastNavMeshCandidate candidate;
    candidate.mImpl->profile = profile;
    candidate.mImpl->contentHash = collisionContentHash(world, profile);
    candidate.mImpl->triangleCount = world.collision().collisionMesh.triangles.size();
    std::string error;
    if (!buildTiledNavMesh(world, profile, candidate.mImpl->mesh,
                           candidate.mImpl->tileRefs,
                           candidate.mImpl->tileOrigin,
                           candidate.mImpl->tileCountX,
                           candidate.mImpl->tileCountY,
                           candidate.mImpl->diagnostics, error)) {
        candidate.mImpl->diagnostics.failure = error;
        return candidate;
    }
    candidate.mImpl->diagnostics.available = true;
    candidate.mImpl->diagnostics.coordinateSystem = kCoordinateSystem;
    candidate.mImpl->query = dtAllocNavMeshQuery();
    if (!candidate.mImpl->query ||
        dtStatusFailed(candidate.mImpl->query->init(candidate.mImpl->mesh, 4096))) {
        candidate.mImpl->diagnostics.available = false;
        candidate.mImpl->diagnostics.failure = "detour_query_init_failed";
        return candidate;
    }
    return candidate;
}

bool RecastNavMeshCandidate::valid() const
{
    return mImpl && mImpl->mesh && mImpl->query &&
           mImpl->diagnostics.available;
}

const RecastNavigationResult& RecastNavMeshCandidate::diagnostics() const
{
    static const RecastNavigationResult empty;
    return mImpl ? mImpl->diagnostics : empty;
}

std::uint64_t RecastNavMeshCandidate::contentHash() const
{
    return mImpl ? mImpl->contentHash : 0;
}

std::size_t RecastNavMeshCandidate::triangleCount() const
{
    return mImpl ? mImpl->triangleCount : 0;
}

bool RecastNavigationBackend::adopt(const World& world,
                                    RecastNavMeshCandidate&& candidate,
                                    RecastNavMeshCandidate*)
{
    if (!mState) mState = new State();
    if (!candidate.valid())
        return false;
    const std::uint64_t expected =
        collisionContentHash(world, candidate.mImpl->profile);
    if (expected != candidate.contentHash())
        return false;

    if (mState->query) dtFreeNavMeshQuery(mState->query);
    if (mState->mesh) dtFreeNavMesh(mState->mesh);
    mState->query = candidate.mImpl->query;
    mState->mesh = candidate.mImpl->mesh;
    candidate.mImpl->query = nullptr;
    candidate.mImpl->mesh = nullptr;
    mState->world = &world;
    mState->geometryRevision = world.render().renderRevision;
    mState->collisionHash = candidate.contentHash();
    mState->triangleCount = candidate.triangleCount();
    mState->sourceTriangleCount = candidate.mImpl->diagnostics.sourceTriangleCount;
    mState->walkableTriangleCount = candidate.mImpl->diagnostics.walkableTriangleCount;
    mState->navMeshPolyCount = candidate.mImpl->diagnostics.navMeshPolyCount;
    mState->navMeshVertCount = candidate.mImpl->diagnostics.navMeshVertCount;
    mState->recastBoundsMin = candidate.mImpl->diagnostics.recastBoundsMin;
    mState->recastBoundsMax = candidate.mImpl->diagnostics.recastBoundsMax;
    mState->tileRefs = candidate.mImpl->tileRefs;
    mState->tileOrigin = candidate.mImpl->tileOrigin;
    mState->tileCountX = candidate.mImpl->tileCountX;
    mState->tileCountY = candidate.mImpl->tileCountY;
    mState->tiled = !mState->tileRefs.empty() &&
                    mState->tileCountX > 0 && mState->tileCountY > 0;
    mState->dirtyTiles.clear();
    mState->explicitDirtyTiles = false;
    ++mState->version;
    return true;
}

RecastNavigationResult RecastNavigationBackend::prepare(
    const World& world, const NavigationAgentProfile& profile)
{
    Perf::ScopedTimer recastPrepareTimer("Npc::RecastPrepare");
    RecastNavigationResult result;
    const auto begin = std::chrono::steady_clock::now();
    if (!mState) mState = new State();

    const std::uint64_t contentHash = collisionContentHash(world, profile);
    const size_t baseCount = baseCollisionTriangleCount(world);
    // A gamemode map commit replaces the World object even when the collision
    // content is identical. Key the published navmesh on the content hash, not
    // the object address, so those commits reuse the bake instead of rebuilding
    // it synchronously inside the next fixed tick.
    const bool contentSame = mState->mesh &&
        mState->collisionHash == contentHash &&
        mState->triangleCount == baseCount;
    const bool needsBuild = !contentSame || !mState->dirtyTiles.empty();
    if (!needsBuild)
        mState->world = &world;
    if (needsBuild) {
        const bool incremental = mState->mesh && mState->tiled &&
            (contentSame || mState->explicitDirtyTiles);
        if (incremental) {
            const bool authoredDirty = mState->explicitDirtyTiles;
            const bool contentChanged =
                mState->collisionHash != contentHash ||
                mState->triangleCount != baseCount;
            if (contentChanged) {
                if (!authoredDirty) {
                    for (int ty = 0; ty < mState->tileCountY; ++ty)
                        for (int tx = 0; tx < mState->tileCountX; ++tx)
                            mState->dirtyTiles.insert(navTileKey(tx, ty));
                }
                mState->collisionHash = contentHash;
                mState->triangleCount = baseCount;
            }
            mState->explicitDirtyTiles = false;
            mimita_navigation_policy::NavigationPolicyV1 policy{};
            policy.version = mimita_navigation_policy::ABI_VERSION;
            policy.structSize = sizeof(policy);
            policy.hasMesh = 1;
            policy.staticTriangles = static_cast<std::uint32_t>(baseCount);
            policy.streamedTriangles = static_cast<std::uint32_t>(
                world.collision().collisionMesh.streamedTailTriangles);
            policy.collisionChanged = contentChanged ? 1u : 0u;
            policy.dirtyTiles =
                static_cast<std::uint32_t>(mState->dirtyTiles.size());
            policy.inFixedTick =
                ModuleHost::instance().insideFixedTick() ? 1u : 0u;
            int tileBudget = 1;
            if (ModuleHost::instance().navigationPolicy(&policy)) {
                if (policy.outTilesPerUpdate > 0)
                    tileBudget = static_cast<int>(policy.outTilesPerUpdate);
                if (!policy.outAllowRebuild)
                    tileBudget = 0;
            }
            // An authored block edit touches one or two 32 m tiles. Allow one
            // bounded tile rebuild even when the general navigation policy
            // defers rebuilds inside the fixed tick; a whole-map bake remains
            // forbidden.
            if (tileBudget <= 0 && authoredDirty)
                tileBudget = 1;
            std::string tileError;
            if (tileBudget > 0)
                mState->rebuildDirtyTiles(world, profile, tileBudget,
                                          result, tileError);
            result.available = true;
            result.failure = "tile_rebuild_in_progress";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        // A full Recast bake can take seconds on large maps. Even if the
        // optional hot-reload policy module is unavailable or permits work,
        // never perform that bake in the authoritative fixed tick. Keep the
        // last published mesh (if any) and let the navigator's bounded custom
        // fallback handle this query until prepare() can rebuild off-tick.
        if (ModuleHost::instance().insideFixedTick()) {
            logFixedTickRebuildDeferred("prepare", mState->mesh != nullptr,
                                         contentSame,
                                         mState->dirtyTiles.size());
            result.available = mState->mesh != nullptr;
            result.failure = "rebuild_deferred_fixed_tick";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        mimita_navigation_policy::NavigationPolicyV1 policy{};
        policy.version = mimita_navigation_policy::ABI_VERSION;
        policy.structSize = sizeof(policy);
        policy.hasMesh = mState->mesh ? 1u : 0u;
        policy.staticTriangles =
            static_cast<std::uint32_t>(baseCollisionTriangleCount(world));
        policy.streamedTriangles = static_cast<std::uint32_t>(
            world.collision().collisionMesh.streamedTailTriangles);
        policy.collisionChanged =
            mState->collisionHash != contentHash ? 1u : 0u;
        policy.profileChanged =
            std::abs(profile.radius - mState->buildProfile.radius) > 0.001f ||
            std::abs(profile.height - mState->buildProfile.height) > 0.001f;
        policy.inFixedTick = ModuleHost::instance().insideFixedTick() ? 1u : 0u;
        if (ModuleHost::instance().navigationPolicy(&policy) &&
            !policy.outAllowRebuild) {
            // The custom planner remains authoritative when no published
            // navmesh exists. Never block a fixed tick on a full bake; defer it
            // to a non-tick context instead of stalling snapshots for seconds.
            result.available = mState->mesh != nullptr;
            result.failure = "rebuild_deferred_policy";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        invalidate();
        std::string error;
        if (!buildTiledNavMesh(world, profile, mState->mesh,
                               mState->tileRefs, mState->tileOrigin,
                               mState->tileCountX, mState->tileCountY,
                               result, error)) {
            result.failure = error;
            result.buildMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            result.queryMilliseconds = result.buildMilliseconds;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.navmesh.prepare-failed", "recast", result.failure,
                0,
                nlohmann::json{
                    {"source_triangle_count", result.sourceTriangleCount},
                    {"walkable_triangle_count", result.walkableTriangleCount},
                    {"recast_grid_width", result.recastGridWidth},
                    {"recast_grid_height", result.recastGridHeight},
                    {"walkable_height_cells", result.walkableHeightCells},
                    {"walkable_climb_cells", result.walkableClimbCells},
                    {"walkable_radius_cells", result.walkableRadiusCells},
                    {"heightfield_span_count", result.heightfieldSpanCount},
                    {"heightfield_walkable_span_count", result.heightfieldWalkableSpanCount},
                    {"after_low_hanging_walkable_span_count", result.afterLowHangingWalkableSpanCount},
                    {"after_ledge_walkable_span_count", result.afterLedgeWalkableSpanCount},
                    {"after_low_height_walkable_span_count", result.afterLowHeightWalkableSpanCount},
                    {"post_filter_span_count", result.postFilterSpanCount},
                    {"post_filter_walkable_span_count", result.postFilterWalkableSpanCount},
                    {"compact_span_count", result.compactSpanCount},
                    {"compact_walkable_span_count", result.compactWalkableSpanCount},
                    {"compact_walkable_after_erode", result.compactWalkableAfterErode},
                    {"compact_walkable_after_regions", result.compactWalkableAfterRegions},
                    {"compact_connected_walkable_span_count", result.compactConnectedWalkableSpanCount},
                    {"compact_isolated_walkable_span_count", result.compactIsolatedWalkableSpanCount},
                    {"compact_max_distance", result.compactMaxDistance},
                    {"compact_region_count", result.compactRegionCount},
                    {"compact_assigned_region_span_count", result.compactAssignedRegionSpanCount},
                    {"contour_count", result.contourCount},
                    {"contour_vertex_count", result.contourVertexCount},
                    {"navmesh_poly_count", result.navMeshPolyCount},
                    {"navmesh_vert_count", result.navMeshVertCount},
                    {"detail_vert_count", result.detailVertCount},
                    {"detail_tri_count", result.detailTriCount},
                    {"detour_data_size", result.detourDataSize},
                    {"profile_radius", profile.radius},
                    {"profile_height", profile.height},
                    {"profile_step_height", profile.stepHeight},
                    {"profile_max_slope_degrees", profile.maxSlopeDegrees},
                    {"world_render_revision", world.render().renderRevision},
                    {"world_triangle_count", world.collision().collisionMesh.triangles.size()},
                    {"recast_bounds_min", {result.recastBoundsMin.x,
                                               result.recastBoundsMin.y,
                                               result.recastBoundsMin.z}},
                    {"recast_bounds_max", {result.recastBoundsMax.x,
                                               result.recastBoundsMax.y,
                                               result.recastBoundsMax.z}},
                    {"build_ms", result.buildMilliseconds}},
                __FILE__, __LINE__, __FUNCTION__);
            return result;
        }
        mState->world = &world;
        mState->tiled = true;
        mState->geometryRevision = world.render().renderRevision;
        mState->collisionHash = contentHash;
        mState->triangleCount = baseCollisionTriangleCount(world);
        mState->buildProfile = profile;
        mState->profileMismatchLogged = false;
        mState->sourceTriangleCount = result.sourceTriangleCount;
        mState->walkableTriangleCount = result.walkableTriangleCount;
        mState->navMeshPolyCount = result.navMeshPolyCount;
        mState->navMeshVertCount = result.navMeshVertCount;
        mState->recastBoundsMin = result.recastBoundsMin;
        mState->recastBoundsMax = result.recastBoundsMax;
        ++mState->version;
        mState->query = dtAllocNavMeshQuery();
        if (!mState->query || dtStatusFailed(mState->query->init(mState->mesh, 4096))) {
            result.failure = "detour_query_init_failed";
            result.buildMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            result.queryMilliseconds = result.buildMilliseconds;
            return result;
        }
    }

    if (!needsBuild) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Verbose,
            "npc.navmesh.cache-hit", "recast",
            "collision content unchanged; reused published navmesh",
            0,
            nlohmann::json{{"collision_hash", contentHash},
                           {"triangle_count", world.collision().collisionMesh.triangles.size()},
                           {"navmesh_version", mState->version}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Publish build diagnostics even on a cache hit. A successful bake is a
    // build claim, not a route claim.
    const bool profileMismatch =
        std::abs(profile.radius - mState->buildProfile.radius) > 0.001f ||
        std::abs(profile.height - mState->buildProfile.height) > 0.001f ||
        std::abs(profile.stepHeight - mState->buildProfile.stepHeight) > 0.001f ||
        std::abs(profile.maxSlopeDegrees -
                 mState->buildProfile.maxSlopeDegrees) > 0.01f;
    if (profileMismatch && !mState->profileMismatchLogged) {
        mState->profileMismatchLogged = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Verbose,
            "npc.navmesh.profile-kept", "recast",
            "reused published navmesh instead of rebuilding for an agent profile variant",
            0,
            nlohmann::json{
                {"built_radius", mState->buildProfile.radius},
                {"built_height", mState->buildProfile.height},
                {"built_step_height", mState->buildProfile.stepHeight},
                {"built_max_slope_degrees",
                 mState->buildProfile.maxSlopeDegrees},
                {"requested_radius", profile.radius},
                {"requested_height", profile.height},
                {"requested_step_height", profile.stepHeight},
                {"requested_max_slope_degrees", profile.maxSlopeDegrees},
                {"navmesh_version", mState->version}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    result.available = true;
    result.coordinateSystem = kCoordinateSystem;
    result.navmeshVersion = mState->version;
    result.sourceTriangleCount = mState->sourceTriangleCount;
    result.walkableTriangleCount = mState->walkableTriangleCount;
    result.navMeshPolyCount = mState->navMeshPolyCount;
    result.navMeshVertCount = mState->navMeshVertCount;
    result.recastBoundsMin = mState->recastBoundsMin;
    result.recastBoundsMax = mState->recastBoundsMax;
    result.buildMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - begin).count();
    result.queryMilliseconds = result.buildMilliseconds;
    return result;
}

RecastNavigationResult RecastNavigationBackend::query(
    const World& world, const glm::vec3& start, const glm::vec3& destination,
    const NavigationAgentProfile& profile)
{
    Perf::ScopedTimer recastQueryTimer("Npc::RecastQuery");
    RecastNavigationResult result;
    if (!mState) mState = new State();

    const auto begin = std::chrono::steady_clock::now();
    const auto hashBegin = std::chrono::steady_clock::now();
    const std::uint64_t contentHash = collisionContentHash(world, profile);
    const double contentHashMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - hashBegin).count();
    const size_t baseCount = baseCollisionTriangleCount(world);
    const auto meshSetupBegin = std::chrono::steady_clock::now();
    // Reuse the published navmesh when the collision content is unchanged even
    // if a map commit replaced the World object address.
    const bool contentSame = mState->mesh &&
        mState->collisionHash == contentHash &&
        mState->triangleCount == baseCount;
    const bool needsBuild = !contentSame || !mState->dirtyTiles.empty();
    const bool hadMeshBeforeSetup = mState->mesh != nullptr;
    const bool tiledBeforeSetup = mState->tiled;
    const std::size_t dirtyTileCountBeforeSetup = mState->dirtyTiles.size();
    bool navigationPolicyHandled = false;
    bool navigationPolicyAllowedRebuild = false;
    bool fullMeshBuildAttempted = false;
    if (!needsBuild)
        mState->world = &world;
    if (needsBuild) {
        const bool incremental = mState->mesh && mState->tiled &&
            (contentSame || mState->explicitDirtyTiles);
        if (incremental) {
            const bool authoredDirty = mState->explicitDirtyTiles;
            const bool contentChanged =
                mState->collisionHash != contentHash ||
                mState->triangleCount != baseCount;
            if (contentChanged) {
                if (!authoredDirty) {
                    for (int ty = 0; ty < mState->tileCountY; ++ty)
                        for (int tx = 0; tx < mState->tileCountX; ++tx)
                            mState->dirtyTiles.insert(navTileKey(tx, ty));
                }
                mState->collisionHash = contentHash;
                mState->triangleCount = baseCount;
            }
            mState->explicitDirtyTiles = false;
            mimita_navigation_policy::NavigationPolicyV1 policy{};
            policy.version = mimita_navigation_policy::ABI_VERSION;
            policy.structSize = sizeof(policy);
            policy.hasMesh = 1;
            policy.staticTriangles = static_cast<std::uint32_t>(baseCount);
            policy.streamedTriangles = static_cast<std::uint32_t>(
                world.collision().collisionMesh.streamedTailTriangles);
            policy.collisionChanged = contentChanged ? 1u : 0u;
            policy.dirtyTiles =
                static_cast<std::uint32_t>(mState->dirtyTiles.size());
            policy.inFixedTick =
                ModuleHost::instance().insideFixedTick() ? 1u : 0u;
            int tileBudget = 1;
            if (ModuleHost::instance().navigationPolicy(&policy)) {
                if (policy.outTilesPerUpdate > 0)
                    tileBudget = static_cast<int>(policy.outTilesPerUpdate);
                if (!policy.outAllowRebuild)
                    tileBudget = 0;
            }
            // An authored block edit touches one or two 32 m tiles. Allow one
            // bounded tile rebuild even when the general navigation policy
            // defers rebuilds inside the fixed tick; a whole-map bake remains
            // forbidden.
            if (tileBudget <= 0 && authoredDirty)
                tileBudget = 1;
            std::string tileError;
            if (tileBudget > 0)
                mState->rebuildDirtyTiles(world, profile, tileBudget,
                                          result, tileError);
            result.available = true;
            result.failure = "tile_rebuild_in_progress";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        // A full Recast bake can take seconds on large maps. Even if the
        // optional hot-reload policy module is unavailable or permits work,
        // never perform that bake in the authoritative fixed tick. Keep the
        // last published mesh (if any) and let the navigator's bounded custom
        // fallback handle this query until prepare() can rebuild off-tick.
        if (ModuleHost::instance().insideFixedTick()) {
            logFixedTickRebuildDeferred("query", mState->mesh != nullptr,
                                         contentSame,
                                         mState->dirtyTiles.size());
            result.available = mState->mesh != nullptr;
            result.failure = "rebuild_deferred_fixed_tick";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        mimita_navigation_policy::NavigationPolicyV1 policy{};
        policy.version = mimita_navigation_policy::ABI_VERSION;
        policy.structSize = sizeof(policy);
        policy.hasMesh = mState->mesh ? 1u : 0u;
        policy.staticTriangles =
            static_cast<std::uint32_t>(baseCollisionTriangleCount(world));
        policy.streamedTriangles = static_cast<std::uint32_t>(
            world.collision().collisionMesh.streamedTailTriangles);
        policy.collisionChanged =
            mState->collisionHash != contentHash ? 1u : 0u;
        policy.profileChanged =
            std::abs(profile.radius - mState->buildProfile.radius) > 0.001f ||
            std::abs(profile.height - mState->buildProfile.height) > 0.001f;
        policy.inFixedTick = ModuleHost::instance().insideFixedTick() ? 1u : 0u;
        navigationPolicyHandled =
            ModuleHost::instance().navigationPolicy(&policy);
        navigationPolicyAllowedRebuild = policy.outAllowRebuild != 0;
        if (navigationPolicyHandled && !navigationPolicyAllowedRebuild) {
            // The custom planner remains authoritative when no published
            // navmesh exists. Never block a fixed tick on a full bake; defer it
            // to a non-tick context instead of stalling snapshots for seconds.
            result.available = mState->mesh != nullptr;
            result.failure = "rebuild_deferred_policy";
            result.navmeshVersion = mState->version;
            result.sourceTriangleCount = mState->sourceTriangleCount;
            result.walkableTriangleCount = mState->walkableTriangleCount;
            result.navMeshPolyCount = mState->navMeshPolyCount;
            result.navMeshVertCount = mState->navMeshVertCount;
            result.recastBoundsMin = mState->recastBoundsMin;
            result.recastBoundsMax = mState->recastBoundsMax;
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        invalidate();
        std::string error;
        const auto buildBegin = std::chrono::steady_clock::now();
        fullMeshBuildAttempted = true;
        if (!buildTiledNavMesh(world, profile, mState->mesh,
                               mState->tileRefs, mState->tileOrigin,
                               mState->tileCountX, mState->tileCountY,
                               result, error)) {
            result.failure = error;
            result.buildMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - buildBegin).count();
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
        result.buildMilliseconds = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - buildBegin).count();
        mState->world = &world;
        mState->tiled = true;
        mState->geometryRevision = world.render().renderRevision;
        mState->collisionHash = contentHash;
        mState->triangleCount = baseCollisionTriangleCount(world);
        mState->buildProfile = profile;
        mState->profileMismatchLogged = false;
        mState->sourceTriangleCount = result.sourceTriangleCount;
        mState->walkableTriangleCount = result.walkableTriangleCount;
        mState->navMeshPolyCount = result.navMeshPolyCount;
        mState->navMeshVertCount = result.navMeshVertCount;
        mState->recastBoundsMin = result.recastBoundsMin;
        mState->recastBoundsMax = result.recastBoundsMax;
        ++mState->version;
        mState->query = dtAllocNavMeshQuery();
        if (!mState->query || dtStatusFailed(mState->query->init(mState->mesh, 4096))) {
            result.failure = "detour_query_init_failed";
            result.queryMilliseconds = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - begin).count();
            return result;
        }
    }

    const double meshSetupMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - meshSetupBegin).count();
    const bool profileMismatch =
        std::abs(profile.radius - mState->buildProfile.radius) > 0.001f ||
        std::abs(profile.height - mState->buildProfile.height) > 0.001f ||
        std::abs(profile.stepHeight - mState->buildProfile.stepHeight) > 0.001f ||
        std::abs(profile.maxSlopeDegrees -
                 mState->buildProfile.maxSlopeDegrees) > 0.01f;
    if (profileMismatch && !mState->profileMismatchLogged) {
        mState->profileMismatchLogged = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Verbose,
            "npc.navmesh.profile-kept", "recast",
            "reused published navmesh instead of rebuilding for an agent profile variant",
            0,
            nlohmann::json{
                {"built_radius", mState->buildProfile.radius},
                {"built_height", mState->buildProfile.height},
                {"built_step_height", mState->buildProfile.stepHeight},
                {"built_max_slope_degrees",
                 mState->buildProfile.maxSlopeDegrees},
                {"requested_radius", profile.radius},
                {"requested_height", profile.height},
                {"requested_step_height", profile.stepHeight},
                {"requested_max_slope_degrees", profile.maxSlopeDegrees},
                {"navmesh_version", mState->version}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    result.available = true;
    result.coordinateSystem = kCoordinateSystem;
    result.navmeshVersion = mState->version;
    result.sourceTriangleCount = mState->sourceTriangleCount;
    result.walkableTriangleCount = mState->walkableTriangleCount;
    result.navMeshPolyCount = mState->navMeshPolyCount;
    result.navMeshVertCount = mState->navMeshVertCount;
    result.recastBoundsMin = mState->recastBoundsMin;
    result.recastBoundsMax = mState->recastBoundsMax;
    result.straightLineDistance = glm::length(destination - start);
    if (!mState->query) {
        result.failure = "detour_query_unavailable";
    } else {
        dtQueryFilter filter;
        filter.setIncludeFlags(1);
        const glm::vec3 sRecast = toRecast(start);
        const glm::vec3 dRecast = toRecast(destination);
        const float s[3] = {sRecast.x, sRecast.y, sRecast.z};
        const float d[3] = {dRecast.x, dRecast.y, dRecast.z};
        float nearestStart[3]{}, nearestDest[3]{};
        int startSearchAttempts = 0;
        int destSearchAttempts = 0;
        double findPathMs = 0.0;
        double straightPathMs = 0.0;
        auto stageBegin = std::chrono::steady_clock::now();
        dtPolyRef startRef = nearestPolyEscalated(
            mState->query, &filter, s, profile, nearestStart,
            &result.startProjectionDistance, &startSearchAttempts);
        const double nearestStartMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - stageBegin).count();
        stageBegin = std::chrono::steady_clock::now();
        dtPolyRef destRef = nearestPolyEscalated(
            mState->query, &filter, d, profile, nearestDest,
            &result.destProjectionDistance, &destSearchAttempts);
        const double nearestDestMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - stageBegin).count();

        result.startPolyFound = startRef != 0;
        result.destPolyFound = destRef != 0;
        result.startPolyRef = startRef;
        result.destPolyRef = destRef;
        if (result.startPolyFound) {
            result.nearestStart = fromRecast(
                glm::vec3(nearestStart[0], nearestStart[1], nearestStart[2]));
        }
        if (result.destPolyFound) {
            result.nearestDest = fromRecast(
                glm::vec3(nearestDest[0], nearestDest[1], nearestDest[2]));
        }

        if (!result.startPolyFound && !result.destPolyFound) {
            result.failure = "nearest_polygon_failed_both";
        } else if (!result.startPolyFound) {
            result.failure = "nearest_polygon_failed_start";
        } else if (!result.destPolyFound) {
            result.failure = "nearest_polygon_failed_dest";
        } else {
            // A whole-map route can need more than 256 polygons once tiles are
            // actually stitched. 256 silently truncated long routes.
            constexpr int kMaxPathPolys = 1024;
            std::vector<dtPolyRef> polys(kMaxPathPolys, 0);
            int polyCount = 0;
            stageBegin = std::chrono::steady_clock::now();
            const dtStatus pathStatus = mState->query->findPath(
                startRef, destRef, nearestStart, nearestDest, &filter,
                polys.data(), &polyCount, kMaxPathPolys);
            findPathMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - stageBegin).count();
            if (dtStatusFailed(pathStatus)) {
                result.failure = "find_path_query_failed";
            } else if (polyCount <= 0) {
                result.failure = "path_not_found";
            } else {
                result.polygonCount = polyCount;
                std::vector<float> straight(kMaxPathPolys * 3, 0.0f);
                std::vector<unsigned char> flags(kMaxPathPolys, 0);
                std::vector<dtPolyRef> refs(kMaxPathPolys, 0);
                int pointCount = 0;
                stageBegin = std::chrono::steady_clock::now();
                const dtStatus straightStatus = mState->query->findStraightPath(
                    nearestStart, nearestDest, polys.data(), polyCount,
                    straight.data(), flags.data(), refs.data(), &pointCount,
                    kMaxPathPolys);
                straightPathMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - stageBegin).count();
                if (dtStatusFailed(straightStatus) || pointCount <= 0) {
                    result.failure = "straight_path_failed";
                } else {
                    result.points.reserve(pointCount);
                    for (int i = 0; i < pointCount; ++i) {
                        result.points.push_back(fromRecast(glm::vec3(
                            straight[i * 3], straight[i * 3 + 1],
                            straight[i * 3 + 2])));
                    }
                    for (std::size_t i = 1; i < result.points.size(); ++i) {
                        result.pathLength += horizontalLength(result.points[i - 1],
                                                              result.points[i]);
                    }
                    // Detour returns DT_PARTIAL_RESULT with a short corridor
                    // when the destination polygon is disconnected. Only a
                    // corridor whose last polygon IS the goal is a route.
                    result.reachedDestination = polys[polyCount - 1] == destRef;
                    if (result.reachedDestination) {
                        result.success = true;
                    } else {
                        result.partial = true;
                        result.failure = "partial_route";
                    }
                }
            }
        }
        const double queryMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - begin).count();
        static auto lastSlowQueryDiagnostic =
            std::chrono::steady_clock::time_point{};
        const auto diagnosticNow = std::chrono::steady_clock::now();
        if (queryMs >= 100.0 &&
            (lastSlowQueryDiagnostic == std::chrono::steady_clock::time_point{} ||
             diagnosticNow - lastSlowQueryDiagnostic >= std::chrono::seconds(1))) {
            lastSlowQueryDiagnostic = diagnosticNow;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.recast-query-breakdown", "recast-query",
                "slow Recast query split by mesh and Detour stage", 0,
                nlohmann::json{{"query_ms", queryMs},
                               {"content_hash_ms", contentHashMs},
                               {"mesh_setup_ms", meshSetupMs},
                               {"nearest_start_ms", nearestStartMs},
                               {"nearest_dest_ms", nearestDestMs},
                               {"find_path_ms", findPathMs},
                               {"straight_path_ms", straightPathMs},
                               {"start_search_attempts", startSearchAttempts},
                               {"dest_search_attempts", destSearchAttempts},
                               {"start_poly_found", result.startPolyFound},
                               {"dest_poly_found", result.destPolyFound},
                               {"polygon_count", result.polygonCount},
                               {"source_triangles", baseCount},
                               {"navmesh_polygons", mState->navMeshPolyCount},
                               {"content_same", contentSame},
                               {"needs_build", needsBuild},
                               {"had_mesh_before_setup", hadMeshBeforeSetup},
                               {"tiled_before_setup", tiledBeforeSetup},
                               {"dirty_tiles_before_setup", dirtyTileCountBeforeSetup},
                               {"navigation_policy_handled", navigationPolicyHandled},
                               {"navigation_policy_allowed_rebuild", navigationPolicyAllowedRebuild},
                               {"full_mesh_build_attempted", fullMeshBuildAttempted},
                               {"inside_fixed_tick", ModuleHost::instance().insideFixedTick()},
                               {"failure", result.failure}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    result.queryMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - begin).count();
    return result;
}
