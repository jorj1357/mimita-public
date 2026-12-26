#include "physics/collision-primitives.h"
#include "physics/collision-owner-kind.h"
#include "physics/collision-mesh-types.h"
#include "physics/collision-constants.h"
#include "map/map-mesh-types.h"
#include "map-loader-collision.h"
#include "map/map-static-union.h"
#include "gamemode/map-config.h"
#include "world/world.h"
#include "map/map-glb-authored.h"
#include "world/world-gltf-loader.h"
#include "config/collision-lod-config.h"
#include "debug/structured-log.h"
#include <cstdio>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <glm/glm.hpp>
#include <glm/geometric.hpp>

namespace {

glm::ivec3 collisionChunkCoord(const glm::vec3& p, float size)
{
    return glm::ivec3(
        (int)std::floor(p.x / size),
        (int)std::floor(p.y / size),
        (int)std::floor(p.z / size)
    );
}

glm::vec3 normalizedCollisionNormal(const CollisionTriangle& triangle)
{
    const float length = glm::length(triangle.normal);
    if (length < 1.0e-6f)
        return glm::vec3(0.0f);
    return triangle.normal / length;
}

} // anonymous namespace

void buildCollisionMeshFromRenderMesh(World& world)
{
    world.collisionMesh.clear();

    if (world.mesh.verts.size() < 3)
        return;

    // Collision decimation: cluster render vertices to a grid so dense objects
    // keep full render fidelity but collide cheaply. Large features (walls,
    // floors, big shapes) keep their triangles; tiny redundant triangles (sphere
    // segments, text glyphs, house trim) collapse away. Tuned live via
    // config/collision-lod.json cellSize.
    const CollisionLodConfig& lod = CollisionLodConfig::instance();
    const float cellSize = lod.enabled() ? lod.cellSize() : 0.0f;

    std::vector<uint8_t> vertexExactCollision(world.mesh.verts.size(), 0);
    const auto isBooleanAuthoredObject = [&](const MapGLBObject& object) {
        if (object.id.rfind("block:", 0) != 0)
            return false;
        const std::string id = object.id.substr(6);
        for (const AuthoredBlock& block :
             MapConfigRegistry::instance().current().blocks)
            if (block.id == id && block.shape == "boolean")
                return true;
        return false;
    };
    for (const MapGLBObject& object : world.authoredObjects)
    {
        if (!isBooleanAuthoredObject(object))
            continue;
        const size_t first = std::min(object.vertexFirst, world.mesh.verts.size());
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                      world.mesh.verts.size());
        for (size_t vi = first; vi < last; ++vi)
            vertexExactCollision[vi] = 1;
    }

    std::vector<uint32_t> vertRep;
    vertRep.resize(world.mesh.verts.size(), 0);
    if (cellSize > 0.001f)
    {
        std::unordered_map<glm::ivec3, uint32_t, IVec3Hash> clusterRep;
        clusterRep.reserve(world.mesh.verts.size() / 2);
        for (size_t vi = 0; vi < world.mesh.verts.size(); ++vi)
        {
            if (vertexExactCollision[vi])
            {
                // Authored Boolean geometry is already the authoritative
                // collision surface. Never cluster its vertices away: doing so
                // can close a visible hole or collapse a thin tunnel wall.
                vertRep[vi] = (uint32_t)vi;
                continue;
            }
            const glm::vec3& p = world.mesh.verts[vi].pos;
            glm::ivec3 key(
                (int)std::floor(p.x / cellSize + 0.5f),
                (int)std::floor(p.y / cellSize + 0.5f),
                (int)std::floor(p.z / cellSize + 0.5f));
            auto it = clusterRep.find(key);
            if (it == clusterRep.end())
            {
                clusterRep.emplace(key, (uint32_t)vi);
                vertRep[vi] = (uint32_t)vi;
            }
            else
            {
                vertRep[vi] = it->second;
            }
        }
    }
    else
    {
        for (size_t vi = 0; vi < world.mesh.verts.size(); ++vi)
            vertRep[vi] = (uint32_t)vi;
    }

    bool boundsSet = false;
    int skippedDegenerate = 0;
    int skippedNonFinite = 0;
    int skippedExtreme = 0;
    int skippedCollapsed = 0;
    constexpr float MAX_WORLD_EXTENT = kMaxWorldExtent;
    constexpr float MIN_TRI_AREA = 0.000001f;

    std::vector<uint32_t> vertexSolidIds(world.mesh.verts.size(), 0);
    std::vector<uint32_t> vertexOwner(world.mesh.verts.size(), 0);
    std::vector<uint8_t> vertexNoCollision(world.mesh.verts.size(), 0);
    const MapGLBAuthoredState& authoredState = MapGLBAuthoredState::instance();
    // Effective collision rule: a GLB node whose authored state is deleted or
    // collision=false must not collide, whether its mesh is a closed solid or
    // an open shell (open shells have solidId 0 and cannot be hidden through
    // solidIds). visible=false with collision=true stays an intentional
    // collision-only object.
    const auto effectiveCollision = [&](const MapGLBObject& object) {
        if (!object.collision)
            return false;
        const GLBObjectAuthoredV2* authored =
            authoredState.find(&world.mesh, object.id);
        if (authored && (authored->deleted || !authored->collision ||
                         authored->authoredCollisionHidden))
            return false;
        return true;
    };
    auto markNoCollision = [&](const MapGLBObject& object) {
        const size_t first = std::min(object.vertexFirst, world.mesh.verts.size());
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                      world.mesh.verts.size());
        for (size_t vi = first; vi < last; ++vi)
            vertexNoCollision[vi] = 1;
    };
    const auto classifyOwner = [&](const MapGLBObject& object,
                                   bool fromMeshObjects) {
        CollisionTriangleOwner owner;
        owner.nodeIndex = object.nodeIndex;
        owner.stableId = object.id;
        owner.name = object.name;
        const GLBObjectAuthoredV2* authored =
            authoredState.find(&world.mesh, object.id);
        owner.visible = !object.hidden &&
            (!authored || !authored->authoredHidden);
        owner.collision = true;
        if (fromMeshObjects)
        {
            owner.kind = CollisionOwnerKind::GlbObject;
            owner.source = world.mapAssetPath;
        }
        else if (object.id.rfind("block:chunk:", 0) == 0)
        {
            owner.kind = CollisionOwnerKind::ChunkPart;
            owner.source = "authored:chunk";
        }
        else if (object.id.rfind("block:", 0) == 0)
        {
            owner.kind = CollisionOwnerKind::AuthoredBlock;
            owner.source = "authored:block";
        }
        else if (authored && authored->clone)
        {
            owner.kind = CollisionOwnerKind::GlbClone;
            owner.source = world.mapAssetPath;
        }
        else
        {
            owner.kind = CollisionOwnerKind::Other;
            owner.source = world.mapAssetPath;
        }
        if ((owner.kind == CollisionOwnerKind::GlbObject ||
             owner.kind == CollisionOwnerKind::GlbClone) &&
            authored && authored->authoredHidden && !authored->deleted &&
            authored->collision)
            owner.kind = CollisionOwnerKind::CollisionOnly;
        return owner;
    };
    const auto assignObjectOwner = [&](const MapGLBObject& object,
                                       bool fromMeshObjects) {
        const size_t first = std::min(object.vertexFirst, world.mesh.verts.size());
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                      world.mesh.verts.size());
        if (first >= last)
            return;
        const uint32_t ownerIndex = world.collisionMesh.internOwner(
            classifyOwner(object, fromMeshObjects));
        for (size_t vi = first; vi < last; ++vi)
            vertexOwner[vi] = ownerIndex;
    };
    for (const MapGLBObject& object : world.mesh.objects)
    {
        if (!effectiveCollision(object))
            markNoCollision(object);
        else
            assignObjectOwner(object, true);
    }
    for (const MapGLBObject& object : world.authoredObjects)
    {
        if (!effectiveCollision(object))
            markNoCollision(object);
        else
            assignObjectOwner(object, false);
    }
    uint32_t nextSolidId = 1;
    const auto assignObjectRange = [&](MapGLBObject& object) {
        // Rebuilt meshes renumber solids, so stale ids from a previous build
        // must never alias a new object's solid id.
        object.collisionSolidId = 0;
        if (!effectiveCollision(object))
            return;
        const size_t first = std::min(object.vertexFirst, world.mesh.verts.size());
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                      world.mesh.verts.size());
        if (first >= last || (last - first) % 3 != 0)
            return;
        std::vector<CollisionTriangle> objectTriangles;
        objectTriangles.reserve((last - first) / 3);
        for (size_t ti = first; ti + 2 < last; ti += 3)
        {
            CollisionTriangle triangle;
            triangle.a = world.mesh.verts[ti + 0].pos;
            triangle.b = world.mesh.verts[ti + 1].pos;
            triangle.c = world.mesh.verts[ti + 2].pos;
            objectTriangles.push_back(triangle);
        }
        const bool booleanObject = isBooleanAuthoredObject(object);
        if (!booleanObject &&
            !isClosedSolidTriangleRange(objectTriangles, 0, objectTriangles.size()))
            return;
        const uint32_t solidId = booleanObject
            ? makeBooleanExactSolidId(nextSolidId++)
            : nextSolidId++;
        object.collisionSolidId = solidId;
        for (size_t vi = first; vi < last; ++vi)
            vertexSolidIds[vi] = solidId;
    };
    for (MapGLBObject& object : world.mesh.objects)
        assignObjectRange(object);
    for (MapGLBObject& object : world.authoredObjects)
        assignObjectRange(object);

    for (size_t i = 0; i + 2 < world.mesh.verts.size(); i += 3)
    {
        if (vertexNoCollision[i] || vertexNoCollision[i + 1] ||
            vertexNoCollision[i + 2])
            continue;
        const uint32_t ra = (vertexExactCollision[i + 0] ||
                             vertexExactCollision[i + 1] ||
                             vertexExactCollision[i + 2])
            ? static_cast<uint32_t>(i + 0) : vertRep[i + 0];
        const uint32_t rb = (vertexExactCollision[i + 0] ||
                             vertexExactCollision[i + 1] ||
                             vertexExactCollision[i + 2])
            ? static_cast<uint32_t>(i + 1) : vertRep[i + 1];
        const uint32_t rc = (vertexExactCollision[i + 0] ||
                             vertexExactCollision[i + 1] ||
                             vertexExactCollision[i + 2])
            ? static_cast<uint32_t>(i + 2) : vertRep[i + 2];
        if (ra == rb || rb == rc || ra == rc)
        {
            ++skippedCollapsed;
            continue;
        }
        CollisionTriangle tri;
        tri.a = world.mesh.verts[ra].pos;
        tri.b = world.mesh.verts[rb].pos;
        tri.c = world.mesh.verts[rc].pos;

        if (!std::isfinite(tri.a.x) || !std::isfinite(tri.a.y) || !std::isfinite(tri.a.z) ||
            !std::isfinite(tri.b.x) || !std::isfinite(tri.b.y) || !std::isfinite(tri.b.z) ||
            !std::isfinite(tri.c.x) || !std::isfinite(tri.c.y) || !std::isfinite(tri.c.z))
        {
            ++skippedNonFinite;
            continue;
        }

        glm::vec3 triMin = glm::min(glm::min(tri.a, tri.b), tri.c);
        glm::vec3 triMax = glm::max(glm::max(tri.a, tri.b), tri.c);
        if (glm::any(glm::lessThan(triMin, glm::vec3(-MAX_WORLD_EXTENT))) ||
            glm::any(glm::greaterThan(triMax, glm::vec3(MAX_WORLD_EXTENT))))
        {
            ++skippedExtreme;
            continue;
        }

        glm::vec3 n = glm::cross(tri.b - tri.a, tri.c - tri.a);
        float nLen = glm::length(n);
        if (nLen < MIN_TRI_AREA)
        {
            ++skippedDegenerate;
            continue;
        }
        tri.normal = n / nLen;

        uint32_t solidId = 0;
        if (vertexSolidIds[i] != 0 &&
            vertexSolidIds[i] == vertexSolidIds[i + 1] &&
            vertexSolidIds[i] == vertexSolidIds[i + 2])
            solidId = vertexSolidIds[i];

        uint32_t ownerIndex = vertexOwner[i];
        if (vertexOwner[i + 1] != ownerIndex ||
            vertexOwner[i + 2] != ownerIndex)
            ownerIndex = vertexOwner[i] != 0 ? vertexOwner[i]
                : (vertexOwner[i + 1] != 0 ? vertexOwner[i + 1]
                                           : vertexOwner[i + 2]);

        world.collisionMesh.triangles.push_back(tri);
        world.collisionMesh.solidIds.push_back(solidId);
        world.collisionMesh.triangleOwner.push_back(ownerIndex);

        if (!boundsSet)
        {
            world.collisionMesh.boundsMin = triMin;
            world.collisionMesh.boundsMax = triMax;
            boundsSet = true;
        }
        else
        {
            world.collisionMesh.boundsMin = glm::min(world.collisionMesh.boundsMin, triMin);
            world.collisionMesh.boundsMax = glm::max(world.collisionMesh.boundsMax, triMax);
        }
    }

    printf(
        "[WORLD GLB COLLISION] triangles=%zu bounds min=(%.2f %.2f %.2f) max=(%.2f %.2f %.2f)"
        " skipped: degenerate=%d nonFinite=%d extreme=%d collapsed=%d cellSize=%.2f\n",
        world.collisionMesh.triangles.size(),
        world.collisionMesh.boundsMin.x,
        world.collisionMesh.boundsMin.y,
        world.collisionMesh.boundsMin.z,
        world.collisionMesh.boundsMax.x,
        world.collisionMesh.boundsMax.y,
        world.collisionMesh.boundsMax.z,
        skippedDegenerate, skippedNonFinite, skippedExtreme, skippedCollapsed, cellSize
    );

    glm::vec3 size = world.collisionMesh.boundsMax - world.collisionMesh.boundsMin;
    if (glm::any(glm::greaterThan(size, glm::vec3(MAX_WORLD_EXTENT * 0.5f))))
    {
        printf("[WORLD GLB WARNING] Suspiciously large collision bounds size=(%.1f %.1f %.1f) — "
               "may contain extreme triangles\n",
               size.x, size.y, size.z);
    }

    // A rebuild must preserve active map-node hiding. The render hidden flag is
    // the source of truth; the collision solid id maps it to the rebuilt mesh.
    world.collisionMesh.hidden.assign(world.collisionMesh.triangles.size(), 0);
    for (const MapGLBObject& object : world.mesh.objects)
    {
        const GLBObjectAuthoredV2* authored =
            MapGLBAuthoredState::instance().find(&world.mesh, object.id);
        if ((!object.hidden && (!authored || !authored->authoredCollisionHidden)) ||
            object.collisionSolidId == 0)
            continue;
        for (size_t i = 0; i < world.collisionMesh.solidIds.size(); ++i)
            if (world.collisionMesh.solidIds[i] == object.collisionSolidId)
                world.collisionMesh.hidden[i] = 1;
    }
}

namespace {

void rebuildCollisionTriangleCaches(World& world)
{
    const size_t count = world.collisionMesh.triangles.size();
    world.collisionMesh.triangleAABBs.resize(count);
    world.collisionMesh.triangleOBBs.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const CollisionTriangle& tri = world.collisionMesh.triangles[i];
        const glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
        const glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
        world.collisionMesh.triangleAABBs[i] = AABB{mn, mx};
        CollisionTriangleOBB obb;
        obb.origin = tri.a;
        const glm::vec3 uRaw = tri.b - tri.a;
        const glm::vec3 nRaw = glm::cross(tri.b - tri.a, tri.c - tri.a);
        const float uLen = glm::length(uRaw);
        const float nLen = glm::length(nRaw);
        if (uLen > 1e-6f && nLen > 1e-6f) {
            obb.axisU = uRaw / uLen;
            obb.axisN = nRaw / nLen;
            obb.axisV = glm::normalize(glm::cross(obb.axisN, obb.axisU));
            obb.localMin = glm::vec3(std::numeric_limits<float>::max());
            obb.localMax = glm::vec3(std::numeric_limits<float>::lowest());
            for (const glm::vec3& p : {tri.a, tri.b, tri.c}) {
                const glm::vec3 d = p - obb.origin;
                const glm::vec3 q(glm::dot(d, obb.axisU),
                                  glm::dot(d, obb.axisV),
                                  glm::dot(d, obb.axisN));
                obb.localMin = glm::min(obb.localMin, q);
                obb.localMax = glm::max(obb.localMax, q);
            }
            obb.valid = true;
        }
        world.collisionMesh.triangleOBBs[i] = obb;
    }
    if (count == 0) {
        world.collisionMesh.boundsMin = glm::vec3(0.0f);
        world.collisionMesh.boundsMax = glm::vec3(0.0f);
        return;
    }
    world.collisionMesh.boundsMin = glm::vec3(std::numeric_limits<float>::max());
    world.collisionMesh.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
    for (const AABB& bounds : world.collisionMesh.triangleAABBs) {
        world.collisionMesh.boundsMin = glm::min(world.collisionMesh.boundsMin, bounds.min);
        world.collisionMesh.boundsMax = glm::max(world.collisionMesh.boundsMax, bounds.max);
    }
}

bool boxOverlaps(const AABB& a, const AABB& b)
{
    return a.min.x <= b.max.x && a.max.x >= b.min.x &&
           a.min.y <= b.max.y && a.max.y >= b.min.y &&
           a.min.z <= b.max.z && a.max.z >= b.min.z;
}

} // namespace

bool updateCollisionForMovedObject(World& world, const AABB& oldBounds,
                                   const AABB& newBounds)
{
    const auto started = std::chrono::steady_clock::now();
    const size_t previousTriangles = world.collisionMesh.triangles.size();
    buildCollisionMeshFromRenderMesh(world);
    if (world.collisionMesh.triangles.empty() ||
        world.collisionMesh.triangles.size() != previousTriangles) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "map-editor.collision-refresh", "map-editor",
            "collision refresh deferred after object move", 0,
            {{"incremental", false}, {"deferred", true},
             {"triangles", world.collisionMesh.triangles.size()},
             {"duration_ms", std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - started).count()}});
        return false;
    }
    rebuildCollisionTriangleCaches(world);

    std::unordered_set<glm::ivec3, IVec3Hash> affected;
    auto addBoundsChunks = [&](const AABB& bounds) {
        const glm::ivec3 c0 = collisionChunkCoord(bounds.min, world.collisionChunkSize);
        const glm::ivec3 c1 = collisionChunkCoord(bounds.max, world.collisionChunkSize);
        for (int x = c0.x; x <= c1.x; ++x)
        for (int y = c0.y; y <= c1.y; ++y)
        for (int z = c0.z; z <= c1.z; ++z)
            affected.insert(glm::ivec3(x, y, z));
    };
    auto boundsChunkCount = [&](const AABB& bounds) {
        const glm::ivec3 c0 = collisionChunkCoord(bounds.min, world.collisionChunkSize);
        const glm::ivec3 c1 = collisionChunkCoord(bounds.max, world.collisionChunkSize);
        return (int64_t)(c1.x - c0.x + 1) * (c1.y - c0.y + 1) * (c1.z - c0.z + 1);
    };
    constexpr int64_t kMaxIncrementalCandidateChunks = 4096;
    if (boundsChunkCount(oldBounds) > kMaxIncrementalCandidateChunks ||
        boundsChunkCount(newBounds) > kMaxIncrementalCandidateChunks) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "map-editor.collision-refresh", "map-editor",
            "collision refresh deferred for map-spanning object", 0,
            {{"incremental", false}, {"deferred", true},
             {"duration_ms", std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - started).count()}});
        return false;
    }

    addBoundsChunks(oldBounds);
    addBoundsChunks(newBounds);

    // A large or map-spanning node can touch thousands of chunks. The set
    // maintenance would then cost more than one full chunk rebuild, so bail to
    // the bounded full path.
    constexpr size_t kMaxIncrementalChunks = 512;
    if (affected.size() > kMaxIncrementalChunks) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "map-editor.collision-refresh", "map-editor",
            "collision refresh deferred for large affected chunk set", 0,
            {{"incremental", false}, {"deferred", true},
             {"affected_chunks", affected.size()},
             {"duration_ms", std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - started).count()}});
        return false;
    }

    if (!world.collisionLargeTriangles.empty()) {
        for (int index : world.collisionLargeTriangles) {
            if (index < 0 || index >= (int)world.collisionMesh.triangleAABBs.size())
                continue;
            const AABB& bounds = world.collisionMesh.triangleAABBs[(size_t)index];
            if (boxOverlaps(bounds, oldBounds) || boxOverlaps(bounds, newBounds)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance, StructuredLevel::Important,
                    "map-editor.collision-refresh", "map-editor",
                    "collision refresh deferred for large triangle", 0,
                    {{"incremental", false}, {"deferred", true},
                     {"duration_ms", std::chrono::duration<double, std::milli>(
                         std::chrono::steady_clock::now() - started).count()}});
                return false;
            }
        }
    }

    for (const glm::ivec3& coord : affected)
        world.collisionChunks.erase(coord);

    for (size_t i = 0; i < world.collisionMesh.triangles.size(); ++i) {
        const AABB& bounds = world.collisionMesh.triangleAABBs[i];
        const glm::ivec3 c0 = collisionChunkCoord(bounds.min, world.collisionChunkSize);
        const glm::ivec3 c1 = collisionChunkCoord(bounds.max, world.collisionChunkSize);
        const int64_t touched = (int64_t)(c1.x - c0.x + 1) *
            (c1.y - c0.y + 1) * (c1.z - c0.z + 1);
        if (touched > kMaxChunksPerTriangle)
            continue;
        for (int x = c0.x; x <= c1.x; ++x)
        for (int y = c0.y; y <= c1.y; ++y)
        for (int z = c0.z; z <= c1.z; ++z) {
            const glm::ivec3 coord(x, y, z);
            if (affected.count(coord) != 0)
                world.collisionChunks[coord].push_back((int)i);
        }
    }

    world.collisionTree.clear();
    std::vector<int> allTriangleIds(world.collisionMesh.triangles.size());
    for (size_t i = 0; i < allTriangleIds.size(); ++i)
        allTriangleIds[i] = (int)i;
    world.collisionTree.build(allTriangleIds, world.collisionMesh.triangleAABBs);
    // Sub-grids are an optional second-level optimization; invalidate them
    // rather than rebuilding every chunk on a single-object edit.
    world.collisionSubGrids.clear();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "map-editor.collision-refresh", "map-editor",
        "incremental collision refresh after object move", 0,
        {{"incremental", true},
         {"affected_chunks", affected.size()},
         {"triangles", world.collisionMesh.triangles.size()},
         {"duration_ms", std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now() - started).count()}});
    return true;
}
void buildSmoothSeamTopology(World& world)
{
    CollisionMeshCache& mesh = world.collisionMesh;
    const size_t triangleCount = mesh.triangles.size();
    mesh.smoothEdgeIndex.assign(triangleCount * 3, -1);
    mesh.smoothVertexIndex.assign(triangleCount * 3, -1);
    mesh.smoothEdges.clear();
    mesh.smoothVertices.clear();
    if (triangleCount == 0)
        return;

    std::vector<std::array<int, 3>> triangleVerts(triangleCount);
    std::unordered_map<glm::ivec3, uint32_t, IVec3Hash> vertexIds;
    std::vector<glm::vec3> uniqueVertices;
    vertexIds.reserve(triangleCount * 2);
    uniqueVertices.reserve(triangleCount * 2);

    const auto vertexId = [&](const glm::vec3& p) {
        const glm::ivec3 key(
            (int)std::lround(p.x * 4096.0f),
            (int)std::lround(p.y * 4096.0f),
            (int)std::lround(p.z * 4096.0f));
        auto found = vertexIds.find(key);
        if (found != vertexIds.end())
            return found->second;
        const uint32_t id = static_cast<uint32_t>(uniqueVertices.size());
        uniqueVertices.push_back(p);
        vertexIds.emplace(key, id);
        return id;
    };

    std::unordered_map<uint64_t, std::array<int, 4>> edges;
    edges.reserve(triangleCount * 3);
    std::unordered_map<uint32_t, std::vector<int>> vertexTriangles;
    vertexTriangles.reserve(uniqueVertices.size());

    for (size_t i = 0; i < triangleCount; ++i)
    {
        const CollisionTriangle& triangle = mesh.triangles[i];
        const uint32_t ia = vertexId(triangle.a);
        const uint32_t ib = vertexId(triangle.b);
        const uint32_t ic = vertexId(triangle.c);
        triangleVerts[i] = {static_cast<int>(ia), static_cast<int>(ib),
                            static_cast<int>(ic)};
        if (ia == ib || ib == ic || ia == ic)
            continue;

        const uint32_t ids[3] = {ia, ib, ic};
        for (int edge = 0; edge < 3; ++edge)
        {
            const uint32_t from = ids[edge];
            const uint32_t to = ids[(edge + 1) % 3];
            const uint64_t key =
                (static_cast<uint64_t>(std::min(from, to)) << 32) |
                std::max(from, to);
            auto found = edges.find(key);
            if (found == edges.end())
            {
                edges.emplace(key, std::array<int, 4>{static_cast<int>(i), edge, -1, -1});
            }
            else if (found->second[2] < 0 && found->second[2] != -2)
            {
                found->second[2] = static_cast<int>(i);
                found->second[3] = edge;
            }
            else
            {
                found->second[2] = -2;
            }
        }

        vertexTriangles[ia].push_back(static_cast<int>(i));
        vertexTriangles[ib].push_back(static_cast<int>(i));
        vertexTriangles[ic].push_back(static_cast<int>(i));
    }

    mesh.smoothEdges.reserve(edges.size());
    for (const auto& entry : edges)
    {
        const std::array<int, 4>& value = entry.second;
        if (value[2] < 0 || value[3] < 0)
            continue;
        CollisionSmoothEdge smooth;
        smooth.triangleA = value[0];
        smooth.edgeA = value[1];
        smooth.triangleB = value[2];
        smooth.edgeB = value[3];
        smooth.normalA = normalizedCollisionNormal(mesh.triangles[value[0]]);
        smooth.normalB = normalizedCollisionNormal(mesh.triangles[value[2]]);
        if (glm::length(smooth.normalA) < 0.5f || glm::length(smooth.normalB) < 0.5f)
            continue;
        const int index = static_cast<int>(mesh.smoothEdges.size());
        mesh.smoothEdges.push_back(smooth);
        mesh.smoothEdgeIndex[static_cast<size_t>(value[0]) * 3 + value[1]] = index;
        mesh.smoothEdgeIndex[static_cast<size_t>(value[2]) * 3 + value[3]] = index;
    }

    mesh.smoothVertices.resize(uniqueVertices.size());
    for (const auto& entry : vertexTriangles)
    {
        const uint32_t vertex = entry.first;
        if (vertex >= mesh.smoothVertices.size() || entry.second.empty())
            continue;
        glm::vec3 sum(0.0f);
        std::vector<glm::vec3> normals;
        normals.reserve(entry.second.size());
        for (int triangleIndex : entry.second)
        {
            const glm::vec3 normal = normalizedCollisionNormal(mesh.triangles[triangleIndex]);
            if (glm::length(normal) < 0.5f)
                continue;
            normals.push_back(normal);
            sum += normal;
        }
        if (normals.empty())
            continue;
        const glm::vec3 average = glm::normalize(sum);
        float minAlignment = 1.0f;
        for (const glm::vec3& normal : normals)
            minAlignment = std::min(minAlignment, glm::dot(average, normal));
        mesh.smoothVertices[vertex].normal = average;
        mesh.smoothVertices[vertex].minAlignment = minAlignment;
        for (int triangleIndex : entry.second)
        {
            for (int edge = 0; edge < 3; ++edge)
            {
                if (triangleVerts[triangleIndex][edge] == static_cast<int>(vertex))
                {
                    mesh.smoothVertexIndex[static_cast<size_t>(triangleIndex) * 3 + edge] =
                        static_cast<int>(vertex);
                    break;
                }
            }
        }
    }
}

void rebuildCollisionSolidBounds(CollisionMeshCache& mesh)
{
    mesh.solidBounds.clear();
    mesh.solidInteriorSolid.clear();
    if (mesh.solidIds.size() != mesh.triangles.size())
        return;
    for (size_t i = 0; i < mesh.triangles.size(); ++i)
    {
        const uint32_t id = mesh.solidIds[i];
        if (id == 0 || id == kRemovedCollisionSolidId)
            continue;
        const CollisionTriangle& tri = mesh.triangles[i];
        const glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
        const glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
        auto it = mesh.solidBounds.find(id);
        if (it == mesh.solidBounds.end())
            mesh.solidBounds.emplace(id, AABB{mn, mx});
        else
        {
            it->second.min = glm::min(it->second.min, mn);
            it->second.max = glm::max(it->second.max, mx);
        }
    }
    // Outward-facing closed solids enclose their interior. Enclosing room
    // shells have inward normals; testing parity against them would classify
    // the entire playable room as solid.
    //
    // The AABB-center dot heuristic fails for concave Boolean results: when a
    // cutter hollows the center of the bounds, the cavity faces point toward
    // that center and flip the classification even though the mesh is a valid
    // outward-wound solid. Boolean exact solids therefore use signed volume,
    // which is translation-invariant and keeps its sign for concave shapes.
    std::unordered_map<uint32_t, float> orientation;
    std::unordered_map<uint32_t, double> booleanVolume;
    for (size_t i = 0; i < mesh.triangles.size(); ++i)
    {
        const uint32_t id = mesh.solidIds[i];
        if (id == 0 || id == kRemovedCollisionSolidId)
            continue;
        auto boundsIt = mesh.solidBounds.find(id);
        if (boundsIt == mesh.solidBounds.end())
            continue;
        const glm::vec3 center =
            (boundsIt->second.min + boundsIt->second.max) * 0.5f;
        if (isBooleanExactSolidId(id))
        {
            const glm::vec3 a = mesh.triangles[i].a - center;
            const glm::vec3 b = mesh.triangles[i].b - center;
            const glm::vec3 c = mesh.triangles[i].c - center;
            booleanVolume[id] +=
                static_cast<double>(glm::dot(a, glm::cross(b, c))) / 6.0;
        }
        else
        {
            orientation[id] += glm::dot(mesh.triangles[i].normal,
                                       mesh.triangles[i].a - center);
        }
    }
    for (const auto& entry : mesh.solidBounds)
    {
        bool interior = false;
        if (isBooleanExactSolidId(entry.first))
        {
            auto volume = booleanVolume.find(entry.first);
            interior = volume != booleanVolume.end() && volume->second > 0.0;
        }
        else
        {
            auto sum = orientation.find(entry.first);
            interior = sum != orientation.end() && sum->second > 0.0f;
        }
        mesh.solidInteriorSolid[entry.first] = interior;
    }
}

void buildCollisionTrianglePrimitive(const CollisionTriangle& triangle,
                                     AABB& outBounds,
                                     CollisionTriangleOBB& outObb)
{
    outBounds.min = glm::min(glm::min(triangle.a, triangle.b), triangle.c);
    outBounds.max = glm::max(glm::max(triangle.a, triangle.b), triangle.c);
    outObb = CollisionTriangleOBB{};
    outObb.origin = triangle.a;
    const glm::vec3 uRaw = triangle.b - triangle.a;
    const glm::vec3 nRaw = glm::cross(triangle.b - triangle.a,
                                      triangle.c - triangle.a);
    const float uLen = glm::length(uRaw);
    const float nLen = glm::length(nRaw);
    if (uLen <= 1e-6f || nLen <= 1e-6f)
        return;
    outObb.axisU = uRaw / uLen;
    outObb.axisN = nRaw / nLen;
    outObb.axisV = glm::normalize(glm::cross(outObb.axisN, outObb.axisU));
    outObb.localMin = glm::vec3(std::numeric_limits<float>::max());
    outObb.localMax = glm::vec3(std::numeric_limits<float>::lowest());
    for (const glm::vec3& point : {triangle.a, triangle.b, triangle.c})
    {
        const glm::vec3 delta = point - outObb.origin;
        const glm::vec3 local(glm::dot(delta, outObb.axisU),
                              glm::dot(delta, outObb.axisV),
                              glm::dot(delta, outObb.axisN));
        outObb.localMin = glm::min(outObb.localMin, local);
        outObb.localMax = glm::max(outObb.localMax, local);
    }
    outObb.valid = true;
}

void buildCollisionChunks(World& world, MapLoadMetrics* metrics)
{
    buildSmoothSeamTopology(world);
    rebuildCollisionSolidBounds(world.collisionMesh);
    world.collisionMesh.normalizeOwnerMetadata(
        world.collisionMesh.triangles.size());
    world.collisionChunks.clear();
    world.collisionLargeTriangles.clear();
    world.streamedCollisionTree.clear();
    world.collisionMesh.streamedTailTriangles = 0;
    world.collisionMesh.streamedTailSolidIds = 0;
    world.collisionMesh.streamedChunkCount = 0;
    world.collisionMesh.streamedRevision = 0;

    // Cache per-triangle bounds once. The actor narrowphase and broadphase
    // overlap filters read these instead of recomputing makeTriangleAABB for
    // every candidate/actor-triangle pair.
    world.collisionMesh.triangleAABBs.resize(world.collisionMesh.triangles.size());
    world.collisionMesh.triangleOBBs.resize(world.collisionMesh.triangles.size());

    uint64_t totalRefs = 0;
    uint64_t maxChunks = 0;
    double maxBounds = 0;
    int largeTriCount = 0;

    for (int i = 0; i < (int)world.collisionMesh.triangles.size(); ++i)
    {
        const CollisionTriangle& tri = world.collisionMesh.triangles[i];
        AABB triBounds;
        CollisionTriangleOBB obb;
        buildCollisionTrianglePrimitive(tri, triBounds, obb);
        world.collisionMesh.triangleAABBs[i] = triBounds;
        world.collisionMesh.triangleOBBs[i] = obb;
        const glm::vec3 mn = triBounds.min;
        const glm::vec3 mx = triBounds.max;
        glm::ivec3 c0 = collisionChunkCoord(mn, world.collisionChunkSize);
        glm::ivec3 c1 = collisionChunkCoord(mx, world.collisionChunkSize);

        int chunksX = c1.x - c0.x + 1;
        int chunksY = c1.y - c0.y + 1;
        int chunksZ = c1.z - c0.z + 1;
        int64_t chunksTouched = (int64_t)chunksX * chunksY * chunksZ;

        glm::vec3 triSize = mx - mn;
        double maxDim = std::max({(double)triSize.x, (double)triSize.y, (double)triSize.z});
        if (maxDim > maxBounds) maxBounds = maxDim;

        if (chunksTouched > kMaxChunksPerTriangle)
        {
            world.collisionLargeTriangles.push_back(i);
            ++largeTriCount;
            continue;
        }

        totalRefs += chunksTouched;
        if ((uint64_t)chunksTouched > maxChunks) maxChunks = chunksTouched;

        for (int x = c0.x; x <= c1.x; ++x)
        for (int y = c0.y; y <= c1.y; ++y)
        for (int z = c0.z; z <= c1.z; ++z)
            world.collisionChunks[glm::ivec3(x, y, z)].push_back(i);
    }

    if (largeTriCount > 0)
        printf("[WORLD GLB COLLISION WARNING] %d large triangles moved to collisionLargeTriangles (each exceeds %d chunks)\n",
               largeTriCount, kMaxChunksPerTriangle);

    // Build a coarse grid for large triangles so fallback broadphase queries only
    // test the ones near them instead of re-scanning every large triangle every
    // query. Triangles whose span exceeds the coarse cap are not indexed here;
    // they are covered by the persistent collisionTree, which is the primary
    // broadphase path.
    world.collisionLargeChunks.clear();
    if (!world.collisionLargeTriangles.empty())
    {
        const float coarseSize = world.collisionChunkSize * 4.0f;
        constexpr int MAX_COARSE_CHUNKS_PER_TRIANGLE = 1024;
        for (int triIndex : world.collisionLargeTriangles)
        {
            const CollisionTriangle& tri = world.collisionMesh.triangles[triIndex];
            glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
            glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
            glm::ivec3 c0((int)std::floor(mn.x / coarseSize),
                          (int)std::floor(mn.y / coarseSize),
                          (int)std::floor(mn.z / coarseSize));
            glm::ivec3 c1((int)std::floor(mx.x / coarseSize),
                          (int)std::floor(mx.y / coarseSize),
                          (int)std::floor(mx.z / coarseSize));
            int64_t coarseCells =
                (int64_t)(c1.x - c0.x + 1) * (c1.y - c0.y + 1) * (c1.z - c0.z + 1);
            if (coarseCells > MAX_COARSE_CHUNKS_PER_TRIANGLE)
                continue;
            for (int x = c0.x; x <= c1.x; ++x)
            for (int y = c0.y; y <= c1.y; ++y)
            for (int z = c0.z; z <= c1.z; ++z)
                world.collisionLargeChunks[glm::ivec3(x, y, z)].push_back(triIndex);
        }
        printf("[WORLD GLB COLLISION] large-tri grid: coarseSize=%.1f cells=%zu\n",
               coarseSize, world.collisionLargeChunks.size());
    }

    // Persistent static broadphase over EVERY collision triangle. This replaces
    // the old always-large scan: very large triangles live in the tree and are
    // only returned when their own AABB overlaps the query.
    world.collisionTree.clear();
    if (!world.collisionMesh.triangles.empty() &&
        world.collisionMesh.triangleAABBs.size() == world.collisionMesh.triangles.size())
    {
        std::vector<int> allTriangleIds(world.collisionMesh.triangles.size());
        for (size_t i = 0; i < allTriangleIds.size(); ++i)
            allTriangleIds[i] = (int)i;
        world.collisionTree.build(allTriangleIds, world.collisionMesh.triangleAABBs);
    }

    world.collisionMesh.boundsMin = glm::vec3(0.0f);
    world.collisionMesh.boundsMax = glm::vec3(0.0f);
    if (!world.collisionMesh.triangleAABBs.empty())
    {
        world.collisionMesh.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        world.collisionMesh.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        for (const AABB& bounds : world.collisionMesh.triangleAABBs)
        {
            world.collisionMesh.boundsMin = glm::min(world.collisionMesh.boundsMin, bounds.min);
            world.collisionMesh.boundsMax = glm::max(world.collisionMesh.boundsMax, bounds.max);
        }
    }

    printf("[WORLD GLB COLLISION] chunks=%zu chunkSize=%.2f totalRefs=%llu maxChunksPerTri=%llu maxBounds=%.1f largeTris=%d treeNodes=%zu\n",
           world.collisionChunks.size(), world.collisionChunkSize,
           (unsigned long long)totalRefs, (unsigned long long)maxChunks, maxBounds, largeTriCount,
           world.collisionTree.nodes.size());

    buildCollisionSubGrids(world);

    if (metrics) {
        metrics->totalTriangleToChunkRefs = totalRefs;
        metrics->maxChunksTouchedByOneTriangle = maxChunks;
        metrics->maxTriangleBoundsSize = maxBounds;
    }
}

// Second-level sub-grid: divide each chunk into SUBDIV^3 sub-cells so broadphase
// queries near dense geometry (spheres, text, houses) only test the sub-cells
// their AABB touches instead of every triangle in the whole 6-unit chunk.
void buildCollisionSubGrids(World& world)
{
    world.collisionSubGrids.clear();
    constexpr int SUBDIV = 4;
    if (world.collisionChunkSize <= 0.001f || world.collisionChunks.empty())
        return;

    const float subSize = world.collisionChunkSize / (float)SUBDIV;
    uint64_t totalSubRefs = 0;
    for (const auto& kv : world.collisionChunks)
    {
        const glm::ivec3 chunkCoord = kv.first;
        const glm::vec3 chunkMin = glm::vec3(chunkCoord) * world.collisionChunkSize;
        CollisionSubGrid sub;
        sub.subSize = subSize;
        for (int triIndex : kv.second)
        {
            if (triIndex < 0 || triIndex >= (int)world.collisionMesh.triangles.size())
                continue;
            const CollisionTriangle& tri = world.collisionMesh.triangles[triIndex];
            glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
            glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
            glm::ivec3 s0((int)std::floor((mn.x - chunkMin.x) / subSize),
                          (int)std::floor((mn.y - chunkMin.y) / subSize),
                          (int)std::floor((mn.z - chunkMin.z) / subSize));
            glm::ivec3 s1((int)std::floor((mx.x - chunkMin.x) / subSize),
                          (int)std::floor((mx.y - chunkMin.y) / subSize),
                          (int)std::floor((mx.z - chunkMin.z) / subSize));
            s0 = glm::clamp(s0, glm::ivec3(0), glm::ivec3(SUBDIV - 1));
            s1 = glm::clamp(s1, glm::ivec3(0), glm::ivec3(SUBDIV - 1));
            for (int x = s0.x; x <= s1.x; ++x)
            for (int y = s0.y; y <= s1.y; ++y)
            for (int z = s0.z; z <= s1.z; ++z)
            {
                sub.cells[glm::ivec3(x, y, z)].push_back(triIndex);
                ++totalSubRefs;
            }
        }
        world.collisionSubGrids[chunkCoord] = std::move(sub);
    }
    printf("[WORLD GLB COLLISION] subgrids=%zu subdiv=%d subSize=%.2f totalSubRefs=%llu\n",
           world.collisionSubGrids.size(), SUBDIV, subSize,
           (unsigned long long)totalSubRefs);
}

// Re-decimate the collision proxy from the render mesh with the current
// CollisionLodConfig settings and rebuild the broadphase. Used by live hot-reload
// so the cell size can change in-game without restarting.
void redecimateCollision(World& world)
{
    if (world.mesh.verts.empty())
        return;

    buildCollisionMeshFromRenderMesh(world);
    if (CollisionLodConfig::instance().staticSolidUnion())
        unionStaticSolidGroups(
            world.collisionMesh.triangles, world.collisionMesh.solidIds,
            CollisionLodConfig::instance().staticSolidUnionMaxTriangles(),
            nullptr,
            CollisionLodConfig::instance().staticSolidUnionMaxSolids(),
            &world.collisionMesh.triangleOwner);
    if (CollisionLodConfig::instance().staticFaceRemoval())
        removeFullyCoveredStaticTriangles(
            world.collisionMesh.triangles, world.collisionMesh.solidIds,
            nullptr, &world.collisionMesh.triangleOwner);
    buildCollisionChunks(world, nullptr);

    printf("[COLLISION LOD] re-decimated collision revision=%u cellSize=%.2f tris=%zu\n",
           CollisionLodConfig::instance().revision(),
           CollisionLodConfig::instance().cellSize(),
           world.collisionMesh.triangles.size());
}

// Decimate a triangle list by vertex clustering (in place). Mirrors the render-mesh
// decimation for server / NPC collision worlds that have no render mesh.
void decimateCollisionTriangleList(std::vector<CollisionTriangle>& tris, float cellSize,
                                   std::vector<uint32_t>* solidIds)
{
    if (cellSize <= 0.001f || tris.empty())
        return;

    const bool carrySolidIds =
        solidIds && solidIds->size() == tris.size();
    if (solidIds && !carrySolidIds)
        solidIds->clear();

    const auto exactTriangle = [&](size_t index) {
        return carrySolidIds && isBooleanExactSolidId((*solidIds)[index]);
    };
    std::vector<glm::vec3> pool;
    pool.reserve(tris.size() * 3);
    std::unordered_map<glm::ivec3, uint32_t, IVec3Hash> clusterRep;
    clusterRep.reserve(tris.size() * 3 / 2);
    std::vector<uint32_t> triVertRep(tris.size() * 3, 0);

    for (size_t ti = 0; ti < tris.size(); ++ti)
    {
        if (exactTriangle(ti))
            continue;
        const glm::vec3 verts[3] = {tris[ti].a, tris[ti].b, tris[ti].c};
        for (int k = 0; k < 3; ++k)
        {
            glm::ivec3 key(
                (int)std::floor(verts[k].x / cellSize + 0.5f),
                (int)std::floor(verts[k].y / cellSize + 0.5f),
                (int)std::floor(verts[k].z / cellSize + 0.5f));
            auto it = clusterRep.find(key);
            if (it == clusterRep.end())
            {
                const uint32_t idx = (uint32_t)pool.size();
                clusterRep.emplace(key, idx);
                pool.push_back(verts[k]);
                triVertRep[ti * 3 + k] = idx;
            }
            else
            {
                triVertRep[ti * 3 + k] = it->second;
            }
        }
    }

    std::vector<CollisionTriangle> out;
    out.reserve(tris.size());
    std::vector<uint32_t> outSolidIds;
    if (carrySolidIds)
        outSolidIds.reserve(tris.size());
    for (size_t ti = 0; ti < tris.size(); ++ti)
    {
        if (exactTriangle(ti))
        {
            // Boolean custom parts keep their full-fidelity baked boundary:
            // decimating them can close a real hole or erase a thin cut wall.
            out.push_back(tris[ti]);
            if (carrySolidIds)
                outSolidIds.push_back((*solidIds)[ti]);
            continue;
        }
        const uint32_t ra = triVertRep[ti * 3 + 0];
        const uint32_t rb = triVertRep[ti * 3 + 1];
        const uint32_t rc = triVertRep[ti * 3 + 2];
        if (ra == rb || rb == rc || ra == rc)
            continue;
        CollisionTriangle t;
        t.a = pool[ra];
        t.b = pool[rb];
        t.c = pool[rc];
        glm::vec3 n = glm::cross(t.b - t.a, t.c - t.a);
        float len = glm::length(n);
        if (len < 0.000001f)
            continue;
        t.normal = n / len;
        out.push_back(t);
        if (carrySolidIds)
            outSolidIds.push_back((*solidIds)[ti]);
    }
    tris = std::move(out);
    if (carrySolidIds)
        *solidIds = std::move(outSolidIds);
}
