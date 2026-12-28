#include "physics/collision-primitives.h"
#include "network/server-headless-world.h"
#include "physics/collision-constants.h"
#include "network/server.h"
#include "utils/path_utils.h"
#include "tinygltf/tiny_gltf.h"
#include "physics/movement/physics-collision-shared.h"
#include "impact/destructible-mesh-loader.h"
#include "map/map-loader-collision.h"
#include "map/map-static-union.h"
#include "config/collision-lod-config.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/map-geometry-api.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>

namespace MimitaNet {
namespace {

static char gTimestampBuf[64];

const unsigned char* accessorPtr(const tinygltf::Model& model, const tinygltf::Accessor& accessor)
{
    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    const tinygltf::Buffer& buffer = model.buffers[view.buffer];
    return buffer.data.data() + view.byteOffset + accessor.byteOffset;
}

size_t accessorStride(const tinygltf::Model& model, const tinygltf::Accessor& accessor)
{
    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    size_t stride = accessor.ByteStride(view);
    if (stride)
        return stride;
    return (size_t)tinygltf::GetComponentSizeInBytes(accessor.componentType) *
           (size_t)tinygltf::GetNumComponentsInType(accessor.type);
}

glm::vec3 readVec3(const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t index)
{
    const unsigned char* base = accessorPtr(model, accessor);
    const float* f = reinterpret_cast<const float*>(base + index * accessorStride(model, accessor));
    return {f[0], f[1], f[2]};
}

bool readIndex(const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t index, unsigned int& out)
{
    const unsigned char* base = accessorPtr(model, accessor);
    const unsigned char* p = base + index * accessorStride(model, accessor);
    switch (accessor.componentType)
    {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE: out = *reinterpret_cast<const unsigned char*>(p); return true;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: out = *reinterpret_cast<const unsigned short*>(p); return true;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT: out = *reinterpret_cast<const unsigned int*>(p); return true;
        default: return false;
    }
}

glm::mat4 nodeTransform(const tinygltf::Node& node)
{
    if (node.matrix.size() == 16)
    {
        glm::mat4 out(1.0f);
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r)
                out[c][r] = (float)node.matrix[c * 4 + r];
        return out;
    }

    glm::vec3 t(0.0f);
    if (node.translation.size() == 3)
        t = {(float)node.translation[0], (float)node.translation[1], (float)node.translation[2]};
    glm::quat q(1, 0, 0, 0);
    if (node.rotation.size() == 4)
        q = glm::quat((float)node.rotation[3], (float)node.rotation[0], (float)node.rotation[1], (float)node.rotation[2]);
    glm::vec3 s(1.0f);
    if (node.scale.size() == 3)
        s = {(float)node.scale[0], (float)node.scale[1], (float)node.scale[2]};
    return glm::translate(glm::mat4(1.0f), t) * glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), s);
}

void addTriangle(HeadlessWorld& world, glm::vec3 a, glm::vec3 b, glm::vec3 c)
{
    glm::vec3 n = glm::cross(b - a, c - a);
    float len = glm::length(n);
    if (len < 0.000001f)
        return;

    CollisionTriangle tri;
    tri.a = a;
    tri.b = b;
    tri.c = c;
    tri.normal = n / len;
    world.triangles.push_back(tri);

    glm::vec3 mn = glm::min(glm::min(a, b), c);
    glm::vec3 mx = glm::max(glm::max(a, b), c);
    if (world.triangles.size() == 1)
    {
        world.boundsMin = mn;
        world.boundsMax = mx;
    }
    else
    {
        world.boundsMin = glm::min(world.boundsMin, mn);
        world.boundsMax = glm::max(world.boundsMax, mx);
    }
}

void appendPrimitive(const tinygltf::Model& model, const tinygltf::Primitive& prim, const glm::mat4& transform, HeadlessWorld& world)
{
    if (prim.mode != TINYGLTF_MODE_TRIANGLES)
        return;
    auto posIt = prim.attributes.find("POSITION");
    if (posIt == prim.attributes.end())
        return;

    const tinygltf::Accessor& pos = model.accessors[posIt->second];
    if (pos.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT || pos.type != TINYGLTF_TYPE_VEC3 || pos.bufferView < 0)
        return;

    auto vertexAt = [&](unsigned int i) {
        return glm::vec3(transform * glm::vec4(readVec3(model, pos, i), 1.0f));
    };

    if (prim.indices >= 0)
    {
        const tinygltf::Accessor& idx = model.accessors[prim.indices];
        for (size_t i = 0; i + 2 < idx.count; i += 3)
        {
            unsigned int ia = 0, ib = 0, ic = 0;
            if (readIndex(model, idx, i + 0, ia) && readIndex(model, idx, i + 1, ib) && readIndex(model, idx, i + 2, ic) &&
                ia < pos.count && ib < pos.count && ic < pos.count)
                addTriangle(world, vertexAt(ia), vertexAt(ib), vertexAt(ic));
        }
    }
    else
    {
        for (size_t i = 0; i + 2 < pos.count; i += 3)
            addTriangle(world, vertexAt((unsigned)i), vertexAt((unsigned)i + 1), vertexAt((unsigned)i + 2));
    }
}

bool nodeRoutesToSky(int nodeIndex, const std::string& name)
{
    mimita_map_geometry::NodePolicyV1 policy{};
    policy.version = mimita_map_geometry::ABI_VERSION;
    policy.structSize = sizeof(policy);
    policy.nodeIndex = nodeIndex;
    policy.hasMesh = 1;
    std::snprintf(policy.name, sizeof(policy.name), "%s", name.c_str());
    if (ModuleHost::instance().mapGeometryNodePolicy(&policy) && policy.result)
        return policy.outInclude == 2u;
    return false;
}

void walkNode(const tinygltf::Model& model, int nodeIndex, const glm::mat4& parent, HeadlessWorld& world)
{
    if (nodeIndex < 0 || nodeIndex >= (int)model.nodes.size())
        return;
    const tinygltf::Node& node = model.nodes[nodeIndex];
    glm::mat4 transform = parent * nodeTransform(node);

    if (node.mesh >= 0 && node.mesh < (int)model.meshes.size() &&
        !nodeRoutesToSky(nodeIndex, node.name))
    {
        const size_t firstTriangle = world.triangles.size();
        for (const tinygltf::Primitive& prim : model.meshes[node.mesh].primitives)
            appendPrimitive(model, prim, transform, world);
        if (world.triangles.size() > firstTriangle)
        {
            const size_t count = world.triangles.size() - firstTriangle;
            HeadlessGLBObject object;
            object.id = "node:" + std::to_string(nodeIndex);
            object.nodeIndex = nodeIndex;
            object.name = node.name.empty() ? object.id : node.name;
            object.triangleFirst = firstTriangle;
            object.triangleCount = count;
            object.basePosition = glm::vec3(transform[3]);
            object.position = object.basePosition;
            object.boundsMin = glm::vec3(std::numeric_limits<float>::max());
            object.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
            for (size_t i = firstTriangle; i < firstTriangle + count; ++i)
            {
                const CollisionTriangle& tri = world.triangles[i];
                object.boundsMin = glm::min(object.boundsMin, glm::min(tri.a, glm::min(tri.b, tri.c)));
                object.boundsMax = glm::max(object.boundsMax, glm::max(tri.a, glm::max(tri.b, tri.c)));
            }
            world.glbObjects.push_back(std::move(object));
            if (isClosedSolidTriangleRange(
                    world.triangles, firstTriangle, world.triangles.size()))
            {
                const uint32_t solidId = world.nextSolidId++;
                world.glbObjects.back().solidId = solidId;
                world.solidIds.insert(world.solidIds.end(), count, solidId);
            }
            else
            {
                world.solidIds.insert(world.solidIds.end(), count, 0);
            }
        }
    }

    for (int child : node.children)
        walkNode(model, child, transform, world);
}

} // namespace

const char* serverTimestamp()
{
    time_t now = time(nullptr);
    struct tm* t = localtime(&now);
    snprintf(gTimestampBuf, sizeof(gTimestampBuf), "[%02d:%02d:%02d]",
             t->tm_hour, t->tm_min, t->tm_sec);
    return gTimestampBuf;
}

void finalizeHeadlessWorldCollision(HeadlessWorld& world,
                                    StaticUnionStats* unionStats,
                                    StaticUnionStats* removalStats)
{
    StaticUnionStats localUnion;
    StaticUnionStats localRemoval;
    StaticUnionStats& us = unionStats ? *unionStats : localUnion;
    StaticUnionStats& rs = removalStats ? *removalStats : localRemoval;
    world.destructionBaselineSolidIds.clear();
    world.activeDestructibleNodes.clear();
    world.rejectedDestructibleNodes.clear();
    world.lastDestructionMatchId = 0;
    world.lastNpcDestructionRevision = 0;

    decimateCollisionTriangleList(world.triangles,
                                  CollisionLodConfig::instance().cellSize(),
                                  &world.solidIds);
    if (CollisionLodConfig::instance().staticSolidUnion())
        unionStaticSolidGroups(
            world.triangles, world.solidIds,
            CollisionLodConfig::instance().staticSolidUnionMaxTriangles(),
            &us,
            CollisionLodConfig::instance().staticSolidUnionMaxSolids());
    if (CollisionLodConfig::instance().staticFaceRemoval())
        removeFullyCoveredStaticTriangles(world.triangles, world.solidIds, &rs);
    buildHeadlessCollisionChunks(world);
}

bool loadHeadlessWorld(const char* path, HeadlessWorld& world)
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string err;
    std::string warn;
    std::string resolved = resolveAssetPath(path);
    std::uint64_t sourceBytes = 0;
    {
        FILE* source = fopen(resolved.c_str(), "rb");
        if (source) {
            fseek(source, 0, SEEK_END);
            sourceBytes = static_cast<std::uint64_t>(ftell(source));
            fclose(source);
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.server-load-start", "server-map-load",
        sourceBytes > 0 ? "source_found" : "source_missing", 0,
        nlohmann::json{
            {"requested_path", path ? path : ""},
            {"resolved_path", resolved},
            {"source_exists", sourceBytes > 0},
            {"source_bytes", sourceBytes}},
        __FILE__, __LINE__, __FUNCTION__);
    bool ok = loader.LoadBinaryFromFile(&model, &err, &warn, resolved);
    if (!warn.empty()) printf("%s [SERVER WORLD WARNING] %s\n", serverTimestamp(), warn.c_str());
    if (!err.empty()) printf("%s [SERVER WORLD ERROR] %s\n", serverTimestamp(), err.c_str());
    if (!ok) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.server-load-failed", "server-map-load", "glb_parse_failed", 0,
            nlohmann::json{
                {"requested_path", path ? path : ""},
                {"resolved_path", resolved},
                {"source_exists", sourceBytes > 0},
                {"source_bytes", sourceBytes},
                {"error", err}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }

    world.triangles.clear();
    world.solidIds.clear();
    world.glbObjects.clear();
    world.spawnPoints.clear();
    world.authoredSpawnPointBaseCount = 0;
    world.authoredSpawnPointsApplied = false;
    world.connectedFlatGround = false;
    world.connectedFlatGroundZ = 0.0f;
    world.destructionBaselineSolidIds.clear();
    world.activeDestructibleNodes.clear();
    world.rejectedDestructibleNodes.clear();
    world.lastDestructionMatchId = 0;
    world.lastNpcDestructionRevision = 0;
    world.nextSolidId = 1;
    world.boundsMin = glm::vec3(0.0f);
    world.boundsMax = glm::vec3(0.0f);
    world.rawBaseValid = false;
    world.rawTriangles.clear();
    world.rawSolidIds.clear();
    world.rawGlbObjects.clear();
    world.rawSpawnPoints.clear();

    int sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
    if (sceneIndex >= 0 && sceneIndex < (int)model.scenes.size())
        for (int node : model.scenes[sceneIndex].nodes)
            walkNode(model, node, glm::mat4(1.0f), world);

    // Extract spawnpoints — recursive walk with full parent transform accumulation
    const auto spawnExtractStart = std::chrono::steady_clock::now();
    {
        std::function<void(int, glm::mat4)> walkForSpawns;
        walkForSpawns = [&](int nodeIndex, glm::mat4 parentXform) {
            if (nodeIndex < 0 || nodeIndex >= (int)model.nodes.size()) return;
            const tinygltf::Node& node = model.nodes[nodeIndex];
            glm::mat4 worldXform = parentXform * nodeTransform(node);

            std::string lowerName = node.name;
            std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
                [](unsigned char c) { return (char)std::tolower(c); });
            if (lowerName.find("spawn") != std::string::npos)
            {
                glm::vec3 pos = glm::vec3(worldXform[3]);
                if (std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z))
                {
                    ServerSpawnPoint sp;
                    sp.position = pos;
                    glm::vec3 forward = glm::normalize(glm::vec3(worldXform[1]));
                    sp.yaw = std::atan2(forward.y, forward.x);
                    sp.tag = node.name;
                    world.spawnPoints.push_back(sp);
                    printf("%s [SPAWNPOINT] node=\"%s\" position=(%.2f,%.2f,%.2f) yaw=%.1f\n",
                           serverTimestamp(), node.name.c_str(), pos.x, pos.y, pos.z,
                           glm::degrees(sp.yaw));
                }
            }
            for (int child : node.children)
                walkForSpawns(child, worldXform);
        };

        int sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
        if (sceneIndex >= 0 && sceneIndex < (int)model.scenes.size())
        {
            for (int node : model.scenes[sceneIndex].nodes)
                walkForSpawns(node, glm::mat4(1.0f));
        }
        else
        {
            // Fallback: walk all root-level nodes
            for (int i = 0; i < (int)model.nodes.size(); ++i)
                walkForSpawns(i, glm::mat4(1.0f));
        }
    }

    // Preserve the pristine GLB triangle/object ranges before collision LOD,
    // static union, or face removal rewrite and compact the triangle list.
    const double spawnExtractMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - spawnExtractStart).count();
    world.rawTriangles = world.triangles;
    world.rawSolidIds = world.solidIds;
    world.rawGlbObjects = world.glbObjects;
    world.rawSpawnPoints = world.spawnPoints;
    world.rawBoundsMin = world.boundsMin;
    world.rawBoundsMax = world.boundsMax;
    world.rawNextSolidId = world.nextSolidId;
    world.rawBaseValid = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.raw-base-captured", "server-map-load",
        "pristine GLB triangle ranges captured before collision finalization",
        0,
        nlohmann::json{{"triangles", world.rawTriangles.size()},
                       {"glb_objects", world.rawGlbObjects.size()},
                       {"spawn_points", world.rawSpawnPoints.size()},
                       {"spawn_extract_ms", spawnExtractMs},
                       {"bounds_min", {world.rawBoundsMin.x, world.rawBoundsMin.y,
                                       world.rawBoundsMin.z}},
                       {"bounds_max", {world.rawBoundsMax.x, world.rawBoundsMax.y,
                                       world.rawBoundsMax.z}}},
        __FILE__, __LINE__, __FUNCTION__);

    StaticUnionStats unionStats;
    StaticUnionStats staticStats;
    finalizeHeadlessWorldCollision(world, &unionStats, &staticStats);

    printf("%s [SERVER WORLD] loaded map collision triangles=%zu spawnpoints=%zu bounds=(%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f)\n",
           serverTimestamp(), world.triangles.size(), world.spawnPoints.size(),
           world.boundsMin.x, world.boundsMin.y, world.boundsMin.z,
           world.boundsMax.x, world.boundsMax.y, world.boundsMax.z);
    const bool usable = !world.triangles.empty();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, usable ? StructuredLevel::Important : StructuredLevel::Errors,
        usable ? "map.server-load-success" : "map.server-load-failed",
        "server-map-load", usable ? "collision_geometry_ready" : "collision_geometry_empty", 0,
        nlohmann::json{
            {"requested_path", path ? path : ""},
            {"resolved_path", resolved},
            {"source_exists", sourceBytes > 0},
            {"source_bytes", sourceBytes},
            {"collision_triangles", world.triangles.size()},
            {"collision_ready", !world.triangles.empty() || world.connectedFlatGround},
            {"raw_glb_objects", world.rawGlbObjects.size()},
            {"raw_base_valid", world.rawBaseValid},
            {"static_union_solids", unionStats.unionSolids},
            {"static_union_output_triangles", unionStats.unionOutputTriangles},
            {"static_union_ms", unionStats.unionMs},
            {"static_union_fallback", unionStats.unionFallback},
            {"static_removed_triangles", staticStats.removedTriangles},
            {"static_removal_fallback", staticStats.fallback},
            {"spawn_points", world.spawnPoints.size()},
            {"bounds_min", {world.boundsMin.x, world.boundsMin.y, world.boundsMin.z}},
            {"bounds_max", {world.boundsMax.x, world.boundsMax.y, world.boundsMax.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    if (usable)
        MimitaImpact::preloadDestructibleGLB(resolved);
    return usable;
}

namespace {

void buildHeadlessCollisionGrid(HeadlessWorld& world, bool buildSubGrids)
{
    constexpr float CS = 6.0f;
    constexpr int MAX_CHUNKS_PER_TRIANGLE = 256;
    world.collisionChunkSize = CS;
    world.collisionChunks.clear();
    world.collisionLargeTriangles.clear();
    world.collisionSubGrids.clear();

    for (int i = 0; i < (int)world.triangles.size(); ++i)
    {
        if (i < (int)world.solidIds.size() &&
            world.solidIds[i] == kRemovedCollisionSolidId)
            continue;
        AABB tb = makeTriangleAABB(world.triangles[i]);
        glm::ivec3 c0 = collisionChunkCoord(tb.min, CS);
        glm::ivec3 c1 = collisionChunkCoord(tb.max, CS);
        int chunkCount = (c1.x - c0.x + 1) * (c1.y - c0.y + 1) * (c1.z - c0.z + 1);
        if (chunkCount > MAX_CHUNKS_PER_TRIANGLE)
        {
            world.collisionLargeTriangles.push_back(i);
            continue;
        }
        for (int x = c0.x; x <= c1.x; ++x)
        for (int y = c0.y; y <= c1.y; ++y)
        for (int z = c0.z; z <= c1.z; ++z)
            world.collisionChunks[glm::ivec3(x, y, z)].push_back(i);
    }
    printf("%s [SERVER WORLD] built collision grid: chunks=%zu largeTris=%zu\n",
           serverTimestamp(), world.collisionChunks.size(), world.collisionLargeTriangles.size());

    // Second-level sub-grid: divide each chunk into 4^3 sub-cells so projectile
    // broadphase near dense geometry only tests touched sub-cells. A block-only
    // authored rebuild skips this and uses the chunk-level fallback so a live
    // edit does not stall the fixed tick.
    if (buildSubGrids) {
    constexpr int SUBDIV = 4;
    const float subSize = CS / (float)SUBDIV;
    uint64_t totalSubRefs = 0;
    for (const auto& kv : world.collisionChunks)
    {
        const glm::ivec3 chunkCoord = kv.first;
        const glm::vec3 chunkMin = glm::vec3(chunkCoord) * CS;
        HeadlessSubGrid sub;
        sub.subSize = subSize;
        for (int triIdx : kv.second)
        {
            if (triIdx < 0 || triIdx >= (int)world.triangles.size())
                continue;
            const CollisionTriangle& tri = world.triangles[triIdx];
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
                sub.cells[glm::ivec3(x, y, z)].push_back(triIdx);
                ++totalSubRefs;
            }
        }
        world.collisionSubGrids[chunkCoord] = std::move(sub);
    }
    printf("%s [SERVER WORLD] built collision subgrids: %zu subSize=%.2f totalSubRefs=%llu\n",
           serverTimestamp(), world.collisionSubGrids.size(), subSize,
           (unsigned long long)totalSubRefs);
    }
}

}  // namespace

bool serverHeadlessWorldCollisionReady(const HeadlessWorld& world)
{
    // Flat connected-world tiles carry their support plane in a scalar rather
    // than triangle rows; ordinary maps must expose at least one collision
    // triangle before the server accepts an authoritative spawn/map-ready.
    if (world.connectedFlatGround)
        return true;
    return !world.triangles.empty();
}

void buildHeadlessCollisionChunks(HeadlessWorld& world)
{
    buildHeadlessCollisionGrid(world, true);
}

void buildHeadlessCollisionChunksWithoutSubGrids(HeadlessWorld& world)
{
    buildHeadlessCollisionGrid(world, false);
}

void appendHeadlessWorldInstance(HeadlessWorld& target,
                                 const HeadlessWorld& templateWorld,
                                 const glm::mat4& transform,
                                 bool rebuildCollision)
{
    const glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(transform)));

    if (target.solidIds.size() != target.triangles.size())
        target.solidIds.assign(target.triangles.size(), 0);
    const size_t firstTriangle = target.triangles.size();

    target.triangles.reserve(target.triangles.size() + templateWorld.triangles.size());
    for (const CollisionTriangle& t : templateWorld.triangles)
    {
        CollisionTriangle nt;
        nt.a = glm::vec3(transform * glm::vec4(t.a, 1.0f));
        nt.b = glm::vec3(transform * glm::vec4(t.b, 1.0f));
        nt.c = glm::vec3(transform * glm::vec4(t.c, 1.0f));
        const glm::vec3 n = normalMatrix * t.normal;
        const float len = glm::length(n);
        nt.normal = len > 0.0001f ? n / len : t.normal;
        target.triangles.push_back(nt);
        target.solidIds.push_back(0);

        target.boundsMin = glm::min(target.boundsMin, glm::min(nt.a, glm::min(nt.b, nt.c)));
        target.boundsMax = glm::max(target.boundsMax, glm::max(nt.a, glm::max(nt.b, nt.c)));
    }

    if (target.triangles.size() > firstTriangle &&
        isClosedSolidTriangleRange(
            target.triangles, firstTriangle, target.triangles.size()))
    {
        const uint32_t instanceSolidId = target.nextSolidId++;
        for (size_t i = firstTriangle; i < target.triangles.size(); ++i)
            target.solidIds[i] = instanceSolidId;
    }

    if (rebuildCollision)
        buildHeadlessCollisionChunks(target);
}

void truncateHeadlessWorld(HeadlessWorld& target, size_t baseTriangleCount)
{
    if (baseTriangleCount < target.triangles.size())
        target.triangles.resize(baseTriangleCount);
    if (target.solidIds.size() > baseTriangleCount)
        target.solidIds.resize(baseTriangleCount);
    if (target.solidIds.size() != target.triangles.size())
        target.solidIds.assign(target.triangles.size(), 0);
    for (HeadlessGLBObject& object : target.glbObjects)
    {
        if (object.triangleFirst >= baseTriangleCount)
        {
            object.triangleCount = 0;
            continue;
        }
        object.triangleCount = std::min(
            object.triangleCount, baseTriangleCount - object.triangleFirst);
    }

    if (target.triangles.empty())
    {
        target.boundsMin = glm::vec3(0.0f);
        target.boundsMax = glm::vec3(0.0f);
    }
    else
    {
        glm::vec3 lo(FLT_MAX);
        glm::vec3 hi(-FLT_MAX);
        for (const CollisionTriangle& t : target.triangles)
        {
            lo = glm::min(lo, glm::min(t.a, glm::min(t.b, t.c)));
            hi = glm::max(hi, glm::max(t.a, glm::max(t.b, t.c)));
        }
        target.boundsMin = lo;
        target.boundsMax = hi;
    }

    buildHeadlessCollisionChunks(target);
}


} // namespace MimitaNet
