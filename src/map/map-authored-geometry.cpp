// 2026-10-23
#include "physics/collision-primitives.h"
#include "network/server-headless-world.h"
#include "physics/collision-constants.h"
#include "map/map-mesh-types.h"
#include <cstdint>
#include "map/map-authored-geometry.h"
#include "map/map-glb-authored.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "procedural/procedural-world.h"

#include "debug/structured-log.h"
#include "config/collision-lod-config.h"
#include "gamemode/map-config.h"
#include "hot-reload/module-host.h"
#include "modules/api/map-geometry-api.h"
#include "modules/api/worldgen-api.h"
#include "worldgen/worldgen-library.h"
#include "map/map-loader-collision.h"
#include "map/map-static-union.h"
#include "map/map-boolean-geometry.h"
#include "map/authored-block-rebuild.h"
#include "network/server.h"
#include "physics/physical-entity.h"
#include "render/world-box-mesh.h"
#include "editor/authored-physics-preview.h"
#include "world/texture-store.h"
#include "world/world.h"

#include "world/world-collision.h"
#include "world/world-render.h"
namespace {

// Recorded by the headless authored apply so the incremental NPC mirror can
// locate the authored block tail without re-deriving triangle counts. Thread
// local: the rebuild worker also calls the headless apply on its own thread.
thread_local size_t gHeadlessBlockTailFirst = 0;
thread_local size_t gHeadlessBlockTailCount = 0;
thread_local bool gHeadlessBlockTailValid = false;

// Exact id match is the fast path. When a GLB re-export moves node indices, the
// hot map-geometry module may match a saved index-based override by its display
// name or explicit source id.
int resolveGLBOverrideIndex(
    const std::string& objectId, const std::string& objectName, int nodeIndex,
    const std::vector<MapGLBObjectOverride>& overrides,
    const std::vector<bool>& claimed,
    const std::vector<std::string>& objectIds)
{
    for (size_t i = 0; i < overrides.size(); ++i)
        if (overrides[i].id == objectId)
            return static_cast<int>(i);
    if (!ModuleHost::instance().moduleLoaded("map-geometry"))
        return -1;
    for (size_t i = 0; i < overrides.size(); ++i) {
        if (claimed[i])
            continue;
        // Never let a name alias steal an override whose saved id still exists
        // on a later object.
        if (std::find(objectIds.begin(), objectIds.end(), overrides[i].id) !=
            objectIds.end())
            continue;
        mimita_map_geometry::ObjectPlanV1 plan{};
        plan.version = mimita_map_geometry::ABI_VERSION;
        plan.structSize = sizeof(plan);
        std::snprintf(plan.objectId, sizeof(plan.objectId), "%s",
                      objectId.c_str());
        std::snprintf(plan.objectName, sizeof(plan.objectName), "%s",
                      objectName.c_str());
        plan.nodeIndex = nodeIndex;
        plan.hasOverride = 1;
        std::snprintf(plan.overrideId, sizeof(plan.overrideId), "%s",
                      overrides[i].id.c_str());
        std::snprintf(plan.overrideName, sizeof(plan.overrideName), "%s",
                      overrides[i].name.c_str());
        std::snprintf(plan.overrideSource, sizeof(plan.overrideSource), "%s",
                      overrides[i].source.c_str());
        if (ModuleHost::instance().mapGeometryObjectPlan(&plan) &&
            plan.result && plan.outMatch)
            return static_cast<int>(i);
    }
    return -1;
}

void refreshBatchesForVertexRange(World& world, size_t first, size_t last)
{
    last = std::min(last, world.render().mesh.verts.size());
    if (first >= last)
        return;
    for (Mesh::Batch& batch : world.render().mesh.batches) {
        const size_t batchLast = std::min(
            batch.first + batch.count, world.render().mesh.verts.size());
        if (batchLast <= first || batch.first >= last || batch.first >= batchLast)
            continue;
        glm::vec3 boundsMin(std::numeric_limits<float>::max());
        glm::vec3 boundsMax(std::numeric_limits<float>::lowest());
        for (size_t i = batch.first; i < batchLast; ++i) {
            boundsMin = glm::min(boundsMin, world.render().mesh.verts[i].pos);
            boundsMax = glm::max(boundsMax, world.render().mesh.verts[i].pos);
        }
        batch.boundsMin = boundsMin;
        batch.boundsMax = boundsMax;
        batch.hasBounds = true;
    }
}

void logUnmatchedGLBOverrides(
    const std::vector<MapGLBObjectOverride>& overrides,
    const std::vector<bool>& claimed, const char* side)
{
    int unmatched = 0;
    for (size_t i = 0; i < overrides.size(); ++i) {
        if (claimed[i] || overrides[i].clone)
            continue;
        if (unmatched < 8) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.glb-object.unmatched", overrides[i].id,
                "saved GLB override did not match any loaded object", 0,
                nlohmann::json{{"side", side},
                               {"override_id", overrides[i].id},
                               {"override_name", overrides[i].name},
                               {"source", overrides[i].source}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        ++unmatched;
    }
    if (unmatched > 0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.glb-object.unmatched-summary", "map-geometry",
            "saved GLB overrides could not be resolved", 0,
            nlohmann::json{{"side", side}, {"unmatched", unmatched},
                           {"overrides", overrides.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

uint64_t serverCellHash(uint32_t seed, const std::string& version,
                        const std::string& deps, int x, int y, int z)
{
    uint64_t h = MimitaProcedural::proceduralZoneChunkHash(seed, version, deps,
                                                           x, y);
    h ^= (uint64_t(uint32_t(z)) * 0xC2B2AE3D27D4EB4Full) + 0x9E3779B97F4A7C15ull;
    h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
    return h ^ (h >> 27);
}

std::uint32_t resolveBlockTexture(const std::string& material)
{
    if (material.empty()) return 0;
    if (material.find('/') != std::string::npos ||
        material.find('\\') != std::string::npos ||
        material.find('.') != std::string::npos)
        return gTextures.getPath(material);
    return gTextures.get(material);
}

bool finiteVec(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

glm::mat4 blockTransform(const AuthoredBlock& block)
{
    const glm::mat4 translate = glm::translate(glm::mat4(1.0f), block.position);
    const glm::mat4 rotate = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.z), glm::vec3(0, 0, 1));
    const glm::mat4 rotateY = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.y), glm::vec3(0, 1, 0));
    const glm::mat4 rotateX = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.x), glm::vec3(1, 0, 0));
    const glm::mat4 scale = glm::scale(glm::mat4(1.0f), block.size);
    return translate * rotate * rotateY * rotateX * scale;
}

// Placement only. Use this for geometry whose local vertices are already in
// metres: collision box triangles built from size*0.5 and curved profiles whose
// points and half-length are metres. blockTransform's scale exists only to turn
// the render unit cube into the block size; applying it to metre-space geometry
// scales the block twice (arena2 west goal ceiling at half*size, run
// 20261127_045051).
glm::mat4 blockPlacement(const AuthoredBlock& block)
{
    const glm::mat4 translate = glm::translate(glm::mat4(1.0f), block.position);
    const glm::mat4 rotate = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.z), glm::vec3(0, 0, 1));
    const glm::mat4 rotateY = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.y), glm::vec3(0, 1, 0));
    const glm::mat4 rotateX = glm::rotate(glm::mat4(1.0f),
        glm::radians(block.rotationEuler.x), glm::vec3(1, 0, 0));
    return translate * rotate * rotateY * rotateX;
}


// ── Curved shape tessellation ───────────────────────────────────────────────
// One triangle generator feeds render and collision, so a curved wall ramp is
// the same geometry to physics and to the eye. Profiles carry the measured
// Rocket League cross-sections; cylinders/cones/spheres cover posts, blends and
// domes, and a wedge covers plain ramps.
namespace shape_geometry
{
glm::vec3 localPoint(int axis, float u, float v, float t)
{
    if (axis == 0) return glm::vec3(t, u, v);
    if (axis == 1) return glm::vec3(u, t, v);
    return glm::vec3(u, v, t);
}

float axisLength(const AuthoredBlock& block, int axis)
{
    const glm::vec3 s = glm::abs(block.size);
    return axis == 0 ? s.x : (axis == 1 ? s.y : s.z);
}

void pushTriangle(std::vector<CollisionTriangle>& out, const glm::vec3& a,
                  const glm::vec3& b, const glm::vec3& c, bool flip)
{
    glm::vec3 n = glm::cross(b - a, c - a);
    const float len = glm::length(n);
    if (len < 1e-7f)
        return;
    CollisionTriangle tri;
    if (flip)
    {
        tri.a = a;
        tri.b = c;
        tri.c = b;
        tri.normal = -(n / len);
    }
    else
    {
        tri.a = a;
        tri.b = b;
        tri.c = c;
        tri.normal = n / len;
    }
    out.push_back(tri);
}

void buildProfile(const AuthoredBlock& block,
                  std::vector<CollisionTriangle>& out)
{
    const auto& pts = block.profile;
    if (pts.size() < 2)
        return;
    const int axis = std::clamp(block.profileAxis, 0, 2);
    const float half = axisLength(block, axis) * 0.5f;
    // Auto-orientation: the surface normal must face the playfield. The block
    // sits on the wall plane, so "inward" is roughly toward the arena centre.
    // A profile authored on the wrong side produced inverted triangles that
    // made the static union drop floor collision.
    const glm::vec2 flat(block.position.x, block.position.y);
    const float flatLength = glm::length(flat);
    const glm::vec3 inwardHint =
        flatLength > 1.0f ? glm::vec3(-flat.x / flatLength, -flat.y / flatLength, 0.0f)
                          : glm::vec3(0.0f, 0.0f, -1.0f);
    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const glm::vec2 a = pts[i];
        const glm::vec2 b = pts[i + 1];
        const glm::vec3 p0 = localPoint(axis, a.x, a.y, -half);
        const glm::vec3 p1 = localPoint(axis, a.x, a.y, half);
        const glm::vec3 p2 = localPoint(axis, b.x, b.y, half);
        const glm::vec3 p3 = localPoint(axis, b.x, b.y, -half);
        const glm::vec3 normal = glm::cross(p1 - p0, p2 - p0);
        // Near-horizontal segments at the floor must face up. The horizontal
        // inward hint cannot choose a vertical normal, and a down-facing ramp
        // start pushes the car under the floor (run 20261129_025905: car at
        // y=40.6, z=0.3 under the long-wall ramp).
        const float midV = 0.5f * (a.y + b.y);
        const bool forceUp = axis != 2 && midV < 2.0f &&
                             std::fabs(normal.z) > 0.7f;
        const bool flip = forceUp
                              ? (normal.z < 0.0f)
                              : (block.profileFlip !=
                                 (glm::dot(normal, inwardHint) < 0.0f));
        pushTriangle(out, p0, p1, p2, flip);
        pushTriangle(out, p0, p2, p3, flip);
    }
    // Close both extrusion ends. Without caps a profile is an open shell: a
    // car crossing the end face enters the solid and can end up below the
    // floor (run 20261129_011419 at the arena2 corner ramp end, x=48.2,
    // y=-24, z=-0). The cap is the area between the profile polyline and its
    // end chord, and its normal points outward along the extrusion axis.
    const glm::vec3 axisDir =
        axis == 0 ? glm::vec3(1.0f, 0.0f, 0.0f)
                  : (axis == 1 ? glm::vec3(0.0f, 1.0f, 0.0f)
                               : glm::vec3(0.0f, 0.0f, 1.0f));
    for (int end = -1; end <= 1; end += 2)
    {
        const float t = static_cast<float>(end) * half;
        const glm::vec3 capStart =
            localPoint(axis, pts[0].x, pts[0].y, t);
        for (size_t i = 1; i + 1 < pts.size(); ++i)
        {
            const glm::vec3 a = localPoint(axis, pts[i].x, pts[i].y, t);
            const glm::vec3 b = localPoint(axis, pts[i + 1].x, pts[i + 1].y, t);
            const glm::vec3 n = glm::cross(a - capStart, b - capStart);
            const bool flip =
                glm::dot(n, axisDir * static_cast<float>(end)) < 0.0f;
            pushTriangle(out, capStart, a, b, flip);
        }
    }
}

void buildCylinder(const AuthoredBlock& block,
                   std::vector<CollisionTriangle>& out)
{
    const int axis = std::clamp(block.profileAxis, 0, 2);
    const float radius = glm::max(0.01f, glm::abs(block.size.x));
    const float half = axisLength(block, axis) * 0.5f;
    const int segments = std::clamp(block.segments, 3, 128);
    const float arc = glm::radians(glm::clamp(block.arcDegrees, 1.0f, 360.0f));
    const bool full = arc >= glm::radians(359.5f);
    const float step = full ? arc / static_cast<float>(segments)
                            : arc / static_cast<float>(segments - 1);
    const bool flip = !block.convex;
    for (int i = 0; i + 1 < segments; ++i)
    {
        const float a0 = i * step;
        const float a1 = (i + 1) * step;
        const glm::vec2 c0(std::cos(a0) * radius, std::sin(a0) * radius);
        const glm::vec2 c1(std::cos(a1) * radius, std::sin(a1) * radius);
        const glm::vec3 p0 = localPoint(axis, c0.x, c0.y, -half);
        const glm::vec3 p1 = localPoint(axis, c0.x, c0.y, half);
        const glm::vec3 p2 = localPoint(axis, c1.x, c1.y, half);
        const glm::vec3 p3 = localPoint(axis, c1.x, c1.y, -half);
        pushTriangle(out, p0, p1, p2, flip);
        pushTriangle(out, p0, p2, p3, flip);
    }
    if (!full)
        return;
    // Caps: a convex post must be solid from the top and bottom.
    const glm::vec3 bottom = localPoint(axis, 0.0f, 0.0f, -half);
    const glm::vec3 top = localPoint(axis, 0.0f, 0.0f, half);
    for (int i = 0; i + 1 < segments; ++i)
    {
        const float a0 = i * step;
        const float a1 = (i + 1) * step;
        const glm::vec2 c0(std::cos(a0) * radius, std::sin(a0) * radius);
        const glm::vec2 c1(std::cos(a1) * radius, std::sin(a1) * radius);
        pushTriangle(out, bottom, localPoint(axis, c0.x, c0.y, -half),
                     localPoint(axis, c1.x, c1.y, -half), !flip);
        pushTriangle(out, top, localPoint(axis, c1.x, c1.y, half),
                     localPoint(axis, c0.x, c0.y, half), !flip);
    }
}

void buildCone(const AuthoredBlock& block,
               std::vector<CollisionTriangle>& out)
{
    const int axis = std::clamp(block.profileAxis, 0, 2);
    const float half = axisLength(block, axis) * 0.5f;
    const float rBottom = glm::max(0.0f, glm::abs(block.size.x));
    const float rTop = glm::max(0.0f, block.radiusTop < 0.0f
                                           ? glm::abs(block.size.y)
                                           : block.radiusTop);
    const int segments = std::clamp(block.segments, 3, 128);
    const bool flip = !block.convex;
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = glm::two_pi<float>() * i / segments;
        const float a1 = glm::two_pi<float>() * (i + 1) / segments;
        const glm::vec3 b0 = localPoint(axis, std::cos(a0) * rBottom,
                                        std::sin(a0) * rBottom, -half);
        const glm::vec3 b1 = localPoint(axis, std::cos(a1) * rBottom,
                                        std::sin(a1) * rBottom, -half);
        const glm::vec3 t0 = localPoint(axis, std::cos(a0) * rTop,
                                        std::sin(a0) * rTop, half);
        const glm::vec3 t1 = localPoint(axis, std::cos(a1) * rTop,
                                        std::sin(a1) * rTop, half);
        if (rTop > 1e-4f)
        {
            pushTriangle(out, b0, t0, t1, flip);
            pushTriangle(out, b0, t1, b1, flip);
        }
        else
        {
            const glm::vec3 apex = localPoint(axis, 0.0f, 0.0f, half);
            pushTriangle(out, b0, apex, b1, flip);
        }
        const glm::vec3 c0 = localPoint(axis, 0.0f, 0.0f, -half);
        pushTriangle(out, c0, b1, b0, !flip);
        if (rTop > 1e-4f)
        {
            const glm::vec3 c1 = localPoint(axis, 0.0f, 0.0f, half);
            pushTriangle(out, c1, t0, t1, !flip);
        }
    }
}

void buildSphere(const AuthoredBlock& block,
                 std::vector<CollisionTriangle>& out)
{
    const int axis = std::clamp(block.profileAxis, 0, 2);
    const glm::vec3 centre = localPoint(axis, 0.0f, 0.0f, 0.0f);
    const glm::vec3 radii(glm::max(0.01f, glm::abs(block.size.x)),
                          glm::max(0.01f, glm::abs(block.size.y)),
                          glm::max(0.01f, glm::abs(block.size.z)));
    const int segments = std::clamp(block.segments, 4, 64);
    const int rings = glm::max(2, segments / 2);
    const bool flip = !block.convex;
    auto point = [&](int ring, int seg) {
        const float phi = glm::pi<float>() * ring / rings;
        const float theta = glm::two_pi<float>() * seg / segments;
        const glm::vec3 n(std::sin(phi) * std::cos(theta),
                          std::sin(phi) * std::sin(theta), std::cos(phi));
        glm::vec3 local = n * radii;
        if (axis == 0) return centre + glm::vec3(local.z, local.x, local.y);
        if (axis == 1) return centre + glm::vec3(local.x, local.z, local.y);
        return centre + local;
    };
    for (int r = 0; r + 1 < rings; ++r)
        for (int s = 0; s < segments; ++s)
        {
            const int s1 = (s + 1) % segments;
            pushTriangle(out, point(r, s), point(r + 1, s), point(r + 1, s1),
                         flip);
            pushTriangle(out, point(r, s), point(r + 1, s1), point(r, s1), flip);
        }
}

void buildWedge(const AuthoredBlock& block,
                std::vector<CollisionTriangle>& out)
{
    // A triangular prism: full height at -u, zero height at +u.
    const glm::vec3 h = glm::abs(block.size) * 0.5f;
    const glm::vec3 v[6] = {
        {-h.x, -h.y, -h.z}, {h.x, -h.y, -h.z}, {-h.x, h.y, -h.z},
        {-h.x, -h.y, h.z},  {h.x, -h.y, -h.z}, {-h.x, -h.y, h.z}};
    (void)v;
    const glm::vec3 backLowL(-h.x, -h.y, -h.z);
    const glm::vec3 backLowR(-h.x, h.y, -h.z);
    const glm::vec3 backHighL(-h.x, -h.y, h.z);
    const glm::vec3 backHighR(-h.x, h.y, h.z);
    const glm::vec3 tipL(h.x, -h.y, -h.z);
    const glm::vec3 tipR(h.x, h.y, -h.z);
    pushTriangle(out, backLowL, backLowR, backHighR, false);
    pushTriangle(out, backLowL, backHighR, backHighL, false);
    pushTriangle(out, backLowL, tipL, tipR, true);
    pushTriangle(out, backLowL, tipR, backLowR, true);
    pushTriangle(out, backHighL, backHighR, tipR, false);
    pushTriangle(out, backHighL, tipR, tipL, false);
    pushTriangle(out, backLowL, backHighL, tipL, true);
    pushTriangle(out, backLowR, tipR, backHighR, false);
}

bool buildShapeTriangles(const AuthoredBlock& block,
                         std::vector<CollisionTriangle>& out)
{
    out.clear();
    if (block.shape == "profile")
        buildProfile(block, out);
    else if (block.shape == "cylinder")
        buildCylinder(block, out);
    else if (block.shape == "cone")
        buildCone(block, out);
    else if (block.shape == "sphere")
        buildSphere(block, out);
    else if (block.shape == "wedge")
        buildWedge(block, out);
    else
        return false;
    return !out.empty();
}

bool isCurvedShape(const std::string& shape)
{
    return shape == "profile" || shape == "cylinder" || shape == "cone" ||
           shape == "sphere" || shape == "wedge";
}
} // namespace shape_geometry

// Render a curved shape. The triangles are the collision triangles, so the
// visual surface and the physics surface cannot disagree.
void appendShapeMesh(World& world, const AuthoredBlock& block)
{
    std::vector<CollisionTriangle> triangles;
    if (!shape_geometry::buildShapeTriangles(block, triangles))
        return;
    // Curved-shape points and extrusion length are already metres.
    const glm::mat4 transform = blockPlacement(block);
    const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(transform)));
    const size_t objectFirst = world.render().mesh.verts.size();
    Mesh::Batch batch;
    batch.materialName = block.material.empty() ? "default" : block.material;
    batch.texture = resolveBlockTexture(block.material);
    batch.tint = block.color;
    batch.opacity = block.opacity;
    batch.doubleSided = true;
    batch.first = objectFirst;
    batch.boundsMin = glm::vec3(std::numeric_limits<float>::max());
    batch.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
    batch.hasBounds = true;
    glm::vec3 boundsMin = batch.boundsMin;
    glm::vec3 boundsMax = batch.boundsMax;
    for (const CollisionTriangle& tri : triangles)
    {
        const glm::vec3 normal = glm::normalize(normalMatrix * tri.normal);
        const glm::vec3 an = glm::abs(normal);
        const bool useX = an.x >= an.y && an.x >= an.z;
        const bool useY = !useX && an.y >= an.z;
        for (const glm::vec3& local : {tri.a, tri.b, tri.c})
        {
            Vertex vertex;
            vertex.pos = glm::vec3(transform * glm::vec4(local, 1.0f));
            vertex.normal = normal;
            // One texture repeat per 4 m, projected on the dominant axes.
            const float u = useX ? vertex.pos.y : vertex.pos.x;
            const float v = useY ? vertex.pos.z : vertex.pos.z;
            vertex.uv = glm::vec2(u, v) * 0.25f;
            world.render().mesh.verts.push_back(vertex);
            boundsMin = glm::min(boundsMin, vertex.pos);
            boundsMax = glm::max(boundsMax, vertex.pos);
        }
    }
    batch.count = world.render().mesh.verts.size() - batch.first;
    batch.boundsMin = boundsMin;
    batch.boundsMax = boundsMax;
    world.render().mesh.batches.push_back(std::move(batch));

    MapGLBObject object;
    object.id = "block:" + block.id;
    object.name = block.id;
    object.collision = block.collision;
    object.transform = transform;
    object.vertexFirst = objectFirst;
    object.vertexCount = world.render().mesh.verts.size() - objectFirst;
    object.boundsMin = boundsMin;
    object.boundsMax = boundsMax;
    world.render().authoredObjects.push_back(std::move(object));
}

void appendBooleanShapeMesh(World& world, const AuthoredBlock& block)
{
    MapBooleanBakedMesh baked;
    std::string error;
    if (!mapBooleanExtractBaked(block, baked, error))
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map-authoring.boolean.invalid", block.id,
            "boolean block baked geometry rejected", 0,
            nlohmann::json{{"block", block.id}, {"reason", error}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    const glm::mat4 transform = blockPlacement(block);
    const glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(transform)));
    const size_t objectFirst = world.render().mesh.verts.size();
    glm::vec3 boundsMin(std::numeric_limits<float>::max());
    glm::vec3 boundsMax(std::numeric_limits<float>::lowest());

    std::map<std::string, std::vector<size_t>> trianglesByMaterial;
    for (size_t i = 0; i + 2 < baked.indices.size(); i += 3)
    {
        const MapBooleanBakedVertex& v =
            baked.vertices[baked.indices[i]];
        std::string material;
        if (v.material < baked.materials.size())
            material = baked.materials[v.material];
        if (material.empty())
            material = block.material;
        trianglesByMaterial[material].push_back(i);
    }
    for (const auto& entry : trianglesByMaterial)
    {
        Mesh::Batch batch;
        batch.materialName = entry.first.empty() ? "default" : entry.first;
        batch.texture = resolveBlockTexture(entry.first);
        batch.tint = block.color;
        batch.opacity = block.opacity;
        batch.doubleSided = true;
        batch.first = world.render().mesh.verts.size();
        batch.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        batch.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        batch.hasBounds = true;
        for (size_t offset : entry.second)
        {
            for (int corner = 0; corner < 3; ++corner)
            {
                const MapBooleanBakedVertex& source =
                    baked.vertices[baked.indices[offset + corner]];
                Vertex vertex;
                vertex.pos = glm::vec3(
                    transform * glm::vec4(source.position, 1.0f));
                const glm::vec3 transformed =
                    normalMatrix * source.normal;
                const float length = glm::length(transformed);
                vertex.normal = length > 1e-8f
                    ? transformed / length : source.normal;
                vertex.uv = source.uv * block.uvScale;
                world.render().mesh.verts.push_back(vertex);
                batch.boundsMin = glm::min(batch.boundsMin, vertex.pos);
                batch.boundsMax = glm::max(batch.boundsMax, vertex.pos);
                boundsMin = glm::min(boundsMin, vertex.pos);
                boundsMax = glm::max(boundsMax, vertex.pos);
            }
        }
        batch.count = world.render().mesh.verts.size() - batch.first;
        if (batch.count > 0)
            world.render().mesh.batches.push_back(std::move(batch));
    }
    if (world.render().mesh.verts.size() == objectFirst)
        return;

    MapGLBObject object;
    object.id = "block:" + block.id;
    object.name = block.id;
    object.collision = block.collision;
    object.transform = transform;
    object.vertexFirst = objectFirst;
    object.vertexCount = world.render().mesh.verts.size() - objectFirst;
    object.boundsMin = boundsMin;
    object.boundsMax = boundsMax;
    world.render().authoredObjects.push_back(std::move(object));
}

void appendBlockMesh(World& world, const AuthoredBlock& block)
{
    if (block.shape == "boolean")
    {
        appendBooleanShapeMesh(world, block);
        return;
    }
    if (shape_geometry::isCurvedShape(block.shape))
    {
        appendShapeMesh(world, block);
        return;
    }
    const glm::mat4 transform = blockTransform(block);

    std::array<std::string, 6> faceMaterial;
    bool uniformMaterial = true;
    for (int face = 0; face < 6; ++face) {
        faceMaterial[face] = block.faceMaterials[face].empty()
            ? block.material
            : block.faceMaterials[face];
        if (faceMaterial[face] != faceMaterial[0])
            uniformMaterial = false;
    }

    mimita_world_rendering::BoxMeshV1 request{};
    const float* transformValues = &transform[0][0];
    for (int i = 0; i < 16; ++i)
        request.transform[i] = transformValues[i];
    request.size[0] = block.size.x;
    request.size[1] = block.size.y;
    request.size[2] = block.size.z;
    request.uvScale[0] = block.uvScale.x;
    request.uvScale[1] = block.uvScale.y;
    for (int face = 0; face < 6; ++face) {
        request.faceUvScale[face][0] = block.faceUvScale[face].x;
        request.faceUvScale[face][1] = block.faceUvScale[face].y;
    }
    for (int face = 0; face < 6; ++face) {
        std::snprintf(request.materials[face], sizeof(request.materials[face]),
                      "%s", faceMaterial[face].c_str());
    }
    mimita_world_rendering::BoxMeshV1 result{};
    if (!buildBoxMesh(request, result))
        return;

    struct FaceRange {
        int index = 0;
        std::string material;
        glm::vec3 normal{0.0f};
        size_t first = 0;
        size_t count = 0;
    };
    std::vector<FaceRange> faceRanges;

    const size_t objectFirst = world.render().mesh.verts.size();
    glm::vec3 objectBoundsMin(std::numeric_limits<float>::max());
    glm::vec3 objectBoundsMax(std::numeric_limits<float>::lowest());

    auto makeBatch = [&](const std::string& material, size_t first) {
        Mesh::Batch batch;
        batch.materialName = material.empty() ? "default" : material;
        batch.texture = resolveBlockTexture(material);
        batch.tint = block.color;
        batch.opacity = block.opacity;
        batch.first = first;
        batch.count = 0;
        batch.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        batch.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        batch.hasBounds = true;
        return batch;
    };

    Mesh::Batch uniformBatch;
    if (uniformMaterial)
        uniformBatch = makeBatch(faceMaterial[0], world.render().mesh.verts.size());

    const int order[6] = {0, 1, 2, 0, 2, 3};
    for (int face = 0; face < 6; ++face) {
        const mimita_world_rendering::MeshFaceV1& faceMesh = result.faces[face];
        Mesh::Batch batch = uniformMaterial
            ? Mesh::Batch{}
            : makeBatch(faceMaterial[face], world.render().mesh.verts.size());
        FaceRange range;
        range.index = face;
        range.material = faceMaterial[face];
        range.normal = glm::vec3(faceMesh.normal[0], faceMesh.normal[1],
                                 faceMesh.normal[2]);
        range.first = world.render().mesh.verts.size();
        for (int i : order) {
            Vertex v;
            v.pos = glm::vec3(faceMesh.positions[i][0],
                              faceMesh.positions[i][1],
                              faceMesh.positions[i][2]);
            v.normal = range.normal;
            v.uv = glm::vec2(faceMesh.uv[i][0], faceMesh.uv[i][1]);
            world.render().mesh.verts.push_back(v);
            objectBoundsMin = glm::min(objectBoundsMin, v.pos);
            objectBoundsMax = glm::max(objectBoundsMax, v.pos);
        }
        range.count = world.render().mesh.verts.size() - range.first;
        faceRanges.push_back(range);
        if (!uniformMaterial) {
            batch.count = world.render().mesh.verts.size() - batch.first;
            for (size_t i = batch.first; i < world.render().mesh.verts.size(); ++i) {
                batch.boundsMin = glm::min(batch.boundsMin, world.render().mesh.verts[i].pos);
                batch.boundsMax = glm::max(batch.boundsMax, world.render().mesh.verts[i].pos);
            }
            world.render().mesh.batches.push_back(std::move(batch));
        }
    }
    if (uniformMaterial) {
        uniformBatch.count = world.render().mesh.verts.size() - uniformBatch.first;
        for (size_t i = uniformBatch.first; i < world.render().mesh.verts.size(); ++i) {
            uniformBatch.boundsMin = glm::min(uniformBatch.boundsMin,
                                              world.render().mesh.verts[i].pos);
            uniformBatch.boundsMax = glm::max(uniformBatch.boundsMax,
                                              world.render().mesh.verts[i].pos);
        }
        world.render().mesh.batches.push_back(std::move(uniformBatch));
    }

    nlohmann::json faces = nlohmann::json::array();
    for (const FaceRange& range : faceRanges) {
        faces.push_back({
            {"index", range.index},
            {"normal", {range.normal.x, range.normal.y, range.normal.z}},
            {"winding", "ccw"},
            {"material", range.material.empty() ? "default" : range.material},
            {"first", range.first},
            {"count", range.count}
        });
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "world-render.face-template", "block:" + block.id,
        "authored box face template generated", 0,
        nlohmann::json{{"object", "block:" + block.id},
                       {"block", block.id},
                       {"uniform_material", uniformMaterial},
                       {"face_count", faceRanges.size()},
                       {"vertex_count", world.render().mesh.verts.size() - objectFirst},
                       {"batch_count", uniformMaterial ? 1 : 6},
                       {"faces", faces},
                       {"render_revision", world.render().renderRevision}},
        __FILE__, __LINE__, __FUNCTION__);

    MapGLBObject object;
    object.id = "block:" + block.id;
    object.name = block.id;
    object.collision = block.collision;
    object.transform = transform;
    object.vertexFirst = objectFirst;
    object.vertexCount = world.render().mesh.verts.size() - objectFirst;
    object.boundsMin = objectBoundsMin;
    object.boundsMax = objectBoundsMax;
    world.render().authoredObjects.push_back(std::move(object));
}

void appendAuthoredChunkParts(World& world, const MapObjectiveConfig& config)
{
    if (config.worldMode != "static" && config.worldMode != "mixed")
        return;
    for (const AuthoredChunk& chunk : config.chunks) {
        if (!chunk.enabled || !chunk.visible)
            continue;
        const float yaw = glm::radians(chunk.yaw);
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        for (const ChunkPart& part : chunk.parts) {
            if (!part.visible)
                continue;
            AuthoredBlock block;
            block.id = "chunk:" + chunk.id + "/" + part.id;
            block.name = part.name;
            block.shape = "box";
            block.position = chunk.origin + glm::vec3(
                part.position.x * c - part.position.y * s,
                part.position.x * s + part.position.y * c,
                part.position.z);
            block.size = part.size;
            block.rotationEuler = part.rotationEuler;
            block.rotationEuler.z += chunk.yaw;
            block.material = part.material;
            block.materialPreset = part.materialPreset;
            block.color = part.color;
            block.opacity = part.opacity;
            block.visible = part.visible;
            block.collision = part.collision;
            block.anchored = part.anchored;
            for (int face = 0; face < 6; ++face)
                block.faceMaterials[face] = part.faceMaterials[face];
            appendBlockMesh(world, block);
        }
    }
}

bool ensureMapLoaded(const std::string& mapId)
{
    if (mapId.empty()) return false;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (registry.mapId() != mapId)
        return registry.load(mapId);
    return true;
}

void hashBytes(uint64_t& hash, const void* data, size_t size)
{
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= 1099511628211ull;
    }
}

template <typename T>
void hashPod(uint64_t& hash, const T& value)
{
    hashBytes(hash, &value, sizeof(T));
}

void hashString(uint64_t& hash, const std::string& value)
{
    const uint64_t size = (uint64_t)value.size();
    hashPod(hash, size);
    hashBytes(hash, value.data(), value.size());
}

void hashVec3(uint64_t& hash, const glm::vec3& value)
{
    hashPod(hash, value.x);
    hashPod(hash, value.y);
    hashPod(hash, value.z);
}

} // namespace

namespace {

uint64_t authoredGeometrySignatureImpl(const MapObjectiveConfig& config,
                                       bool includeBlocks)
{
    uint64_t hash = 1469598103934665603ull;
    hashPod(hash, config.generateWholeWorld);
    hashString(hash, config.worldMode);

    if (includeBlocks)
    for (const AuthoredBlock& block : config.blocks) {
        hashString(hash, block.id);
        hashString(hash, block.shape);
        hashVec3(hash, block.position);
        hashVec3(hash, block.size);
        hashVec3(hash, block.rotationEuler);
        hashString(hash, block.material);
        hashString(hash, block.materialPreset);
        hashString(hash, block.shape);
        hashPod(hash, block.color);
        hashPod(hash, block.opacity);
        hashPod(hash, block.uvScale);
        for (const glm::vec2& faceUv : block.faceUvScale)
            hashPod(hash, faceUv);
        hashPod(hash, block.collision);
        hashPod(hash, block.anchored);
        for (const std::string& face : block.faceMaterials)
            hashString(hash, face);
        if (block.shape == "boolean")
            hashString(hash, block.booleanData);
        hashPod(hash, block.enabled);
        hashPod(hash, block.visible);
    }

    for (const AuthoredChunk& chunk : config.chunks) {
        hashString(hash, chunk.id);
        hashString(hash, chunk.geometryPath);
        hashPod(hash, chunk.origin);
        hashPod(hash, chunk.yaw);
        hashPod(hash, chunk.visible);
        hashString(hash, chunk.blobSha256);
        hashVec3(hash, chunk.boundsMin);
        hashVec3(hash, chunk.boundsMax);
        hashPod(hash, chunk.enabled);
        for (const ChunkPart& part : chunk.parts) {
            hashString(hash, part.id);
            hashString(hash, part.kind);
            hashVec3(hash, part.position);
            hashVec3(hash, part.size);
            hashVec3(hash, part.rotationEuler);
            hashString(hash, part.material);
            hashString(hash, part.materialPreset);
            hashPod(hash, part.color);
            hashPod(hash, part.opacity);
            hashPod(hash, part.collision);
            hashPod(hash, part.anchored);
            hashPod(hash, part.visible);
            for (const std::string& face : part.faceMaterials)
                hashString(hash, face);
            hashPod(hash, part.uvScale.x);
            hashPod(hash, part.uvScale.y);
            for (const glm::vec2& faceScale : part.faceUvScale) {
                hashPod(hash, faceScale.x);
                hashPod(hash, faceScale.y);
            }
            hashPod(hash, part.collision);
            hashPod(hash, part.visible);
        }
        for (const AuthoredChunkConnector& connector : chunk.connectors) {
            hashString(hash, connector.id);
            hashString(hash, connector.side);
            hashString(hash, connector.orientation);
            hashString(hash, connector.role);
            hashVec3(hash, connector.position);
            hashPod(hash, connector.radius);
            for (const std::string& link : connector.links)
                hashString(hash, link);
        }
        for (const ChunkSpawnPoint& spawn : chunk.spawnPoints) {
            hashString(hash, spawn.id);
            hashVec3(hash, spawn.position);
            hashPod(hash, spawn.radius);
            hashString(hash, spawn.allowedActors);
            hashPod(hash, spawn.enabled);
        }
    }

    for (const GenerationZone& zone : config.generationZones) {
        hashString(hash, zone.id);
        hashVec3(hash, zone.boundsMin);
        hashVec3(hash, zone.boundsMax);
        hashPod(hash, zone.seed);
        hashString(hash, zone.generatorVersion);
        hashString(hash, zone.ruleSet);
        for (const std::string& dependency : zone.chunkDependencies)
            hashString(hash, dependency);
        hashString(hash, zone.modeId);
        hashString(hash, zone.plane);
        hashPod(hash, zone.repeatAxes);
        hashVec3(hash, zone.origin);
        hashVec3(hash, zone.cellSize);
        hashVec3(hash, zone.chunkSizeVec);
        hashPod(hash, zone.streamRadius);
        hashString(hash, zone.spacingMode);
        hashPod(hash, zone.connectorGap);
        hashPod(hash, zone.maxBranchDepth);
        hashPod(hash, zone.allowCycles);
        hashPod(hash, zone.allowCrossings);
        hashPod(hash, zone.chunkSize);
        hashPod(hash, zone.streamRadiusChunks);
        hashPod(hash, zone.enabled);
    }

    for (const MapGLBObjectOverride& object : config.glbObjects) {
        hashString(hash, object.id);
        hashString(hash, object.name);
        hashString(hash, object.instanceId);
        hashString(hash, object.source);
        hashVec3(hash, object.position);
        hashVec3(hash, object.rotation);
        hashVec3(hash, object.scale);
        hashString(hash, object.material);
        hashPod(hash, object.visible);
        hashPod(hash, object.collision);
        hashPod(hash, object.deleted);
        hashPod(hash, object.clone);
    }

    for (const MapEntity& entity : config.entities) {
        if (entity.type != "spawnpoint") continue;
        hashString(hash, entity.id);
        hashVec3(hash, entity.position);
        hashPod(hash, entity.yaw);
        hashString(hash, entity.tag);
        hashPod(hash, entity.enabled);
    }

    return hash ? hash : 1ull;
}

}  // namespace

uint64_t authoredGeometrySignature(const MapObjectiveConfig& config)
{
    return authoredGeometrySignatureImpl(config, true);
}

uint64_t authoredNonBlockGeometrySignature(const MapObjectiveConfig& config)
{
    return authoredGeometrySignatureImpl(config, false);
}

size_t authoredBlockTriangleCount(const AuthoredBlock& block)
{
    if (!block.enabled || !finiteVec(block.position) || !finiteVec(block.size))
        return 0;
    if (!block.anchored && MimitaEditor::authoredPhysicsPreviewActive())
        return 0;
    if (block.size.x <= 0.0001f || block.size.y <= 0.0001f ||
        block.size.z <= 0.0001f)
        return 0;
    if (block.shape == "boolean") {
        MapBooleanBakedMesh baked;
        std::string error;
        if (!mapBooleanExtractBaked(block, baked, error))
            return 0;
        return baked.indices.size() / 3;
    }
    if (shape_geometry::isCurvedShape(block.shape)) {
        std::vector<CollisionTriangle> triangles;
        if (!shape_geometry::buildShapeTriangles(block, triangles))
            return 0;
        return triangles.size();
    }
    return 12;  // buildBoxCollisionTriangles: six quads, two triangles each
}

bool authoredHeadlessBlockTail(size_t& first, size_t& count)
{
    first = gHeadlessBlockTailFirst;
    count = gHeadlessBlockTailCount;
    return gHeadlessBlockTailValid;
}

bool buildAuthoredBlockWorldTriangles(const AuthoredBlock& block,
                                      std::vector<CollisionTriangle>& out)
{
    out.clear();
    if (!finiteVec(block.position) || !finiteVec(block.size) ||
        block.size.x <= 0.0001f || block.size.y <= 0.0001f ||
        block.size.z <= 0.0001f)
        return false;
    if (block.shape == "boolean") {
        std::string error;
        if (!mapBooleanTriangles(block, out, error)) {
            out.clear();
            return false;
        }
        return !out.empty();
    }
    if (shape_geometry::isCurvedShape(block.shape)) {
        if (!shape_geometry::buildShapeTriangles(block, out)) {
            out.clear();
            return false;
        }
        const glm::mat4 placement = blockPlacement(block);
        const glm::mat3 normalMatrix =
            glm::transpose(glm::inverse(glm::mat3(placement)));
        for (CollisionTriangle& tri : out) {
            tri.a = glm::vec3(placement * glm::vec4(tri.a, 1.0f));
            tri.b = glm::vec3(placement * glm::vec4(tri.b, 1.0f));
            tri.c = glm::vec3(placement * glm::vec4(tri.c, 1.0f));
            const glm::vec3 n = normalMatrix * tri.normal;
            const float len = glm::length(n);
            tri.normal = len > 1e-8f ? n / len : glm::vec3(0.0f, 0.0f, 1.0f);
        }
        return !out.empty();
    }
    // Plain box (including ladder marker volumes) in metre-space local vertices.
    const glm::vec3 h = glm::abs(block.size) * 0.5f;
    const glm::vec3 corners[8] = {
        {-h.x, -h.y, -h.z}, {h.x, -h.y, -h.z},
        {-h.x, h.y, -h.z},  {h.x, h.y, -h.z},
        {-h.x, -h.y, h.z},  {h.x, -h.y, h.z},
        {-h.x, h.y, h.z},   {h.x, h.y, h.z}};
    const int faces[6][4] = {
        {0, 2, 3, 1}, {4, 5, 7, 6},
        {0, 1, 5, 4}, {2, 6, 7, 3},
        {0, 4, 6, 2}, {1, 3, 7, 5}};
    std::vector<CollisionTriangle> local;
    local.reserve(12);
    for (const auto& face : faces) {
        shape_geometry::pushTriangle(local, corners[face[0]], corners[face[1]],
                                     corners[face[2]], false);
        shape_geometry::pushTriangle(local, corners[face[0]], corners[face[2]],
                                     corners[face[3]], false);
    }
    const glm::mat4 placement = blockPlacement(block);
    const glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(placement)));
    out.reserve(local.size());
    for (CollisionTriangle tri : local) {
        tri.a = glm::vec3(placement * glm::vec4(tri.a, 1.0f));
        tri.b = glm::vec3(placement * glm::vec4(tri.b, 1.0f));
        tri.c = glm::vec3(placement * glm::vec4(tri.c, 1.0f));
        const glm::vec3 n = normalMatrix * tri.normal;
        const float len = glm::length(n);
        tri.normal = len > 1e-8f ? n / len : glm::vec3(0.0f, 0.0f, 1.0f);
        out.push_back(tri);
    }
    return !out.empty();
}

uint64_t authoredGeometrySignatureLive(const MapObjectiveConfig& config)
{
    const MapObjectiveConfig& current =
        MapConfigRegistry::instance().current();
    if (&config == &current) {
        static thread_local std::uint64_t cachedRevision = ~0ull;
        static thread_local std::uint32_t cachedGeneration = ~0u;
        static thread_local std::uint64_t cachedSignature = 0;
        const std::uint64_t revision = MapConfigRegistry::instance().revision();
        const std::uint32_t generation =
            ModuleHost::instance().activeGeneration("map-geometry");
        if (revision == cachedRevision && generation == cachedGeneration &&
            cachedSignature != 0)
            return cachedSignature;
        const std::string bytes =
            MapConfigRegistry::instance().toJsonString(false);
        std::uint64_t signature = 0;
        if (ModuleHost::instance().mapGeometrySignature(
                bytes.data(), static_cast<std::uint32_t>(bytes.size()),
                &signature)) {
            cachedRevision = revision;
            cachedGeneration = generation;
            cachedSignature = signature;
            return signature;
        }
    }
    return authoredGeometrySignature(config);
}

std::string mapIdFromAssetPath(const std::string& path)
{
    if (path.empty()) return {};
    return std::filesystem::path(path).stem().string();
}

static void applyGLBObjectOverridesWithRecovery(
    World& world, const std::vector<MapGLBObjectOverride>& overrides,
    bool recoveringBases)
{
    std::vector<bool> claimed(overrides.size(), false);
    std::vector<std::string> objectIds;
    objectIds.reserve(world.render().mesh.objects.size());
    for (const MapGLBObject& object : world.render().mesh.objects)
        objectIds.push_back(object.id);
    bool geometryChanged = false;
    for (MapGLBObject& object : world.render().mesh.objects) {
        glm::vec3 target = object.basePosition;
        glm::vec3 rotation(0.0f);
        glm::vec3 scale(1.0f);
        GLBObjectAuthoredV2& state = MapGLBAuthoredState::instance().ensure(
            &world.render().mesh, object.id, object.transform, object.basePosition);

        // Resident bases survive hot generation swaps. Prefer them over the
        // hot DLL's MapGLBAuthoredState, which is recreated empty on unload.
        AuthoredGLBBase& residentBase = world.render().authoredGLBBases[object.id];
        if (residentBase.positions.size() == object.vertexCount &&
            !residentBase.positions.empty()) {
            if (state.basePositions.size() != object.vertexCount) {
                state.basePositions = residentBase.positions;
                state.baseNormals = residentBase.normals;
                state.baseTransform = residentBase.transform;
            }
        } else if (state.basePositions.size() == object.vertexCount &&
                   !state.basePositions.empty()) {
            residentBase.positions = state.basePositions;
            residentBase.normals = state.baseNormals;
            residentBase.transform = state.baseTransform;
        }

        const int matchedIndex = resolveGLBOverrideIndex(
            object.id, object.name, object.nodeIndex, overrides, claimed,
            objectIds);
        const MapGLBObjectOverride* matched =
            matchedIndex >= 0 ? &overrides[matchedIndex] : nullptr;
        if (matchedIndex >= 0)
            claimed[matchedIndex] = true;
        if (matched) {
            target = matched->position;
            rotation = matched->rotation;
            scale = glm::max(matched->scale, glm::vec3(0.0001f));
            if (!matched->material.empty())
                object.materialName = matched->material;
        }
        state.position = target;
        state.rotation = rotation;
        state.scale = scale;
        state.material = matched ? matched->material : std::string{};
        state.visible = matched ? matched->visible : true;
        state.collision = matched ? matched->collision : true;
        state.deleted = matched ? matched->deleted : false;
        state.clone = matched ? matched->clone : false;
        state.authoredHidden = state.deleted || !state.visible;
        state.authoredCollisionHidden = state.deleted || !state.collision;
        // Mirror effective authored collision onto the object so every rebuild
        // path (buildCollisionMeshFromRenderMesh) excludes deleted/collision=false
        // nodes directly, including open geometry with solidId 0.
        object.collision = !(state.deleted || !state.collision);
        const size_t first = std::min(object.vertexFirst, world.render().mesh.verts.size());
        const size_t last = std::min(object.vertexFirst + object.vertexCount,
                                     world.render().mesh.verts.size());
        const bool rangeValid =
            object.vertexFirst < world.render().mesh.verts.size() &&
            object.vertexFirst + object.vertexCount <= world.render().mesh.verts.size();
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), target);
        transform = glm::rotate(transform, glm::radians(rotation.z),
                                glm::vec3(0, 0, 1));
        transform = glm::rotate(transform, glm::radians(rotation.y),
                                glm::vec3(0, 1, 0));
        transform = glm::rotate(transform, glm::radians(rotation.x),
                                glm::vec3(1, 0, 0));
        transform = glm::scale(transform, scale);
        transform = transform * glm::translate(glm::mat4(1.0f),
                                               -object.basePosition);
        if (state.basePositions.size() != object.vertexCount) {
            state.basePositions.clear();
            state.baseNormals.clear();
            state.basePositions.reserve(object.vertexCount);
            state.baseNormals.reserve(object.vertexCount);
            const bool recover = recoveringBases && matched;
            const glm::mat4 inverse = recover ? glm::inverse(transform)
                                              : glm::mat4(1.0f);
            const glm::mat3 inverseNormal = recover
                ? glm::transpose(glm::inverse(glm::mat3(transform)))
                : glm::mat3(1.0f);
            if (recover)
                state.baseTransform = inverse * object.transform;
            const size_t firstBase = std::min(object.vertexFirst,
                                              world.render().mesh.verts.size());
            const size_t lastBase = std::min(
                object.vertexFirst + object.vertexCount,
                world.render().mesh.verts.size());
            for (size_t i = firstBase; i < lastBase; ++i) {
                const Vertex& current = world.render().mesh.verts[i];
                state.basePositions.push_back(
                    recover ? glm::vec3(inverse * glm::vec4(current.pos, 1.0f))
                            : current.pos);
                const glm::vec3 normal = recover
                    ? inverseNormal * current.normal : current.normal;
                state.baseNormals.push_back(
                    glm::dot(normal, normal) > 0.000001f
                        ? glm::normalize(normal) : normal);
            }
        }
        residentBase.positions = state.basePositions;
        residentBase.normals = state.baseNormals;
        residentBase.transform = state.baseTransform;
        object.transform = transform * state.baseTransform;
        object.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        object.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        for (size_t i = first; i < last; ++i) {
            const size_t local = i - object.vertexFirst;
            const glm::vec3 base =
                local < state.basePositions.size()
                    ? state.basePositions[local]
                    : world.render().mesh.verts[i].pos;
            const glm::vec3 normal =
                local < state.baseNormals.size()
                    ? state.baseNormals[local]
                    : world.render().mesh.verts[i].normal;
            world.render().mesh.verts[i].pos =
                glm::vec3(transform * glm::vec4(base, 1.0f));
            const glm::mat3 normalMatrix(transform);
            const glm::vec3 transformed = normalMatrix * normal;
            if (glm::dot(transformed, transformed) > 0.000001f)
                world.render().mesh.verts[i].normal = glm::normalize(transformed);
            object.boundsMin = glm::min(object.boundsMin,
                                        world.render().mesh.verts[i].pos);
            object.boundsMax = glm::max(object.boundsMax,
                                        world.render().mesh.verts[i].pos);
        }
        if (!rangeValid) {
            object.boundsMin = object.basePosition;
            object.boundsMax = object.basePosition;
        }
        if (matched) {
            // Render culling uses batch bounds and the VBO only re-uploads on a
            // render revision change. Keep both in sync with the moved vertices
            // or a moved object becomes collidable but invisible.
            refreshBatchesForVertexRange(world, first, last);
            geometryChanged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.glb-object.applied", object.id,
                rangeValid ? "client GLB override applied" :
                             "client GLB override range invalid",
                0,
                nlohmann::json{{"side", "client"},
                               {"object", object.id},
                               {"name", object.name},
                               {"base_position", {object.basePosition.x,
                                                  object.basePosition.y,
                                                  object.basePosition.z}},
                               {"target_position", {target.x, target.y, target.z}},
                               {"rotation", {rotation.x, rotation.y, rotation.z}},
                               {"scale", {scale.x, scale.y, scale.z}},
                               {"deleted", matched->deleted},
                               {"visible", matched->visible},
                               {"vertex_first", object.vertexFirst},
                               {"vertex_count", object.vertexCount},
                               {"range_valid", rangeValid},
                               {"vertices_moved", rangeValid ? last - first : 0},
                               {"material", object.materialName}},
                 __FILE__, __LINE__, __FUNCTION__);
        }
    }
    logUnmatchedGLBOverrides(overrides, claimed, "client");
    if (geometryChanged)
        world.render().renderRevision++;
}

void applyGLBObjectOverrides(World& world,
                             const std::vector<MapGLBObjectOverride>& overrides)
{
    // This public path is also used by the map editor. If the authored state was
    // lost across a hot generation swap, recover pristine bases before applying.
    applyGLBObjectOverridesWithRecovery(
        world, overrides, world.render().authoredGeometryApplied);
}

void applyGLBObjectClones(World& world,
                          const std::vector<MapGLBObjectOverride>& overrides)
{
    for (const MapGLBObjectOverride& override : overrides) {
        if (!override.clone || override.deleted)
            continue;
        const std::string sourceId =
            !override.source.empty() ? override.source : override.id;
        MapGLBObject* source = nullptr;
        for (MapGLBObject& object : world.render().mesh.objects)
            if (object.id == sourceId) { source = &object; break; }
        if (!source)
            for (MapGLBObject& object : world.render().authoredObjects)
                if (object.id == sourceId) { source = &object; break; }
        if (!source || source->vertexCount == 0)
            continue;
        const GLBObjectAuthoredV2* sourceState =
            MapGLBAuthoredState::instance().find(&world.render().mesh, source->id);
        const std::vector<glm::vec3>* basePositions =
            sourceState && !sourceState->basePositions.empty()
                ? &sourceState->basePositions : nullptr;
        const std::vector<glm::vec3>* baseNormals =
            sourceState && !sourceState->baseNormals.empty()
                ? &sourceState->baseNormals : nullptr;
        const size_t first = world.render().mesh.verts.size();
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), override.position);
        transform = glm::rotate(transform, glm::radians(override.rotation.z),
                                glm::vec3(0, 0, 1));
        transform = glm::rotate(transform, glm::radians(override.rotation.y),
                                glm::vec3(0, 1, 0));
        transform = glm::rotate(transform, glm::radians(override.rotation.x),
                                glm::vec3(1, 0, 0));
        transform = glm::scale(transform,
                               glm::max(override.scale, glm::vec3(0.0001f)));
        transform = transform * glm::translate(glm::mat4(1.0f),
                                               -source->basePosition);
        MapGLBObject clone;
        clone.id = override.instanceId.empty() ? override.id : override.instanceId;
        clone.name = override.name.empty() ? source->name + "_clone" : override.name;
        clone.nodeIndex = -1;
        clone.basePosition = override.position;
        clone.transform = transform;
        clone.materialName = !override.material.empty()
            ? override.material : source->materialName;
        clone.vertexFirst = first;
        clone.vertexCount = source->vertexCount;
        clone.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        clone.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        for (size_t i = 0; i < source->vertexCount; ++i) {
            const glm::vec3 base = basePositions && i < basePositions->size()
                ? (*basePositions)[i]
                : world.render().mesh.verts[source->vertexFirst + i].pos;
            const glm::vec3 normal = baseNormals && i < baseNormals->size()
                ? (*baseNormals)[i]
                : world.render().mesh.verts[source->vertexFirst + i].normal;
            Vertex vertex = world.render().mesh.verts[source->vertexFirst + i];
            vertex.pos = glm::vec3(transform * glm::vec4(base, 1.0f));
            const glm::vec3 transformed = glm::mat3(transform) * normal;
            if (glm::dot(transformed, transformed) > 0.000001f)
                vertex.normal = glm::normalize(transformed);
            world.render().mesh.verts.push_back(vertex);
            clone.boundsMin = glm::min(clone.boundsMin, vertex.pos);
            clone.boundsMax = glm::max(clone.boundsMax, vertex.pos);
        }
        Mesh::Batch batch;
        batch.materialName = clone.materialName.empty()
            ? "default" : clone.materialName;
        batch.first = first;
        batch.count = clone.vertexCount;
        for (const Mesh::Batch& sourceBatch : world.render().mesh.batches)
            if (sourceBatch.first <= source->vertexFirst &&
                sourceBatch.first + sourceBatch.count > source->vertexFirst) {
                batch.texture = sourceBatch.texture;
                if (clone.materialName.empty())
                    batch.materialName = sourceBatch.materialName;
                break;
            }
        world.render().mesh.batches.push_back(batch);
        GLBObjectAuthoredV2& state = MapGLBAuthoredState::instance().ensure(
            &world.render().mesh, clone.id, clone.transform, clone.basePosition);
        state.position = override.position;
        state.rotation = override.rotation;
        state.scale = override.scale;
        state.material = clone.materialName;
        state.visible = override.visible;
        state.collision = override.collision;
        state.deleted = override.deleted;
        state.clone = true;
        state.authoredHidden = state.deleted || !state.visible;
        state.authoredCollisionHidden = state.deleted || !state.collision;
        clone.collision = override.collision && !override.deleted;
        const std::string cloneId = clone.id;
        world.render().authoredObjects.push_back(std::move(clone));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.glb-object.clone.created", sourceId,
            "client GLB source node cloned into authored geometry", 0,
            nlohmann::json{{"source", sourceId},
                           {"clone", cloneId},
                           {"vertex_first", first},
                           {"vertex_count", world.render().authoredObjects.back().vertexCount}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

void applyGLBObjectClones(MimitaNet::HeadlessWorld& world,
                          const std::vector<MapGLBObjectOverride>& overrides)
{
    for (const MapGLBObjectOverride& override : overrides) {
        if (!override.clone || override.deleted)
            continue;
        const std::string sourceId =
            !override.source.empty() ? override.source : override.id;
        const MimitaNet::HeadlessGLBObject* source = nullptr;
        for (const auto& object : world.rawGlbObjects)
            if (object.id == sourceId) { source = &object; break; }
        if (!source)
            for (const auto& object : world.glbObjects)
                if (object.id == sourceId) { source = &object; break; }
        if (!source || source->triangleCount == 0)
            continue;
        const size_t first = std::min(source->triangleFirst,
                                      world.rawTriangles.size());
        const size_t last = std::min(source->triangleFirst + source->triangleCount,
                                     world.rawTriangles.size());
        if (first >= last)
            continue;
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), override.position);
        transform = glm::rotate(transform, glm::radians(override.rotation.z),
                                glm::vec3(0, 0, 1));
        transform = glm::rotate(transform, glm::radians(override.rotation.y),
                                glm::vec3(0, 1, 0));
        transform = glm::rotate(transform, glm::radians(override.rotation.x),
                                glm::vec3(1, 0, 0));
        transform = glm::scale(transform,
                               glm::max(override.scale, glm::vec3(0.0001f)));
        transform = transform * glm::translate(glm::mat4(1.0f),
                                               -source->basePosition);
        MimitaNet::HeadlessGLBObject clone;
        clone.id = override.instanceId.empty() ? override.id : override.instanceId;
        clone.name = override.name.empty() ? source->name + "_clone" : override.name;
        clone.nodeIndex = -1;
        clone.basePosition = override.position;
        clone.position = override.position;
        clone.materialName = override.material;
        clone.triangleFirst = world.triangles.size();
        clone.triangleCount = static_cast<size_t>(last - first);
        clone.solidId = world.nextSolidId++;
        clone.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        clone.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        for (size_t i = first; i < last; ++i) {
            CollisionTriangle triangle = world.rawTriangles[i];
            triangle.a = glm::vec3(transform * glm::vec4(triangle.a, 1.0f));
            triangle.b = glm::vec3(transform * glm::vec4(triangle.b, 1.0f));
            triangle.c = glm::vec3(transform * glm::vec4(triangle.c, 1.0f));
            world.triangles.push_back(triangle);
            world.solidIds.push_back(
                (override.deleted || !override.collision)
                    ? kRemovedCollisionSolidId : clone.solidId);
            clone.boundsMin = glm::min(clone.boundsMin,
                glm::min(triangle.a, glm::min(triangle.b, triangle.c)));
            clone.boundsMax = glm::max(clone.boundsMax,
                glm::max(triangle.a, glm::max(triangle.b, triangle.c)));
        }
        world.glbObjects.push_back(clone);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.glb-object.clone.created", sourceId,
            "server GLB source node cloned into headless collision", 0,
            nlohmann::json{{"source", sourceId},
                           {"clone", clone.id},
                           {"triangle_first", clone.triangleFirst},
                           {"triangle_count", clone.triangleCount},
                           {"solid_id", clone.solidId}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

namespace {

void applyHeadlessGLBObjectOverridesImpl(
    MimitaNet::HeadlessWorld& world,
    const std::vector<MapGLBObjectOverride>& overrides,
    bool logEachObject)
{
    std::vector<bool> claimed(overrides.size(), false);
    std::vector<std::string> objectIds;
    objectIds.reserve(world.glbObjects.size());
    for (const MimitaNet::HeadlessGLBObject& object : world.glbObjects)
        objectIds.push_back(object.id);
    for (MimitaNet::HeadlessGLBObject& object : world.glbObjects) {
        glm::vec3 target = object.basePosition;
        glm::vec3 rotation(0.0f);
        glm::vec3 scale(1.0f);
        const int matchedIndex = resolveGLBOverrideIndex(
            object.id, object.name, object.nodeIndex, overrides, claimed,
            objectIds);
        const MapGLBObjectOverride* matched =
            matchedIndex >= 0 ? &overrides[matchedIndex] : nullptr;
        if (matchedIndex >= 0)
            claimed[matchedIndex] = true;
        if (matched) {
            target = matched->position;
            rotation = matched->rotation;
            scale = glm::max(matched->scale, glm::vec3(0.0001f));
            if (!matched->material.empty())
                object.materialName = matched->material;
        }
        const size_t first = std::min(object.triangleFirst, world.triangles.size());
        const size_t last = std::min(object.triangleFirst + object.triangleCount,
                                     world.triangles.size());
        const bool rangeValid =
            object.triangleFirst < world.triangles.size() &&
            object.triangleFirst + object.triangleCount <= world.triangles.size();
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), target);
        transform = glm::rotate(transform, glm::radians(rotation.z),
                                glm::vec3(0, 0, 1));
        transform = glm::rotate(transform, glm::radians(rotation.y),
                                glm::vec3(0, 1, 0));
        transform = glm::rotate(transform, glm::radians(rotation.x),
                                glm::vec3(1, 0, 0));
        transform = glm::scale(transform, scale);
        transform = transform * glm::translate(glm::mat4(1.0f),
                                               -object.basePosition);
        for (size_t i = first; i < last; ++i) {
            CollisionTriangle& triangle = world.triangles[i];
            triangle.a = glm::vec3(transform * glm::vec4(triangle.a, 1.0f));
            triangle.b = glm::vec3(transform * glm::vec4(triangle.b, 1.0f));
            triangle.c = glm::vec3(transform * glm::vec4(triangle.c, 1.0f));
            if (matched && (matched->deleted || !matched->collision) &&
                i < world.solidIds.size())
                world.solidIds[i] = kRemovedCollisionSolidId;
        }
        object.position = target;
        if (matched && logEachObject) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.glb-object.applied", object.id,
                rangeValid ? "server GLB override applied" :
                             "server GLB override range invalid",
                0,
                nlohmann::json{{"side", "server"},
                               {"object", object.id},
                               {"name", object.name},
                               {"base_position", {object.basePosition.x,
                                                  object.basePosition.y,
                                                  object.basePosition.z}},
                               {"target_position", {target.x, target.y, target.z}},
                               {"rotation", {rotation.x, rotation.y, rotation.z}},
                               {"scale", {scale.x, scale.y, scale.z}},
                               {"deleted", matched->deleted},
                               {"collision", matched->collision},
                               {"triangle_first", object.triangleFirst},
                               {"triangle_count", object.triangleCount},
                               {"range_valid", rangeValid},
                               {"triangles_moved", rangeValid ? last - first : 0},
                               {"material", object.materialName},
                               {"solid_id", object.solidId}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    logUnmatchedGLBOverrides(overrides, claimed, "server");
    if (!world.triangles.empty()) {
        world.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        world.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        for (const CollisionTriangle& triangle : world.triangles) {
            const glm::vec3 mn = glm::min(glm::min(triangle.a, triangle.b), triangle.c);
            const glm::vec3 mx = glm::max(glm::max(triangle.a, triangle.b), triangle.c);
            world.boundsMin = glm::min(world.boundsMin, mn);
            world.boundsMax = glm::max(world.boundsMax, mx);
        }
    }
}
}  // namespace

void applyGLBObjectOverrides(MimitaNet::HeadlessWorld& world,
                             const std::vector<MapGLBObjectOverride>& overrides)
{
    applyHeadlessGLBObjectOverridesImpl(world, overrides, true);
}

void clearAuthoredMapGeometry(World& world)
{
    if (!world.render().authoredGeometryApplied) return;
    if (world.render().mesh.verts.size() < world.render().authoredBaseVertexCount ||
        world.render().mesh.batches.size() < world.render().authoredBaseBatchCount) {
        world.render().authoredGeometryApplied = false;
        return;
    }
    world.render().mesh.verts.resize(world.render().authoredBaseVertexCount);
    world.render().mesh.batches.resize(world.render().authoredBaseBatchCount);
    world.render().authoredObjects.clear();
    // Collision is intentionally left intact: presentation-only rebuilds
    // (material/color/opacity/shape-preview) must not wipe the client's
    // collision mesh or leave collisionChunks pointing at freed triangles.
    // A full collision rebuild clears and rebuilds it below.
    world.render().renderRevision++;
}

bool applyAuthoredMapGeometry(World& world, const std::string& mapId,
                              const AuthoredGeometryOptions& options)
{
    if (!ensureMapLoaded(mapId)) return false;
    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();

    const bool recoveringBases = world.render().authoredGeometryApplied;
    if (world.render().authoredGeometryApplied)
        clearAuthoredMapGeometry(world);
    else {
        world.render().authoredBaseVertexCount = world.render().mesh.verts.size();
        world.render().authoredBaseBatchCount = world.render().mesh.batches.size();
        world.render().authoredGeometryApplied = true;
    }

    applyGLBObjectOverridesWithRecovery(world, config.glbObjects, recoveringBases);
    applyGLBObjectClones(world, config.glbObjects);

    size_t added = 0;
    for (const AuthoredBlock& block : config.blocks) {
        if (options.previewBlock &&
            (block.id == options.previewReplaceA ||
             block.id == options.previewReplaceB))
            continue;
        if (!block.enabled || !block.visible ||
            !finiteVec(block.position) || !finiteVec(block.size))
            continue;
        if (!block.anchored && MimitaEditor::authoredPhysicsPreviewActive())
            continue;
        if (block.size.x <= 0.0001f || block.size.y <= 0.0001f || block.size.z <= 0.0001f)
            continue;
        appendBlockMesh(world, block);
        ++added;
    }
    if (options.previewBlock)
    {
        appendBlockMesh(world, *options.previewBlock);
        ++added;
    }
    appendAuthoredChunkParts(world, config);

    StaticUnionStats unionStats;
    StaticUnionStats removalStats;
    if (options.rebuildCollision) {
        buildCollisionMeshFromRenderMesh(world);
        if (CollisionLodConfig::instance().staticSolidUnion())
            unionStaticSolidGroups(
                world.collision().collisionMesh.triangles, world.collision().collisionMesh.solidIds,
                CollisionLodConfig::instance().staticSolidUnionMaxTriangles(),
                &unionStats,
                CollisionLodConfig::instance().staticSolidUnionMaxSolids(),
                &world.collision().collisionMesh.triangleOwner);
        if (options.staticFaceRemoval && CollisionLodConfig::instance().staticFaceRemoval())
            removeFullyCoveredStaticTriangles(
                world.collision().collisionMesh.triangles, world.collision().collisionMesh.solidIds,
                &removalStats, &world.collision().collisionMesh.triangleOwner);
        buildCollisionChunks(world, nullptr);
    }
    world.render().renderRevision++;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-authored-geometry.applied", mapId,
        "authored block geometry applied to client world", 0,
        nlohmann::json{{"map", mapId},
                       {"block_count", config.blocks.size()},
                       {"applied_count", added},
                       {"world_mode", config.worldMode},
                       {"chunk_count", config.chunks.size()},
                       {"render_vertices", world.render().mesh.verts.size()},
                       {"collision_triangles", world.collision().collisionMesh.triangles.size()},
                       {"glb_override_count", config.glbObjects.size()},
                       {"static_union_solids", unionStats.unionSolids},
                       {"static_union_output_triangles", unionStats.unionOutputTriangles},
                       {"static_union_ms", unionStats.unionMs},
                       {"static_union_fallback", unionStats.unionFallback},
                       {"static_removed_triangles", removalStats.removedTriangles},
                       {"static_removal_fallback", removalStats.fallback},
                       {"rebuild_collision", options.rebuildCollision},
                       {"render_revision", world.render().renderRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    printf("[MAP AUTHORED] map=%s blocks=%zu applied=%zu verts=%zu tris=%zu revision=%llu\n",
           mapId.c_str(), config.blocks.size(), added,
           world.render().mesh.verts.size(), world.collision().collisionMesh.triangles.size(),
           (unsigned long long)world.render().renderRevision);
    return true;
}

namespace {

bool applyAuthoredMapGeometryHeadless(MimitaNet::HeadlessWorld& world,
                                      const std::string& mapId,
                                      bool allowStreamedFootprint,
                                      bool finalizeCollision)
{
    if (!ensureMapLoaded(mapId)) return false;
    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
    if (world.rawBaseValid) {
        world.triangles = world.rawTriangles;
        world.solidIds = world.rawSolidIds;
        world.glbObjects = world.rawGlbObjects;
        world.spawnPoints = world.rawSpawnPoints;
        world.boundsMin = world.rawBoundsMin;
        world.boundsMax = world.rawBoundsMax;
        world.nextSolidId = world.rawNextSolidId;
    }
    world.connectedFlatGround = false;
    for (const GenerationZone& zone : config.generationZones) {
        if (!allowStreamedFootprint || !config.generateWholeWorld ||
            !zone.enabled || zone.modeId != "connected_world" ||
            zone.repeatAxes.x == 0 || zone.repeatAxes.y == 0 ||
            zone.repeatAxes.z != 0) continue;
        bool valid = !config.chunks.empty();
        bool foundFloor = false;
        float floorZ = 0.0f;
        for (const AuthoredChunk& chunk : config.chunks) {
            if (!chunk.enabled) continue;
            for (const ChunkPart& part : chunk.parts) {
                if (!part.collision) continue;
                const float top = zone.origin.z + part.position.z +
                                  part.size.z * 0.5f;
                if (part.kind != "floor" || part.size.x != zone.cellSize.x ||
                    part.size.y != zone.cellSize.y ||
                    glm::length(part.rotationEuler) > 0.001f ||
                    (foundFloor && std::abs(top - floorZ) > 0.001f)) {
                    valid = false;
                    break;
                }
                floorZ = top;
                foundFloor = true;
            }
            if (!valid) break;
        }
        world.connectedFlatGround = valid && foundFloor;
        world.connectedFlatGroundZ = floorZ;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "world-stream.server-ground-config", mapId,
            world.connectedFlatGround ? "flat_floor_enabled" :
                                        "flat_floor_not_eligible", 0,
            {{"map", mapId}, {"enabled", world.connectedFlatGround},
             {"floor_z", floorZ}, {"chunks", config.chunks.size()}},
            __FILE__, __LINE__, __FUNCTION__);

        // Build the server-authoritative collision/spawn neighborhood from
        // the same authored chunk templates the client streams. This is the
        // fixed 60 Hz server's initial authoritative footprint; live streaming
        // around moving actors is a separate follow-up.
        std::vector<const AuthoredChunk*> candidates;
        for (const AuthoredChunk& chunk : config.chunks)
            if (chunk.enabled && !chunk.parts.empty())
                candidates.push_back(&chunk);
        std::vector<AuthoredChunk> modeChunks;
        if (allowStreamedFootprint) {
            MimitaWorldGen::WorldGenMode profile;
            std::string profileError;
            if (MimitaWorldGen::WorldGenLibrary::instance().loadMode(
                    mapId, profile, &profileError) &&
                MimitaWorldGen::WorldGenLibrary::instance().loadChunksForMode(
                    profile, modeChunks, &profileError)) {
                for (const AuthoredChunk& chunk : modeChunks) {
                    if (!chunk.enabled || chunk.parts.empty())
                        continue;
                    const bool shadowed = std::any_of(
                        candidates.begin(), candidates.end(),
                        [&chunk](const AuthoredChunk* authored) {
                            return authored && authored->id == chunk.id;
                        });
                    if (!shadowed)
                        candidates.push_back(&chunk);
                }
            }
        }
        if (candidates.empty())
            continue;
        // Keep the headless server's initial authored footprint bounded. Live
        // server collision streaming extends it around active actors after the
        // server is ready; building the full configured radius here delays
        // logger readiness and first join.
        constexpr int kServerInitialFootprintRadius = 4;
        const int radiusX = std::clamp(zone.streamRadius.x, 0,
                                       kServerInitialFootprintRadius);
        const int radiusY = std::clamp(zone.streamRadius.y, 0,
                                       kServerInitialFootprintRadius);
        size_t cells = 0;
        size_t partsAdded = 0;
        size_t spawnsAdded = 0;
        std::string deps;
        for (const std::string& dep : zone.chunkDependencies) {
            if (!deps.empty()) deps += ",";
            deps += dep;
        }

        auto addChunkInstance = [&](const AuthoredChunk& chunk,
                                    const glm::mat4& chunkTransform) {
            for (const ChunkPart& part : chunk.parts) {
                if (!part.collision) continue;
                MimitaNet::HeadlessWorld partWorld;
                buildBoxCollisionTriangles(partWorld.triangles, glm::vec3(0.0f),
                                           part.size * 0.5f);
                glm::mat4 rotation(1.0f);
                rotation = glm::rotate(rotation,
                    glm::radians(part.rotationEuler.z), glm::vec3(0, 0, 1));
                rotation = glm::rotate(rotation,
                    glm::radians(part.rotationEuler.y), glm::vec3(0, 1, 0));
                rotation = glm::rotate(rotation,
                    glm::radians(part.rotationEuler.x), glm::vec3(1, 0, 0));
                const glm::mat4 transform = chunkTransform *
                    glm::translate(glm::mat4(1.0f), part.position) * rotation;
                MimitaNet::appendHeadlessWorldInstance(world, partWorld,
                                                       transform, false);
                ++partsAdded;
            }
            for (const ChunkSpawnPoint& spawn : chunk.spawnPoints) {
                if (!spawn.enabled) continue;
                MimitaNet::ServerSpawnPoint point;
                point.position = glm::vec3(
                    chunkTransform * glm::vec4(spawn.position, 1.0f));
                point.tag = spawn.allowedActors;
                world.spawnPoints.push_back(std::move(point));
                ++spawnsAdded;
            }
        };

        if (zone.spacingMode == "connector" &&
            ModuleHost::instance().moduleLoaded("infinite-worldgen")) {
            std::vector<mimita_worldgen::ChunkV1> chunkViews;
            std::vector<mimita_worldgen::PartV1> partViews;
            std::vector<mimita_worldgen::ConnectorV1> connectorViews;
            std::vector<uint32_t> connectorOffsets;
            for (const AuthoredChunk* chunk : candidates) {
                mimita_worldgen::ChunkV1 view{};
                std::snprintf(view.id, sizeof(view.id), "%s",
                              chunk->id.c_str());
                view.boundsMin[0] = chunk->boundsMin.x;
                view.boundsMin[1] = chunk->boundsMin.y;
                view.boundsMin[2] = chunk->boundsMin.z;
                view.boundsMax[0] = chunk->boundsMax.x;
                view.boundsMax[1] = chunk->boundsMax.y;
                view.boundsMax[2] = chunk->boundsMax.z;
                view.enabled = chunk->enabled ? 1 : 0;
                view.partOffset = static_cast<uint32_t>(partViews.size());
                view.connectorOffset =
                    static_cast<uint32_t>(connectorViews.size());
                connectorOffsets.push_back(view.connectorOffset);
                for (const ChunkPart& part : chunk->parts) {
                    mimita_worldgen::PartV1 p{};
                    std::snprintf(p.id, sizeof(p.id), "%s", part.id.c_str());
                    p.position[0] = part.position.x;
                    p.position[1] = part.position.y;
                    p.position[2] = part.position.z;
                    p.size[0] = part.size.x;
                    p.size[1] = part.size.y;
                    p.size[2] = part.size.z;
                    partViews.push_back(p);
                }
                for (const AuthoredChunkConnector& connector :
                     chunk->connectors) {
                    mimita_worldgen::ConnectorV1 c{};
                    std::snprintf(c.id, sizeof(c.id), "%s",
                                  connector.id.c_str());
                    std::snprintf(c.side, sizeof(c.side), "%s",
                                  connector.side.c_str());
                    std::snprintf(c.orientation, sizeof(c.orientation), "%s",
                                  connector.orientation.c_str());
                    std::snprintf(c.role, sizeof(c.role), "%s",
                                  connector.role.c_str());
                    c.position[0] = connector.position.x;
                    c.position[1] = connector.position.y;
                    c.position[2] = connector.position.z;
                    c.radius = connector.radius;
                    connectorViews.push_back(c);
                }
                view.partCount =
                    static_cast<uint32_t>(partViews.size()) - view.partOffset;
                view.connectorCount =
                    static_cast<uint32_t>(connectorViews.size()) -
                    view.connectorOffset;
                chunkViews.push_back(view);
            }
            mimita_worldgen::TablesV1 tables{};
            tables.chunks = chunkViews.data();
            tables.chunkCount = static_cast<uint32_t>(chunkViews.size());
            tables.parts = partViews.data();
            tables.partCount = static_cast<uint32_t>(partViews.size());
            tables.connectors = connectorViews.data();
            tables.connectorCount =
                static_cast<uint32_t>(connectorViews.size());

            mimita_worldgen::ZoneV1 zoneView{};
            std::snprintf(zoneView.id, sizeof(zoneView.id), "%s",
                          zone.id.c_str());
            std::snprintf(zoneView.spacingMode, sizeof(zoneView.spacingMode),
                          "%s", zone.spacingMode.c_str());
            std::snprintf(zoneView.generatorVersion,
                          sizeof(zoneView.generatorVersion), "%s",
                          zone.generatorVersion.c_str());
            std::snprintf(zoneView.dependencies, sizeof(zoneView.dependencies),
                          "%s", deps.c_str());
            zoneView.seed = zone.seed;
            zoneView.repeatAxes[0] = zone.repeatAxes.x;
            zoneView.repeatAxes[1] = zone.repeatAxes.y;
            zoneView.repeatAxes[2] = zone.repeatAxes.z;
            zoneView.streamRadius[0] = zone.streamRadius.x;
            zoneView.streamRadius[1] = zone.streamRadius.y;
            zoneView.streamRadius[2] = zone.streamRadius.z;
            zoneView.connectorGap = zone.connectorGap;
            zoneView.maxBranchDepth = zone.maxBranchDepth;
            zoneView.allowCycles = zone.allowCycles ? 1 : 0;
            zoneView.allowCrossings = zone.allowCrossings ? 1 : 0;

            const float radiusMeters = static_cast<float>(std::max(
                {zone.streamRadius.x, zone.streamRadius.y,
                 zone.streamRadius.z, 1}));
            auto withinRadius = [&](const glm::vec3& boundsMin,
                                    const glm::vec3& boundsMax) {
                const glm::vec3 closest =
                    glm::clamp(zone.origin, boundsMin, boundsMax);
                return glm::dot(closest - zone.origin,
                                closest - zone.origin) <=
                       radiusMeters * radiusMeters;
            };
            auto placementKey = [](const glm::mat4& transform) {
                const int64_t values[3] = {
                    static_cast<int64_t>(std::llround(transform[3][0] * 100.0f)),
                    static_cast<int64_t>(std::llround(transform[3][1] * 100.0f)),
                    static_cast<int64_t>(std::llround(transform[3][2] * 100.0f)),
                };
                uint64_t hash = 1469598103934665603ull;
                const unsigned char* bytes =
                    reinterpret_cast<const unsigned char*>(values);
                for (size_t i = 0; i < sizeof(values); ++i) {
                    hash ^= bytes[i];
                    hash *= 1099511628211ull;
                }
                return hash;
            };

            struct Placed {
                int chunkIndex = -1;
                glm::mat4 transform{1.0f};
                glm::vec3 boundsMin{0.0f};
                glm::vec3 boundsMax{0.0f};
            };
            std::deque<Placed> queue;
            std::unordered_set<uint64_t> seen;
            mimita_worldgen::ResolveV1 seed{};
            seed.tables = &tables;
            seed.zone = zoneView;
            seed.zone.origin[0] = zone.origin.x;
            seed.zone.origin[1] = zone.origin.y;
            seed.zone.origin[2] = zone.origin.z;
            seed.requestKind = 0;
            seed.cell[0] = seed.cell[1] = seed.cell[2] = 0;
            if (ModuleHost::instance().worldgenResolve(&seed) && seed.outValid &&
                seed.outChunk >= 0) {
                Placed placed;
                placed.chunkIndex = seed.outChunk;
                std::memcpy(&placed.transform[0][0], seed.outTransform,
                            sizeof(float) * 16);
                placed.boundsMin = glm::vec3(seed.outBoundsMin[0],
                                             seed.outBoundsMin[1],
                                             seed.outBoundsMin[2]);
                placed.boundsMax = glm::vec3(seed.outBoundsMax[0],
                                             seed.outBoundsMax[1],
                                             seed.outBoundsMax[2]);
                seen.insert(placementKey(placed.transform));
                queue.push_back(placed);
            }
            constexpr size_t kServerInitialChunkCap = 64;
            while (!queue.empty() && cells < kServerInitialChunkCap) {
                const Placed placed = queue.front();
                queue.pop_front();
                const AuthoredChunk* chunk = candidates[placed.chunkIndex];
                if (!chunk)
                    continue;
                addChunkInstance(*chunk, placed.transform);
                ++cells;
                for (size_t connectorIndex = 0;
                     connectorIndex < chunk->connectors.size();
                     ++connectorIndex) {
                    mimita_worldgen::ResolveV1 request{};
                    request.tables = &tables;
                    request.zone = zoneView;
                    request.requestKind = 1;
                    request.parentChunk = placed.chunkIndex;
                    request.parentConnector = static_cast<int>(
                        connectorOffsets[placed.chunkIndex] + connectorIndex);
                    std::memcpy(request.parentTransform, &placed.transform[0][0],
                                sizeof(float) * 16);
                    if (!ModuleHost::instance().worldgenResolve(&request) ||
                        !request.outValid || request.outChunk < 0)
                        continue;
                    glm::mat4 transform(1.0f);
                    std::memcpy(&transform[0][0], request.outTransform,
                                sizeof(float) * 16);
                    const uint64_t key = placementKey(transform);
                    if (!seen.insert(key).second)
                        continue;
                    const glm::vec3 boundsMin(request.outBoundsMin[0],
                                              request.outBoundsMin[1],
                                              request.outBoundsMin[2]);
                    const glm::vec3 boundsMax(request.outBoundsMax[0],
                                              request.outBoundsMax[1],
                                              request.outBoundsMax[2]);
                    if (!withinRadius(boundsMin, boundsMax))
                        continue;
                    Placed child;
                    child.chunkIndex = request.outChunk;
                    child.transform = transform;
                    child.boundsMin = boundsMin;
                    child.boundsMax = boundsMax;
                    queue.push_back(child);
                }
            }
        } else {
            for (int cy = -radiusY; cy <= radiusY; ++cy)
                for (int cx = -radiusX; cx <= radiusX; ++cx) {
                    const glm::vec3 cellOrigin = zone.origin +
                        glm::vec3((float)cx * zone.cellSize.x,
                                  (float)cy * zone.cellSize.y, 0.0f);
                    const uint64_t hash = serverCellHash(
                        zone.seed, zone.generatorVersion, deps, cx, cy, 0);
                    const AuthoredChunk* chunk =
                        candidates[hash % candidates.size()];
                    ++cells;
                    addChunkInstance(*chunk,
                                     glm::translate(glm::mat4(1.0f), cellOrigin));
                }
        }
        std::string descriptorIdentity = mapId + "|" +
            std::to_string(zone.seed) + "|" + zone.generatorVersion + "|" +
            zone.ruleSet + "|" + deps;
        const uint64_t descriptorHash =
            std::hash<std::string>{}(descriptorIdentity);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "world-stream.identity", mapId,
            "server canonical world identity", 0,
            {{"side", "server"}, {"map", mapId}, {"seed", zone.seed},
             {"generator_version", zone.generatorVersion},
             {"descriptor_hash", descriptorHash}},
            __FILE__, __LINE__, __FUNCTION__);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "world-stream.server.cells", mapId,
            "server built authoritative chunk collision and spawn anchors", 0,
            {{"map", mapId}, {"cells", cells}, {"seed", zone.seed},
             {"generator_version", zone.generatorVersion},
             {"descriptor_hash", descriptorHash},
             {"parts_added", partsAdded}, {"spawns_added", spawnsAdded},
             {"radius", {radiusX, radiusY, 0}},
             {"triangles", world.triangles.size()}},
            __FILE__, __LINE__, __FUNCTION__);
        break;
    }
    applyHeadlessGLBObjectOverridesImpl(world, config.glbObjects,
                                        finalizeCollision);
    applyGLBObjectClones(world, config.glbObjects);
    gHeadlessBlockTailValid = true;
    gHeadlessBlockTailFirst = world.triangles.size();
    gHeadlessBlockTailCount = 0;
    size_t added = 0;
    for (const AuthoredBlock& block : config.blocks) {
        if (!block.enabled || !block.visible ||
            !finiteVec(block.position) || !finiteVec(block.size))
            continue;
        if (!block.anchored && MimitaEditor::authoredPhysicsPreviewActive())
            continue;
        if (block.size.x <= 0.0001f || block.size.y <= 0.0001f || block.size.z <= 0.0001f)
            continue;
        if (block.shape == "boolean")
        {
            std::vector<CollisionTriangle> booleanTriangles;
            std::string booleanError;
            if (!mapBooleanTriangles(block, booleanTriangles, booleanError))
                continue;
            const uint32_t solidId = block.collision
                ? makeBooleanExactSolidId(world.nextSolidId++)
                : kRemovedCollisionSolidId;
            for (const CollisionTriangle& triangle : booleanTriangles)
            {
                world.triangles.push_back(triangle);
                world.solidIds.push_back(solidId);
                world.boundsMin = glm::min(world.boundsMin,
                    glm::min(triangle.a, glm::min(triangle.b, triangle.c)));
                world.boundsMax = glm::max(world.boundsMax,
                    glm::max(triangle.a, glm::max(triangle.b, triangle.c)));
            }
            ++added;
            continue;
        }
        if (shape_geometry::isCurvedShape(block.shape))
        {
            MimitaNet::HeadlessWorld shape;
            if (!shape_geometry::buildShapeTriangles(block, shape.triangles))
                continue;
            const size_t firstTriangle = world.triangles.size();
            MimitaNet::appendHeadlessWorldInstance(
                world, shape, blockPlacement(block), false);
            if (!block.collision)
                for (size_t i = firstTriangle; i < world.solidIds.size(); ++i)
                    world.solidIds[i] = kRemovedCollisionSolidId;
            ++added;
            continue;
        }
        MimitaNet::HeadlessWorld cube;
        buildBoxCollisionTriangles(cube.triangles, glm::vec3(0.0f), block.size * 0.5f);
        const size_t firstTriangle = world.triangles.size();
        MimitaNet::appendHeadlessWorldInstance(world, cube, blockPlacement(block),
                                               false);
        if (!block.collision)
            for (size_t i = firstTriangle; i < world.solidIds.size(); ++i)
                world.solidIds[i] = kRemovedCollisionSolidId;
        ++added;
    }
    gHeadlessBlockTailCount = world.triangles.size() - gHeadlessBlockTailFirst;
    size_t chunkPartsAdded = 0;
    if (config.worldMode == "static" || config.worldMode == "mixed") {
        for (const AuthoredChunk& chunk : config.chunks) {
            if (!chunk.enabled || !chunk.visible)
                continue;
            const float yaw = glm::radians(chunk.yaw);
            const float c = std::cos(yaw);
            const float s = std::sin(yaw);
            for (const ChunkPart& part : chunk.parts) {
                if (!part.visible || !part.collision)
                    continue;
                AuthoredBlock block;
                block.position = chunk.origin + glm::vec3(
                    part.position.x * c - part.position.y * s,
                    part.position.x * s + part.position.y * c,
                    part.position.z);
                block.size = part.size;
                block.rotationEuler = part.rotationEuler;
                block.rotationEuler.z += chunk.yaw;
                MimitaNet::HeadlessWorld cube;
                buildBoxCollisionTriangles(cube.triangles, glm::vec3(0.0f),
                                           block.size * 0.5f);
                MimitaNet::appendHeadlessWorldInstance(
                    world, cube, blockPlacement(block), false);
                ++chunkPartsAdded;
            }
        }
    }

    StaticUnionStats unionStats;
    StaticUnionStats removalStats;
    if (finalizeCollision)
        MimitaNet::finalizeHeadlessWorldCollision(world, &unionStats,
                                                  &removalStats);
    else
        MimitaNet::buildHeadlessCollisionChunksWithoutSubGrids(world);
    if (finalizeCollision)
        gHeadlessBlockTailValid = false;  // LOD rewrote the authored tail indices

    // Authored spawnpoint entities extend the GLB spawn list. The base count
    // keeps repeated map rebuilds from duplicating them.
    if (!world.authoredSpawnPointsApplied) {
        world.authoredSpawnPointBaseCount = world.spawnPoints.size();
        world.authoredSpawnPointsApplied = true;
    } else {
        world.spawnPoints.resize(world.authoredSpawnPointBaseCount);
    }
    size_t spawnsAdded = 0;
    for (const MapEntity& entity : config.entities) {
        if (!entity.enabled || entity.type != "spawnpoint") continue;
        if (!finiteVec(entity.position)) continue;
        MimitaNet::ServerSpawnPoint spawn;
        spawn.position = entity.position;
        spawn.yaw = glm::radians(entity.yaw);
        spawn.tag = entity.tag.empty() ? entity.id : entity.tag;
        world.spawnPoints.push_back(std::move(spawn));
        ++spawnsAdded;
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-authored-geometry.applied", mapId,
        "authored block geometry applied to headless world", 0,
        nlohmann::json{{"map", mapId},
                       {"block_count", config.blocks.size()},
                       {"applied_count", added},
                       {"chunk_part_count", chunkPartsAdded},
                       {"world_mode", config.worldMode},
                       {"authored_spawn_count", spawnsAdded},
                       {"spawn_points", world.spawnPoints.size()},
                       {"collision_triangles", world.triangles.size()},
                       {"raw_triangles", world.rawTriangles.size()},
                       {"raw_base", world.rawBaseValid},
                       {"glb_override_count", config.glbObjects.size()},
                       {"static_removed_triangles", unionStats.removedTriangles},
                       {"static_removal_fallback", removalStats.fallback},
                       {"finalize_collision", finalizeCollision},
                       {"headless", true}},
        __FILE__, __LINE__, __FUNCTION__);
    printf("[MAP AUTHORED] headless map=%s blocks=%zu applied=%zu spawns=+%zu total_spawns=%zu tris=%zu\n",
           mapId.c_str(), config.blocks.size(), added, spawnsAdded,
           world.spawnPoints.size(), world.triangles.size());
    return true;
}

}  // namespace

bool applyAuthoredMapGeometry(MimitaNet::HeadlessWorld& world,
                              const std::string& mapId,
                              bool allowStreamedFootprint)
{
    return applyAuthoredMapGeometryHeadless(world, mapId,
                                            allowStreamedFootprint, true);
}

bool rebuildAuthoredBlocksForAuthority(MimitaNet::HeadlessWorld& world,
                                       const std::string& mapId,
                                       bool allowStreamedFootprint)
{
    // Restore the pristine GLB base and re-append the authored tail without the
    // whole-world collision LOD pass. The authoritative triangle set is the
    // same geometry the editor shows; LOD can be reapplied by the next full
    // rebuild.
    if (!world.rawBaseValid)
        return false;
    return applyAuthoredMapGeometryHeadless(world, mapId,
                                            allowStreamedFootprint, false);
}

bool authoredMapGeometrySelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) {
        ok = false;
        report += "FAIL: " + why + "\n";
    };

    const std::string mapId = "zz_authored_geometry_selftest";
    const std::string path = MapConfigRegistry::pathForMap(mapId);
    {
        std::ofstream out(path);
        out << R"({
  "blocks": [
    {"id":"b1","shape":"box","position":[2,3,4],"size":[2,2,2],
     "rotationEuler":[0,0,0],"material":"","enabled":true,"tags":["test"]}
  ],
  "entities": [
    {"id":"sp1","type":"spawnpoint","tag":"attackers","position":[5,6,7],
     "yaw":90,"enabled":true}
  ]
})";
    }
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    if (!registry.load(mapId)) fail("selftest map failed to load");
    if (registry.current().blocks.size() != 1) fail("block was not parsed");

    World world;
    world.render().mesh.verts.push_back({{0, 0, 0}, {0, 0, 1}, {0, 0}});
    world.render().mesh.verts.push_back({{1, 0, 0}, {0, 0, 1}, {1, 0}});
    world.render().mesh.verts.push_back({{0, 1, 0}, {0, 0, 1}, {0, 1}});
    Mesh::Batch base;
    base.first = 0;
    base.count = 3;
    world.render().mesh.batches.push_back(base);
    CollisionTriangle tri;
    tri.a = {0, 0, 0};
    tri.b = {1, 0, 0};
    tri.c = {0, 1, 0};
    tri.normal = {0, 0, 1};
    world.collision().collisionMesh.triangles.push_back(tri);
    buildCollisionChunks(world, nullptr);

    const size_t baseVerts = world.render().mesh.verts.size();
    const size_t baseTris = world.collision().collisionMesh.triangles.size();
    if (!applyAuthoredMapGeometry(world, mapId)) fail("applyAuthoredMapGeometry failed");
    if (world.render().mesh.verts.size() != baseVerts + 36) fail("authored block mesh count");
    if (world.collision().collisionMesh.triangles.size() != baseTris + 12) fail("authored block collision count");
    if (world.render().authoredBaseVertexCount != baseVerts) fail("authored base vertex count");

    if (!applyAuthoredMapGeometry(world, mapId)) fail("authored rebuild failed");
    if (world.render().mesh.verts.size() != baseVerts + 36) fail("authored rebuild duplicated geometry");

    // Authored spawnpoint entities extend the headless spawn list once per
    // rebuild and never duplicate the GLB base entries.
    {
        MimitaNet::HeadlessWorld headless;
        MimitaNet::ServerSpawnPoint baseSpawn;
        baseSpawn.position = glm::vec3(0.0f);
        baseSpawn.tag = "spawnpoint.base";
        headless.spawnPoints.push_back(baseSpawn);
        if (!applyAuthoredMapGeometry(headless, mapId)) fail("headless authored apply failed");
        if (headless.spawnPoints.size() != 2) fail("authored spawnpoint not appended");
        if (!applyAuthoredMapGeometry(headless, mapId)) fail("headless authored rebuild failed");
        if (headless.spawnPoints.size() != 2) fail("authored spawnpoint duplicated on rebuild");
    }

    // GLB object translation overrides must apply, drive an incremental
    // collision refresh, and restore when the override is removed (undo).
    {
        World glbWorld;
        glbWorld.render().mesh.verts.push_back({{0, 0, 0}, {0, 0, 1}, {0, 0}});
        glbWorld.render().mesh.verts.push_back({{1, 0, 0}, {0, 0, 1}, {1, 0}});
        glbWorld.render().mesh.verts.push_back({{0, 1, 0}, {0, 0, 1}, {0, 1}});
        Mesh::Batch batch;
        batch.first = 0;
        batch.count = 3;
        glbWorld.render().mesh.batches.push_back(batch);
        MapGLBObject object;
        object.id = "node:0";
        object.name = "SyntheticNode";
        object.transform = glm::mat4(1.0f);
        object.basePosition = glm::vec3(0.0f);
        object.boundsMin = glm::vec3(0.0f);
        object.boundsMax = glm::vec3(1.0f, 1.0f, 0.0f);
        object.vertexFirst = 0;
        object.vertexCount = 3;
        glbWorld.render().mesh.objects.push_back(object);
        buildCollisionMeshFromRenderMesh(glbWorld);
        buildCollisionChunks(glbWorld, nullptr);
        const AABB oldBounds{object.boundsMin, object.boundsMax};
        std::vector<MapGLBObjectOverride> overrides;
        overrides.push_back({"node:0", "SyntheticNode", glm::vec3(5.0f, 0.0f, 0.0f)});
        applyGLBObjectOverrides(glbWorld, overrides);
        if (std::abs(glbWorld.render().mesh.verts[0].pos.x - 5.0f) > 0.001f)
            fail("glb override did not translate render vertices");
        const AABB movedBounds{glbWorld.render().mesh.objects[0].boundsMin,
                               glbWorld.render().mesh.objects[0].boundsMax};
        updateCollisionForMovedObject(glbWorld, oldBounds, movedBounds);
        if (glbWorld.collision().collisionMesh.triangles.empty() ||
            std::abs(glbWorld.collision().collisionMesh.triangles[0].a.x - 5.0f) > 0.001f)
            fail("glb override did not update collision");
        applyGLBObjectOverrides(glbWorld, {});
        if (std::abs(glbWorld.render().mesh.verts[0].pos.x) > 0.001f)
            fail("removing glb override did not restore the base position");
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);
    registry.load("zombietower4");

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

namespace {

void setNodeCollisionHidden(World& world, const MapGLBObject& object,
                            bool hidden)
{
    if (object.collisionSolidId == 0)
        return;
    CollisionMeshCache& collision = world.collision().collisionMesh;
    if (collision.hidden.size() != collision.triangles.size())
        collision.hidden.assign(collision.triangles.size(), 0);
    const uint8_t value = hidden ? 1 : 0;
    for (size_t i = 0; i < collision.solidIds.size() && i < collision.hidden.size();
         ++i)
        if (collision.solidIds[i] == object.collisionSolidId)
            collision.hidden[i] = value;
}

} // namespace

bool hideDestructibleMapNode(World& world, int nodeIndex,
                            unsigned int* textureHandle)
{
    const auto object = std::find_if(world.render().mesh.objects.begin(),
        world.render().mesh.objects.end(), [nodeIndex](const MapGLBObject& candidate) {
            return candidate.nodeIndex == nodeIndex;
        });
    if (object == world.render().mesh.objects.end() || object->vertexCount == 0 ||
        object->vertexFirst + object->vertexCount > world.render().mesh.verts.size())
        return false;
    if (textureHandle)
        for (const Mesh::Batch& batch : world.render().mesh.batches)
            if (batch.first <= object->vertexFirst &&
                batch.first + batch.count > object->vertexFirst)
            {
                *textureHandle = batch.texture;
                break;
            }
    if (object->hidden)
        return true;
    const auto start = std::chrono::steady_clock::now();
    object->hidden = true;
    setNodeCollisionHidden(world, *object, true);
    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Verbose,
        "world.destructible-map-hide", std::to_string(nodeIndex),
        "authored map node hidden without a full-map rebuild", 0,
        {{"node", nodeIndex}, {"solid", object->collisionSolidId},
         {"hidden_triangles", world.collision().collisionMesh.hidden.size()},
         {"ms", ms}});
    return true;
}

bool restoreDestructibleMapNode(World& world, int nodeIndex)
{
    const auto object = std::find_if(world.render().mesh.objects.begin(),
        world.render().mesh.objects.end(), [nodeIndex](const MapGLBObject& candidate) {
            return candidate.nodeIndex == nodeIndex;
        });
    if (object == world.render().mesh.objects.end() || !object->hidden)
        return false;
    const auto start = std::chrono::steady_clock::now();
    object->hidden = false;
    setNodeCollisionHidden(world, *object, false);
    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Verbose,
        "world.destructible-map-restore", std::to_string(nodeIndex),
        "authored map node restored without a full-map rebuild", 0,
        {{"node", nodeIndex}, {"solid", object->collisionSolidId},
         {"ms", ms}});
    return true;
}
// map-authored-parity: saved for batch build 2026-11-27T01:45Z
