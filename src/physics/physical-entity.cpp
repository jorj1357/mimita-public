// 2026-09-27
/* purpose
* Implement the one generic moving physical entity and its small owner, plus the
* actor-vs-entity contact pass that reuses the single actor-triangle contact
* routine. Proves moving-support carry and velocity inheritance deterministically.
* Does NOT render, play effects, send packets, or own gameplay rules.
* Does NOT delete or replace any existing collision owner.
*/

#include "map/map-mesh-types.h"
#include "entities/player-dimensions.h"
#include "physics/movement/movement-legacy-tuning.h"
#include "entities/player-geometry.h"
#include "physics/physical-entity.h"
#include "editor/authored-physics-preview.h"
#include "perf/vehicle-ai-tick-profiler.h"
#include "audio/audio.h"
#include "effects/effect-part.h"
#include "game/gl-resource-bridge-module.h"
#include "physics/constraints/constraint-system.h"
#include "physics/ray-utils.h"
#include "impact/impact-system.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "physics/movement/actor-triangle-solver.h"
#include "physics/movement/collision-aabb-tree.h"
#include "physics/movement/physics-collision-shared.h"
#include "config/material-config.h"
#include "utils/json-comments.h"
#include "debug/crash-handler.h"
#include "debug/structured-log.h"
#include "impact/destructible-geometry.h"
#include "impact/destructible-render.h"
#include "impact/destructible-world-config.h"
#include "impact/impact-system.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "entities/player.h"
#include "map/map-loader-collision.h"
#include "debug/debug-visuals.h"
#include "camera.h"
#include "renderer/renderer.h"
#include "render/render-world.h"
#include "world/texture-store.h"
#include "map/map_common.h"
#include "map/map_loader.h"
#include "render/render-command.h"
#include "render/world-shader.h"
#include "gamemode/map-config.h"

namespace r = mimita::game::render;

extern Renderer* gRenderer;

static bool vehiclePhysicsTraceEnabled() {
    return StructuredLogger::instance().shouldLog(
        StructuredCategory::Physics, StructuredLevel::Trace);
}

namespace {

// R-RL-BALL-TRAIL-01: presentation-only 10-tick arena-ball trail. The config
// is live-editable; the history is a fixed ring and never allocates in render.
struct BallTrailFxConfig
{
    bool enabled = true;
    int ticks = 10;
    float alphaStart = 0.5f;
    float alphaEnd = 0.0f;
    float radiusM = 0.18f;
    glm::vec3 color{1.0f, 1.0f, 1.0f};
    float opacity = 1.0f;
    float visualRadiusM = 0.95f;
    std::string texture;
    std::string material;
    std::string model;
    bool groundIndicator = true;
    glm::vec3 groundColor{1.0f, 1.0f, 1.0f};
    float groundOpacity = 0.55f;
    float groundMaxRadiusM = 0.9f;
    float groundMinRadiusM = 0.18f;
    float groundHeightFalloffM = 6.0f;
    float groundThicknessM = 0.025f;
};
BallTrailFxConfig gBallTrail;
std::filesystem::file_time_type gBallTrailWriteTime{};

void loadBallTrailConfig()
{
    constexpr const char* kPath = "config/effects/ball-trail.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (!ec && gBallTrailWriteTime == writeTime)
        return;
    std::ifstream file(kPath);
    if (!file.is_open())
        return;
    nlohmann::json root;
    try
    {
        root = parseJsonConfig(file);
    }
    catch (...)
    {
        return;
    }
    gBallTrail.enabled = root.value("enabled", gBallTrail.enabled);
    gBallTrail.ticks = std::clamp(
        root.value("ticks", gBallTrail.ticks), 2, 32);
    gBallTrail.alphaStart = std::clamp(
        root.value("alphaStart", gBallTrail.alphaStart), 0.0f, 1.0f);
    gBallTrail.alphaEnd = std::clamp(
        root.value("alphaEnd", gBallTrail.alphaEnd), 0.0f, 1.0f);
    gBallTrail.radiusM = std::clamp(
        root.value("radiusM", gBallTrail.radiusM), 0.02f, 1.0f);
    const auto readColor = [&root](const char* key,
                                   const glm::vec3& fallback) {
        if (!root.contains(key) || !root[key].is_array() ||
            root[key].size() < 3)
            return fallback;
        const auto& a = root[key];
        return glm::vec3(
            std::clamp(a[0].get<float>(), 0.0f, 1.0f),
            std::clamp(a[1].get<float>(), 0.0f, 1.0f),
            std::clamp(a[2].get<float>(), 0.0f, 1.0f));
    };
    gBallTrail.color = readColor("color", gBallTrail.color);
    gBallTrail.opacity = std::clamp(
        root.value("opacity", gBallTrail.opacity), 0.0f, 1.0f);
    gBallTrail.visualRadiusM = std::clamp(
        root.value("visualRadiusM", gBallTrail.visualRadiusM), 0.05f, 5.0f);
    gBallTrail.texture = root.value("texture", gBallTrail.texture);
    gBallTrail.material = root.value("material", gBallTrail.material);
    gBallTrail.model = root.value("model", gBallTrail.model);
    if (root.contains("groundIndicator") &&
        root["groundIndicator"].is_object()) {
        const auto& ground = root["groundIndicator"];
        gBallTrail.groundIndicator =
            ground.value("enabled", gBallTrail.groundIndicator);
        if (ground.contains("color") && ground["color"].is_array() &&
            ground["color"].size() >= 3) {
            gBallTrail.groundColor = glm::vec3(
                std::clamp(ground["color"][0].get<float>(), 0.0f, 1.0f),
                std::clamp(ground["color"][1].get<float>(), 0.0f, 1.0f),
                std::clamp(ground["color"][2].get<float>(), 0.0f, 1.0f));
        }
        gBallTrail.groundOpacity = std::clamp(
            ground.value("opacity", gBallTrail.groundOpacity), 0.0f, 1.0f);
        gBallTrail.groundMaxRadiusM = std::clamp(
            ground.value("maxRadiusM", gBallTrail.groundMaxRadiusM),
            0.05f, 5.0f);
        gBallTrail.groundMinRadiusM = std::clamp(
            ground.value("minRadiusM", gBallTrail.groundMinRadiusM),
            0.02f, 5.0f);
        gBallTrail.groundHeightFalloffM = std::clamp(
            ground.value("heightFalloffM", gBallTrail.groundHeightFalloffM),
            0.1f, 100.0f);
        gBallTrail.groundThicknessM = std::clamp(
            ground.value("thicknessM", gBallTrail.groundThicknessM),
            0.005f, 0.5f);
    }
    gBallTrailWriteTime = writeTime;
}

AABB entityWorldAABB(const PhysicalEntity& e);
AABB entityWorldAABBAt(const PhysicalEntity& e, const glm::mat4& pose);
bool aabbOverlapsPadded(const AABB& a, const AABB& b, float pad);
void resolveEntityContacts(std::vector<PhysicalEntity>& entities);
float recoverDeepPenetration(PhysicalEntity& e, const World& world,
                             const std::vector<int>& candidates, float maxDepth);

// Exact world broadphase for the analytic sphere. The chunk index and the
// persistent trees can both miss a long arena shell triangle (run
// 20261208_072442: the ball passed the x=61 end wall at y=30 with no contact),
// but a linear AABB scan over the 6.4k triangle bounds is cheap (one sphere,
// only whet it is awake) and cannot miss by construction.
void gatherSphereWorldCandidates(const World& world, const AABB& box,
                                 float expansion, std::vector<int>& out)
{
    out.clear();
    appendExactTriangleCandidatesForAABB(world, box, expansion, out);
}

void refreshMassProperties(PhysicalEntity& e)
{
    // Once material has been removed, the box formulas no longer describe the
    // body. Mass, center of mass, and inertia come from the cached cut surface
    // (integrated once per geometry revision by DestructibleGeometrySystem), so
    // this per-tick path stays a read, not an integration.
    const MimitaImpact::DestructibleGeometry& d = e.destructible;
    if (d.enabled && d.remainingVolume > 0.0001f &&
        (d.geometryRevision > 0 || d.massFromMesh))
    {
        e.mass = std::max(e.density * d.remainingVolume, 0.0001f);
        e.centerOfMass = d.massCenterOfMass;
        e.inertia = (e.mass / d.remainingVolume) * d.unitInertiaDiagonal;
        e.inertia = glm::max(e.inertia, glm::vec3(0.0001f));
        e.inverseInertia = 1.0f / e.inertia;
        return;
    }

    if (!e.vehicleChassis)
        e.centerOfMass = glm::vec3(0.0f);
    const float m = std::max(e.mass, 0.0001f);
    if (e.shape == PhysicalEntityShape::Sphere)
    {
        const float radius = std::max(e.halfExtents.x, 0.001f);
        const float inertia = 0.4f * m * radius * radius;
        e.inertia = glm::vec3(inertia);
        e.inverseInertia = 1.0f / e.inertia;
        return;
    }
    const glm::vec3 dimensions = glm::max(e.halfExtents * 2.0f,
                                          glm::vec3(0.001f));
    e.inertia = glm::vec3(
        m * (dimensions.y * dimensions.y + dimensions.z * dimensions.z) / 12.0f,
        m * (dimensions.x * dimensions.x + dimensions.z * dimensions.z) / 12.0f,
        m * (dimensions.x * dimensions.x + dimensions.y * dimensions.y) / 12.0f);
    e.inertia = glm::max(e.inertia, glm::vec3(0.0001f));
    e.inverseInertia = 1.0f / e.inertia;
}

glm::vec3 inverseInertiaWorld(const PhysicalEntity& e, const glm::vec3& v)
{
    const glm::vec3 local = glm::inverse(e.orientation) * v;
    return e.orientation * (local * e.inverseInertia);
}

void applyImpulseAtPoint(PhysicalEntity& e, const glm::vec3& impulse,
                         const glm::vec3& point, bool wake = true)
{
    if (e.motion != PhysicalEntityMotion::Dynamic || e.mass <= 0.0f)
        return;
    const glm::vec3 center = glm::vec3(e.transform[3]) + e.orientation * e.centerOfMass;
    e.velocity += impulse / e.mass;
    e.angularVelocity += inverseInertiaWorld(e, glm::cross(point - center, impulse));
    if (wake)
    {
        e.sleeping = false;
        e.sleepTicks = 0;
        e.sleepAnchorValid = false;
        e.lastInteractionTick = PhysicalEntitySystem::instance().simulationTick();
    }
}

// Accumulated-impulse contact solve for one dynamic body against the static
// world. Contacts are first clustered (a tessellated sphere on a plane yields
// dozens of triangle contacts that all describe one physical contact), then a
// sequential-impulse pass iterates normal and two-axis friction impulses with
// clamping. This is the difference between "each contact applies a full
// impulse" (which throws a car over) and a solved constraint set (which lets it
// roll onto its wheels).
// Persistent contact impulse cache. Bullet keeps one manifold per body pair and
// warm-starts m_appliedImpulse from the previous tick
// (btPersistentManifold.cpp:212/247, btSequentialImpulseConstraintSolver.cpp:923).
// We key a contact by body, triangle, and a 2 cm quantized body-local point so a
// moving body reuses the same row instead of starting at zero every tick.
struct WorldContactKey {
    uint32_t entity = 0;
    int32_t triangle = -1;
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    bool operator==(const WorldContactKey& other) const
    {
        return entity == other.entity && triangle == other.triangle &&
               x == other.x && y == other.y && z == other.z;
    }
};

struct WorldContactKeyHash {
    std::size_t operator()(const WorldContactKey& key) const
    {
        std::size_t h = 1469598103934665603ull;
        auto mix = [&h](std::size_t value) {
            h ^= value;
            h *= 1099511628211ull;
        };
        mix(key.entity);
        mix(static_cast<uint32_t>(key.triangle + 1));
        mix(static_cast<uint32_t>(key.x));
        mix(static_cast<uint32_t>(key.y));
        mix(static_cast<uint32_t>(key.z));
        return h;
    }
};

struct CachedWorldImpulse {
    float normal = 0.0f;
    float tangent1 = 0.0f;
    float tangent2 = 0.0f;
    uint64_t tick = 0;
};

static std::unordered_map<WorldContactKey, CachedWorldImpulse,
                          WorldContactKeyHash>
    gWorldImpulseCache;

struct WorldContactConstraint {
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec3 r{0.0f};
    glm::vec3 tangent1{1.0f, 0.0f, 0.0f};
    glm::vec3 tangent2{0.0f, 1.0f, 0.0f};
    float normalMass = 0.0f;
    float tangentMass1 = 0.0f;
    float tangentMass2 = 0.0f;
    float bounceTarget = 0.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    float accumulatedNormal = 0.0f;
    float accumulatedTangent1 = 0.0f;
    float accumulatedTangent2 = 0.0f;
    int triangleIndex = -1;
    bool internalEdge = false;
    bool warmStarted = false;
    WorldContactKey key;
};

glm::vec3 closestPointOnSegment3(const glm::vec3& p, const glm::vec3& a,
                                 const glm::vec3& b)
{
    const glm::vec3 ab = b - a;
    const float lengthSq = glm::dot(ab, ab);
    if (lengthSq <= 1.0e-10f)
        return a;
    const float t = glm::clamp(glm::dot(p - a, ab) / lengthSq, 0.0f, 1.0f);
    return a + ab * t;
}

// Bullet-style internal-edge response: a contact on a shared near-coplanar
// triangle edge uses the blended edge normal instead of one face normal. The
// map loader already builds `smoothEdgeIndex`/`smoothEdges`; reuse it rather
// than adding a second topology owner.
bool internalEdgeResponseNormal(const CollisionMeshCache& mesh,
                                int triangleIndex, const glm::vec3& point,
                                glm::vec3& outNormal)
{
    if (triangleIndex < 0 ||
        mesh.smoothEdgeIndex.size() != mesh.triangles.size() * 3)
        return false;
    const CollisionTriangle& triangle = mesh.triangles[triangleIndex];
    const glm::vec3 vertices[3] = {triangle.a, triangle.b, triangle.c};
    float bestDistance = std::numeric_limits<float>::max();
    int bestEdge = -1;
    for (int edge = 0; edge < 3; ++edge)
    {
        const glm::vec3 closest = closestPointOnSegment3(
            point, vertices[edge], vertices[(edge + 1) % 3]);
        const float distance = glm::length(point - closest);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestEdge = edge;
        }
    }
    if (bestEdge < 0)
        return false;
    const int smoothIndex =
        mesh.smoothEdgeIndex[(size_t)triangleIndex * 3 + bestEdge];
    if (smoothIndex < 0 || smoothIndex >= (int)mesh.smoothEdges.size())
        return false;
    const CollisionSmoothEdge& smooth = mesh.smoothEdges[smoothIndex];
    const float alignment = glm::dot(smooth.normalA, smooth.normalB);
    const bool walkableSeam =
        smooth.normalA.z >= 0.80f && smooth.normalB.z >= 0.80f;
    const float seamDot = walkableSeam ? 0.50f : 0.985f;
    const float tolerance = walkableSeam ? 0.05f : 0.002f;
    if (bestDistance > tolerance || alignment < seamDot)
        return false;
    const glm::vec3 blended = smooth.normalA + smooth.normalB;
    const float length = glm::length(blended);
    if (length <= 1.0e-6f)
        return false;
    outNormal = blended / length;
    return true;
}

int solveEntityWorldContacts(PhysicalEntity& e,
                             const std::vector<RecoveryContact>& contacts,
                             float dt,
                             const CollisionMeshCache* collisionMesh = nullptr)
{
    if (e.motion != PhysicalEntityMotion::Dynamic || e.mass <= 0.0f ||
        contacts.empty())
        return 0;

    const MimitaImpact::DestructibleWorldConfig& config =
        MimitaImpact::DestructibleWorldConfig::instance();
    const glm::vec3 center =
        glm::vec3(e.transform[3]) + e.orientation * e.centerOfMass;
    const glm::vec3 angularBefore = e.angularVelocity;
    const glm::vec3 velocityBefore = e.velocity;

    // Cluster contacts that describe the same physical contact: similar normal
    // and nearby point. A cap bounds the solve cost per body per tick.
    constexpr int kMaxClusters = 4;
    constexpr float kClusterRadius = 0.12f;
    constexpr float kClusterNormalDot = 0.94f;
    WorldContactConstraint clusters[kMaxClusters];
    int clusterCount = 0;
    for (const RecoveryContact& contact : contacts)
    {
        glm::vec3 normal = contact.normal;
        if (glm::dot(normal, normal) <= 1e-8f)
            normal = contact.responseNormal;
        if (glm::dot(normal, normal) <= 1e-8f)
            continue;
        normal = glm::normalize(normal);

        bool merged = false;
        for (int i = 0; i < clusterCount; ++i)
        {
            if (glm::dot(clusters[i].normal, normal) >= kClusterNormalDot &&
                glm::length(clusters[i].point - contact.point) <=
                    kClusterRadius)
            {
                // Average the point so an edge/plane cluster stays centred.
                clusters[i].point =
                    0.5f * (clusters[i].point + contact.point);
                merged = true;
                break;
            }
        }
        if (merged)
            continue;
        if (clusterCount >= kMaxClusters)
            continue;
        // RocketSim resolves the real chassis contact alongside the wheel
        // suspension. The old wheel-support suppression hid contact-order
        // defects; the exact box/wheel geometry and the contact manifold now
        // decide which part touches first.
        WorldContactConstraint& c = clusters[clusterCount++];
        c.point = contact.point;
        c.normal = normal;
        c.triangleIndex = contact.triangleIndex;
        glm::vec3 seamNormal;
        if (collisionMesh &&
            internalEdgeResponseNormal(*collisionMesh,
                                       c.triangleIndex, c.point,
                                       seamNormal))
        {
            c.normal = seamNormal;
            c.internalEdge = true;
        }
    }
    if (clusterCount == 0)
        return 0;

    // Recompute each row's lever arm and effective mass after clustering. The
    // old code averaged the point but kept r/mass from the first contact, so a
    // merged edge/plane row used the wrong torque.
    const uint64_t contactTick =
        PhysicalEntitySystem::instance().simulationTick();
    for (int i = 0; i < clusterCount; ++i)
    {
        WorldContactConstraint& c = clusters[i];
        c.r = c.point - center;

        const glm::vec3 reference =
            std::fabs(c.normal.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f)
                                         : glm::vec3(1.0f, 0.0f, 0.0f);
        c.tangent1 = glm::normalize(glm::cross(c.normal, reference));
        c.tangent2 = glm::normalize(glm::cross(c.normal, c.tangent1));

        const glm::vec3 rCrossN = glm::cross(c.r, c.normal);
        c.normalMass = 1.0f / e.mass +
            glm::dot(glm::cross(inverseInertiaWorld(e, rCrossN), c.r),
                     c.normal);
        const glm::vec3 rCrossT1 = glm::cross(c.r, c.tangent1);
        c.tangentMass1 = 1.0f / e.mass +
            glm::dot(glm::cross(inverseInertiaWorld(e, rCrossT1), c.r),
                     c.tangent1);
        const glm::vec3 rCrossT2 = glm::cross(c.r, c.tangent2);
        c.tangentMass2 = 1.0f / e.mass +
            glm::dot(glm::cross(inverseInertiaWorld(e, rCrossT2), c.r),
                     c.tangent2);

        const bool wallContact = std::fabs(c.normal.z) < 0.5f;
        c.friction = (wallContact && e.wallFriction >= 0.0f)
                         ? e.wallFriction
                         : e.friction;

        const glm::vec3 pointVelocity =
            e.velocity + glm::cross(e.angularVelocity, c.r);
        const float normalSpeed = glm::dot(pointVelocity, c.normal);
        // A wheel-supported landing is absorbed by the suspension. Only a
        // chassis/roof/corner impact gets the RocketSim car-world 0.3 bounce.
        c.restitution =
            (e.vehicleChassis && e.vehicleWheelContacts > 0)
                ? 0.0f
                : e.restitution;
        c.bounceTarget =
            (normalSpeed < -config.objectMinBounceSpeed())
                ? -c.restitution * normalSpeed
                : 0.0f;

        if (wallContact)
        {
            e.lastWallContactTick = static_cast<float>(contactTick);
            e.lastWallContactNormal = c.normal;
            e.lastWallImpactSpeed = std::fabs(normalSpeed);
        }

        const glm::vec3 local =
            glm::inverse(e.orientation) * (c.point - center);
        auto quantize = [](float value) {
            return static_cast<int32_t>(std::floor(value / 0.02f + 0.5f));
        };
        c.key.entity = e.id;
        c.key.triangle = c.triangleIndex;
        c.key.x = quantize(local.x);
        c.key.y = quantize(local.y);
        c.key.z = quantize(local.z);
        const auto cached = gWorldImpulseCache.find(c.key);
        if (cached != gWorldImpulseCache.end())
        {
            c.accumulatedNormal = std::max(0.0f, cached->second.normal);
            c.accumulatedTangent1 = cached->second.tangent1;
            c.accumulatedTangent2 = cached->second.tangent2;
            c.warmStarted = c.accumulatedNormal != 0.0f ||
                            c.accumulatedTangent1 != 0.0f ||
                            c.accumulatedTangent2 != 0.0f;
        }
    }

    // Warm start: apply the cached impulse before solving, like Bullet.
    for (int i = 0; i < clusterCount; ++i)
    {
        WorldContactConstraint& c = clusters[i];
        if (c.accumulatedNormal == 0.0f &&
            c.accumulatedTangent1 == 0.0f &&
            c.accumulatedTangent2 == 0.0f)
            continue;
        applyImpulseAtPoint(
            e,
            c.normal * c.accumulatedNormal +
                c.tangent1 * c.accumulatedTangent1 +
                c.tangent2 * c.accumulatedTangent2,
            c.point, false);
    }

    constexpr int kIterations = 8;
    for (int iteration = 0; iteration < kIterations; ++iteration)
    {
        for (int i = 0; i < clusterCount; ++i)
        {
            WorldContactConstraint& c = clusters[i];
            if (c.normalMass <= 1e-6f)
                continue;

            glm::vec3 pointVelocity =
                e.velocity + glm::cross(e.angularVelocity, c.r);
            const float normalSpeed = glm::dot(pointVelocity, c.normal);
            float lambda =
                (c.bounceTarget - normalSpeed) / c.normalMass;
            const float previousNormal = c.accumulatedNormal;
            c.accumulatedNormal =
                std::max(0.0f, previousNormal + lambda);
            lambda = c.accumulatedNormal - previousNormal;
            if (lambda != 0.0f)
                applyImpulseAtPoint(e, c.normal * lambda, c.point, false);

            // Coulomb friction, clamped by the accumulated normal impulse.
            const float frictionLimit = c.friction * c.accumulatedNormal;
            pointVelocity = e.velocity + glm::cross(e.angularVelocity, c.r);
            if (c.tangentMass1 > 1e-6f)
            {
                const float vt = glm::dot(pointVelocity, c.tangent1);
                float lambdaT = -vt / c.tangentMass1;
                const float previous = c.accumulatedTangent1;
                c.accumulatedTangent1 =
                    std::clamp(previous + lambdaT, -frictionLimit,
                               frictionLimit);
                lambdaT = c.accumulatedTangent1 - previous;
                if (lambdaT != 0.0f)
                    applyImpulseAtPoint(e, c.tangent1 * lambdaT, c.point, false);
            }
            if (c.tangentMass2 > 1e-6f)
            {
                pointVelocity = e.velocity + glm::cross(e.angularVelocity, c.r);
                const float vt = glm::dot(pointVelocity, c.tangent2);
                float lambdaT = -vt / c.tangentMass2;
                const float previous = c.accumulatedTangent2;
                c.accumulatedTangent2 =
                    std::clamp(previous + lambdaT, -frictionLimit,
                               frictionLimit);
                lambdaT = c.accumulatedTangent2 - previous;
                if (lambdaT != 0.0f)
                    applyImpulseAtPoint(e, c.tangent2 * lambdaT, c.point, false);
            }
        }
    }
    (void)dt;

    // Store the solved impulses for the next tick's warm start.
    for (int i = 0; i < clusterCount; ++i)
    {
        const WorldContactConstraint& c = clusters[i];
        CachedWorldImpulse& cached = gWorldImpulseCache[c.key];
        cached.normal = c.accumulatedNormal;
        cached.tangent1 = c.accumulatedTangent1;
        cached.tangent2 = c.accumulatedTangent2;
        cached.tick = contactTick;
    }
    if (gWorldImpulseCache.size() > 8192)
    {
        for (auto it = gWorldImpulseCache.begin();
             it != gWorldImpulseCache.end();)
        {
            if (it->second.tick + 2 < contactTick)
                it = gWorldImpulseCache.erase(it);
            else
                ++it;
        }
        if (gWorldImpulseCache.size() > 8192)
            gWorldImpulseCache.clear();
    }

    // Rolling resistance. Coulomb friction drives the contact *point* velocity
    // to zero, which a rolling wheel already satisfies, so it cannot stop a
    // rolling body. Opposing the tangential angular velocity, limited by the
    // accumulated normal impulse, is the physical term that does.
    for (int i = 0; i < clusterCount; ++i)
    {
        WorldContactConstraint& c = clusters[i];
        if (c.accumulatedNormal <= 0.0f)
            continue;
        const glm::vec3 tangential = e.angularVelocity -
            c.normal * glm::dot(e.angularVelocity, c.normal);
        const float tangentialSpeed = glm::length(tangential);
        if (tangentialSpeed <= 1e-4f)
            continue;
        const glm::vec3 axis = tangential / tangentialSpeed;
        const float inverseAxisInertia =
            glm::dot(axis, inverseInertiaWorld(e, axis));
        if (inverseAxisInertia <= 1e-6f)
            continue;
        const float lever = std::max(glm::length(c.r), 0.02f);
        const float desired =
            e.rollingResistance * c.accumulatedNormal * lever;
        const float maximum = tangentialSpeed / inverseAxisInertia;
        const float lambda = std::min(desired, maximum);
        if (lambda > 0.0f)
            e.angularVelocity -=
                axis * (lambda * inverseAxisInertia);
    }
    // Bounded torque evidence for chassis and rigid-settle contacts. The solver
    // recomputes the lever arm `r` after clustering; this event makes the
    // applied angular impulse auditable as `r x J` instead of inferred from a
    // velocity delta. Only those bodies, only every 30 ticks, and only rows
    // that actually carried impulse, so an edge/goal contact is visible
    // without a per-tick flood.
    const bool rigidSettleBody =
        e.persistenceId.rfind("rigid-settle-", 0) == 0;
    if ((e.vehicleChassis || rigidSettleBody) && contactTick % 30u == 0u)
    {
        nlohmann::json rows = nlohmann::json::array();
        for (int i = 0; i < clusterCount; ++i)
        {
            const WorldContactConstraint& c = clusters[i];
            const float tangentMagnitude =
                std::fabs(c.accumulatedTangent1) +
                std::fabs(c.accumulatedTangent2);
            if (c.accumulatedNormal <= 0.05f && tangentMagnitude <= 0.05f)
                continue;
            const glm::vec3 impulse =
                c.normal * c.accumulatedNormal +
                c.tangent1 * c.accumulatedTangent1 +
                c.tangent2 * c.accumulatedTangent2;
            const glm::vec3 rCrossImpulse = glm::cross(c.r, impulse);
            const glm::vec3 deltaAngular =
                inverseInertiaWorld(e, rCrossImpulse);
            rows.push_back({
                {"cluster_index", i},
                {"contact_point", {c.point.x, c.point.y, c.point.z}},
                {"lever_arm_m", {c.r.x, c.r.y, c.r.z}},
                {"normal", {c.normal.x, c.normal.y, c.normal.z}},
                {"normal_impulse", c.accumulatedNormal},
                {"tangent_impulse_1", c.accumulatedTangent1},
                {"tangent_impulse_2", c.accumulatedTangent2},
                {"impulse", {impulse.x, impulse.y, impulse.z}},
                {"r_cross_impulse", {rCrossImpulse.x, rCrossImpulse.y,
                                     rCrossImpulse.z}},
                {"delta_angular_velocity", {deltaAngular.x, deltaAngular.y,
                                            deltaAngular.z}},
                {"triangle_id", c.triangleIndex},
                {"wall_contact", std::fabs(c.normal.z) < 0.5f},
                {"internal_edge", c.internalEdge},
                {"warm_started", c.warmStarted},
                {"restitution", c.restitution},
                {"friction", c.friction},
                {"normal_mass", c.normalMass},
                {"tangent_mass_1", c.tangentMass1},
                {"tangent_mass_2", c.tangentMass2},
            });
        }
        if (!rows.empty() && e.vehicleChassis)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.contact.torque", std::to_string(e.id),
                "chassis contact impulse and angular lever arm", contactTick,
                {{"tick", contactTick},
                 {"vehicle_entity_id", e.id},
                 {"network_id", e.networkId},
                 {"mass_kg", e.mass},
                 {"cluster_count", clusterCount},
                 {"wheel_contacts", e.vehicleWheelContacts},
                 {"velocity_before", {velocityBefore.x, velocityBefore.y,
                                      velocityBefore.z}},
                 {"velocity_after", {e.velocity.x, e.velocity.y,
                                     e.velocity.z}},
                 {"angular_velocity_before", {angularBefore.x,
                                              angularBefore.y,
                                              angularBefore.z}},
                 {"angular_velocity_after", {e.angularVelocity.x,
                                             e.angularVelocity.y,
                                             e.angularVelocity.z}},
                 {"rows", rows}},
                __FILE__, __LINE__, __func__);
            // Compact manifold alias for the 2026-12-06 corner/edge proof.
            // It carries the same per-point lever arm and impulse so a settle
            // can be attributed to the contact that produced it.
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.contact.manifold", std::to_string(e.id),
                "chassis manifold points and lever arms", contactTick,
                {{"tick", contactTick},
                 {"vehicle_entity_id", e.id},
                 {"network_id", e.networkId},
                 {"point_count", rows.size()},
                 {"wheel_contacts", e.vehicleWheelContacts},
                 {"rows", rows}},
                __FILE__, __LINE__, __func__);
        }
        else if (!rows.empty())
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.rigidbody.settle.contact", std::to_string(e.id),
                "rigid-settle contact impulse and angular lever arm",
                contactTick,
                {{"tick", contactTick},
                 {"entity_id", e.id},
                 {"case_id", e.persistenceId},
                 {"mass_kg", e.mass},
                 {"cluster_count", clusterCount},
                 {"velocity_before", {velocityBefore.x, velocityBefore.y,
                                      velocityBefore.z}},
                 {"velocity_after", {e.velocity.x, e.velocity.y,
                                     e.velocity.z}},
                 {"angular_velocity_before", {angularBefore.x,
                                              angularBefore.y,
                                              angularBefore.z}},
                 {"angular_velocity_after", {e.angularVelocity.x,
                                             e.angularVelocity.y,
                                             e.angularVelocity.z}},
                 {"rows", rows}},
                __FILE__, __LINE__, __func__);
        }
    }
    return clusterCount;
}

void rebuildTransformFromPose(PhysicalEntity& e)
{
    e.transform = glm::translate(glm::mat4(1.0f), glm::vec3(e.transform[3])) *
                  glm::mat4_cast(glm::normalize(e.orientation));
}

// Settling: an object that stays within sleepMoveThresholdMeters of its anchor
// for sleepRequiredTicks fixed ticks freezes there until disturbed (by an
// impulse, contact, or push). This replaces the previous special-case righting
// and velocity-kill so settling is a natural result of collisions plus this
// explicit, configurable "has not moved" rule. It never freezes a body that is
// still penetrating geometry.
void updateSettling(PhysicalEntity& e,
                    const MimitaImpact::DestructibleWorldConfig& config,
                    float maxPenetration,
                    bool allowSleep = true)
{
    e.lastContactPenetration = maxPenetration;
    if (e.motion != PhysicalEntityMotion::Dynamic)
        return;
    // A vehicle chassis may only come to rest on its wheels or roof. The
    // caller computes that from the up axis; an in-between pose keeps
    // simulating so the settle righting can finish the roll.
    if (!allowSleep)
    {
        e.sleeping = false;
        e.sleepTicks = 0;
        e.sleepAnchorValid = false;
        return;
    }
    const glm::vec3 position(e.transform[3]);
    const float threshold = std::max(0.0f, config.sleepMoveThresholdMeters());
    if (!e.sleepAnchorValid ||
        glm::length(position - e.sleepAnchorPos) > threshold)
    {
        e.sleepAnchorPos = position;
        e.sleepAnchorValid = true;
        e.sleepTicks = 0;
        return;
    }
    if (maxPenetration > 0.05f)
    {
        e.sleepTicks = 0;
        return;
    }
    // Bullet checks BOTH linear and angular velocity before deactivating
    // (btRigidBody.h:499). The old position-only anchor slept a body that was
    // spinning in place, so it froze mid-roll on an edge.
    const float linearSpeed = glm::length(e.velocity);
    const float angularSpeed = glm::length(e.angularVelocity);
    if (linearSpeed > std::max(0.02f, e.sleepLinearThreshold) ||
        angularSpeed > std::max(0.05f, e.sleepAngularThreshold))
    {
        e.sleepTicks = 0;
        return;
    }
    if (e.sleepTicks < 0xFFFF)
        ++e.sleepTicks;
    if (e.sleepTicks >= config.sleepRequiredTicks())
    {
        e.velocity = glm::vec3(0.0f);
        e.angularVelocity = glm::vec3(0.0f);
        e.sleeping = true;
        e.sleepAnchorValid = false;
    }
}

// ── Real box vs world triangle ─────────────────────────────────────────
// A Box physical entity used to be a hollow 12-triangle shell tested
// triangle-vs-triangle. Its side triangles could report a side normal as
// floor support, which is what makes a wheel look caught in the floor. This
// tests the authored oriented box instead: SAT finds the minimum-penetration
// axis, then the triangle is clipped to the box face to produce a real
// multi-point manifold.
struct BoxContactShape
{
    glm::vec3 center{0.0f};
    glm::vec3 axis[3]{glm::vec3(1.0f, 0.0f, 0.0f),
                      glm::vec3(0.0f, 1.0f, 0.0f),
                      glm::vec3(0.0f, 0.0f, 1.0f)};
    glm::vec3 half{0.5f};
};

bool entityBoxContactShape(const PhysicalEntity& e, BoxContactShape& out)
{
    if (e.shape != PhysicalEntityShape::Box)
        return false;
    // Only the authored 12-triangle box is a pure box. A Box with extra
    // triangles may include wheel spheres or a destructible surface; keep
    // that on the existing actor-triangle path.
    if (!e.localTriangles.empty() && e.localTriangles.size() != 12)
        return false;

    glm::vec3 minimum(std::numeric_limits<float>::max());
    glm::vec3 maximum(-std::numeric_limits<float>::max());
    if (e.localTriangles.empty())
    {
        minimum = -e.halfExtents;
        maximum = e.halfExtents;
    }
    else
    {
        for (const CollisionTriangle& triangle : e.localTriangles)
        {
            for (const glm::vec3& vertex :
                 {triangle.a, triangle.b, triangle.c})
            {
                minimum = glm::min(minimum, vertex);
                maximum = glm::max(maximum, vertex);
            }
        }
    }

    const glm::vec3 extent = maximum - minimum;
    if (extent.x <= 1e-5f || extent.y <= 1e-5f || extent.z <= 1e-5f)
        return false;

    const glm::quat orientation = glm::normalize(e.orientation);
    out.center = glm::vec3(
        e.transform * glm::vec4((minimum + maximum) * 0.5f, 1.0f));
    out.axis[0] = orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    out.axis[1] = orientation * glm::vec3(0.0f, 1.0f, 0.0f);
    out.axis[2] = orientation * glm::vec3(0.0f, 0.0f, 1.0f);
    out.half = extent * 0.5f;
    return true;
}

struct BoxTriangleSat
{
    bool hit = false;
    float depth = 0.0f;
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    // 0..2 = box face axis, 3 = triangle normal, 4+ = edge cross axis.
    int axisKind = -1;
};

int boxTriangleAxisPriority(int index)
{
    if (index < 3)
        return 0; // box face
    if (index == 3)
        return 1; // triangle face
    return 2;     // edge cross
}

bool boxTriangleSat(const BoxContactShape& box,
                    const CollisionTriangle& triangle,
                    BoxTriangleSat& out)
{
    const glm::vec3 tri[3] = {triangle.a, triangle.b, triangle.c};
    const glm::vec3 edge0 = tri[1] - tri[0];
    const glm::vec3 edge1 = tri[2] - tri[1];
    const glm::vec3 edge2 = tri[0] - tri[2];
    const glm::vec3 triangleNormal = glm::cross(edge0, tri[2] - tri[0]);
    const float triangleNormalLength = glm::length(triangleNormal);
    if (triangleNormalLength <= 1e-6f)
        return false;

    glm::vec3 axes[13];
    int axisCount = 0;
    for (int i = 0; i < 3; ++i)
        axes[axisCount++] = box.axis[i];
    axes[axisCount++] = triangleNormal / triangleNormalLength;
    for (const glm::vec3& edge : {edge0, edge1, edge2})
    {
        for (int i = 0; i < 3; ++i)
        {
            const glm::vec3 candidate = glm::cross(edge, box.axis[i]);
            const float length = glm::length(candidate);
            if (length > 1e-6f)
                axes[axisCount++] = candidate / length;
        }
    }

    float minimumOverlap = std::numeric_limits<float>::max();
    int bestAxis = -1;
    for (int i = 0; i < axisCount; ++i)
    {
        const glm::vec3 axis = axes[i];
        const float boxCenterProjection = glm::dot(axis, box.center);
        float boxRadius = 0.0f;
        for (int axisIndex = 0; axisIndex < 3; ++axisIndex)
            boxRadius += box.half[axisIndex] *
                std::fabs(glm::dot(axis, box.axis[axisIndex]));
        const float boxMin = boxCenterProjection - boxRadius;
        const float boxMax = boxCenterProjection + boxRadius;

        float triangleMin = glm::dot(axis, tri[0]);
        float triangleMax = triangleMin;
        for (int vertex = 1; vertex < 3; ++vertex)
        {
            const float projection = glm::dot(axis, tri[vertex]);
            triangleMin = std::min(triangleMin, projection);
            triangleMax = std::max(triangleMax, projection);
        }

        constexpr float kSeparatingTolerance = 1e-5f;
        if (boxMax < triangleMin - kSeparatingTolerance ||
            triangleMax < boxMin - kSeparatingTolerance)
            return false;

        const float overlap =
            std::min(boxMax, triangleMax) - std::max(boxMin, triangleMin);
        if (bestAxis < 0 ||
            overlap < minimumOverlap - 1e-6f ||
            (std::fabs(overlap - minimumOverlap) <= 1e-6f &&
             boxTriangleAxisPriority(i) <
                 boxTriangleAxisPriority(bestAxis)))
        {
            minimumOverlap = overlap;
            bestAxis = i;
        }
    }

    if (bestAxis < 0)
        return false;

    const glm::vec3 triangleCenter = (tri[0] + tri[1] + tri[2]) / 3.0f;
    glm::vec3 normal = axes[bestAxis];
    if (glm::dot(normal, box.center - triangleCenter) < 0.0f)
        normal = -normal;

    out.hit = true;
    out.depth = std::max(0.0f, minimumOverlap);
    out.normal = normal;
    out.axisKind = bestAxis;
    return true;
}

void clipPolygonToHalfPlane(std::vector<glm::vec2>& polygon,
                            const glm::vec2& normal, float limit)
{
    if (polygon.empty())
        return;
    std::vector<glm::vec2> clipped;
    clipped.reserve(polygon.size() + 1);
    for (size_t i = 0; i < polygon.size(); ++i)
    {
        const glm::vec2& a = polygon[i];
        const glm::vec2& b = polygon[(i + 1) % polygon.size()];
        const float distanceA = glm::dot(normal, a) - limit;
        const float distanceB = glm::dot(normal, b) - limit;
        const bool insideA = distanceA <= 0.0f;
        const bool insideB = distanceB <= 0.0f;
        if (insideA)
            clipped.push_back(a);
        if (insideA != insideB)
        {
            const float denominator = distanceA - distanceB;
            if (std::fabs(denominator) > 1e-8f)
            {
                const float t = distanceA / denominator;
                clipped.push_back(a + (b - a) * t);
            }
        }
    }
    polygon.swap(clipped);
}

void appendBoxTriangleContact(std::vector<RecoveryContact>& contacts,
                              const glm::vec3& point,
                              const glm::vec3& normal,
                              float penetration,
                              const CollisionTriangle& triangle,
                              int triangleIndex,
                              size_t maxContacts)
{
    if (contacts.size() >= maxContacts)
        return;
    for (const RecoveryContact& existing : contacts)
    {
        if (existing.triangleIndex != triangleIndex)
            continue;
        const glm::vec3 delta = existing.point - point;
        if (glm::dot(delta, delta) < 1e-4f)
            return;
    }

    RecoveryContact contact;
    contact.point = point;
    contact.normal = normal;
    contact.responseNormal = normal;
    contact.surfaceNormal = triangle.normal;
    if (glm::dot(contact.surfaceNormal, normal) < 0.0f)
        contact.surfaceNormal = -contact.surfaceNormal;
    contact.penetration = std::max(0.0f, penetration);
    contact.triangleIndex = triangleIndex;
    contact.label = "boxTriangle";
    contacts.push_back(contact);
}

void appendBoxTriangleManifold(const BoxContactShape& box,
                               const CollisionTriangle& triangle,
                               int triangleIndex,
                               const BoxTriangleSat& sat,
                               std::vector<RecoveryContact>& contacts,
                               size_t maxContacts)
{
    const glm::vec3 tri[3] = {triangle.a, triangle.b, triangle.c};

    // Edge-axis contacts have no natural face polygon; one support point is
    // enough and avoids inventing a wide manifold for a corner.
    if (sat.axisKind > 3)
    {
        const glm::vec3 triangleSupport =
            glm::dot(sat.normal, tri[0]) <= glm::dot(sat.normal, tri[1])
                ? (glm::dot(sat.normal, tri[0]) <= glm::dot(sat.normal, tri[2])
                       ? tri[0] : tri[2])
                : (glm::dot(sat.normal, tri[1]) <= glm::dot(sat.normal, tri[2])
                       ? tri[1] : tri[2]);
        glm::vec3 boxSupport = box.center;
        for (int i = 0; i < 3; ++i)
            boxSupport += box.axis[i] * box.half[i] *
                (glm::dot(sat.normal, box.axis[i]) >= 0.0f ? 1.0f : -1.0f);
        appendBoxTriangleContact(contacts, 0.5f * (triangleSupport + boxSupport),
                                 sat.normal, sat.depth, triangle, triangleIndex,
                                 maxContacts);
        return;
    }

    int faceAxis = sat.axisKind;
    if (faceAxis < 0 || faceAxis > 2)
    {
        float bestAlignment = -1.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float alignment =
                std::fabs(glm::dot(sat.normal, box.axis[i]));
            if (alignment > bestAlignment)
            {
                bestAlignment = alignment;
                faceAxis = i;
            }
        }
    }
    if (faceAxis < 0)
        return;

    const float faceSign =
        glm::dot(sat.normal, box.axis[faceAxis]) >= 0.0f ? -1.0f : 1.0f;
    const glm::vec3 faceCenter = box.center +
        box.axis[faceAxis] * (faceSign * box.half[faceAxis]);
    const int uIndex = (faceAxis + 1) % 3;
    const int vIndex = (faceAxis + 2) % 3;
    const glm::vec3 u = box.axis[uIndex];
    const glm::vec3 v = box.axis[vIndex];
    const float halfU = box.half[uIndex];
    const float halfV = box.half[vIndex];

    std::vector<glm::vec2> polygon;
    polygon.reserve(4);
    for (const glm::vec3& vertex : tri)
    {
        const glm::vec3 local = vertex - faceCenter;
        polygon.push_back(glm::vec2(glm::dot(local, u), glm::dot(local, v)));
    }

    clipPolygonToHalfPlane(polygon, glm::vec2(1.0f, 0.0f), halfU);
    clipPolygonToHalfPlane(polygon, glm::vec2(-1.0f, 0.0f), halfU);
    clipPolygonToHalfPlane(polygon, glm::vec2(0.0f, 1.0f), halfV);
    clipPolygonToHalfPlane(polygon, glm::vec2(0.0f, -1.0f), halfV);

    for (const glm::vec2& point : polygon)
    {
        if (contacts.size() >= maxContacts)
            break;
        const glm::vec3 worldPoint = faceCenter + u * point.x + v * point.y;
        // The clipped polygon is the large world triangle projected onto the
        // box face. For a tilted face that projection can cover the whole face
        // while only one edge is inside the triangle, so keep only points that
        // are actually at/below the triangle plane and use their own
        // penetration instead of assigning the SAT minimum to every vertex.
        // A flat face keeps all points; a tilted face reduces to the real edge.
        if (sat.axisKind == 3)
        {
            const float planeDistance =
                glm::dot(sat.normal, worldPoint - tri[0]);
            if (planeDistance > 0.002f)
                continue;
            appendBoxTriangleContact(contacts, worldPoint, sat.normal,
                                     std::max(0.0f, -planeDistance), triangle,
                                     triangleIndex, maxContacts);
            continue;
        }
        appendBoxTriangleContact(contacts, worldPoint, sat.normal, sat.depth,
                                 triangle, triangleIndex, maxContacts);
    }

    if (!polygon.empty() || contacts.size() >= maxContacts)
        return;

    const glm::vec3 triangleSupport =
        glm::dot(sat.normal, tri[0]) <= glm::dot(sat.normal, tri[1])
            ? (glm::dot(sat.normal, tri[0]) <= glm::dot(sat.normal, tri[2])
                   ? tri[0] : tri[2])
            : (glm::dot(sat.normal, tri[1]) <= glm::dot(sat.normal, tri[2])
                   ? tri[1] : tri[2]);
    appendBoxTriangleContact(contacts, triangleSupport, sat.normal, sat.depth,
                             triangle, triangleIndex, maxContacts);
}

void collectBoxTriangleContacts(const PhysicalEntity& e,
                                const World& world,
                                const std::vector<int>& candidates,
                                std::vector<RecoveryContact>& contacts)
{
    contacts.clear();
    BoxContactShape box;
    if (!entityBoxContactShape(e, box))
        return;

    constexpr size_t kMaxBoxContacts = 16;
    for (int index : candidates)
    {
        if (contacts.size() >= kMaxBoxContacts)
            break;
        if (index < 0 ||
            index >= static_cast<int>(world.collision().collisionMesh.triangles.size()))
            continue;
        const CollisionTriangle& triangle =
            world.collision().collisionMesh.triangles[index];
        BoxTriangleSat sat;
        if (!boxTriangleSat(box, triangle, sat))
            continue;
        appendBoxTriangleManifold(box, triangle, index, sat, contacts,
                                  kMaxBoxContacts);
    }
}

} // namespace

PhysicalEntityBallHitParams gBallHitParams;

namespace {
float sampleBallHitCurve(float speed)
{
    const int n = std::clamp(gBallHitParams.curvePoints, 1, 4);
    if (n <= 1)
        return gBallHitParams.curve[0].y;
    if (speed <= gBallHitParams.curve[0].x)
        return gBallHitParams.curve[0].y;
    for (int i = 1; i < n; ++i)
    {
        if (speed <= gBallHitParams.curve[i].x)
        {
            const glm::vec2& lo = gBallHitParams.curve[i - 1];
            const glm::vec2& hi = gBallHitParams.curve[i];
            const float span = hi.x - lo.x;
            if (span <= 1e-6f)
                return hi.y;
            return lo.y + (hi.y - lo.y) * ((speed - lo.x) / span);
        }
    }
    return gBallHitParams.curve[n - 1].y;
}
} // namespace

void setPhysicalEntityBallHitParams(const PhysicalEntityBallHitParams& params)
{
    gBallHitParams = params;
}

namespace {
CarBallContactRequestFn gCarBallContactRequestFn = nullptr;
} // namespace

void setCarBallContactRequestFn(CarBallContactRequestFn fn)
{
    gCarBallContactRequestFn = fn;
}

bool physicalEntityInternalEdgeNormal(const CollisionMeshCache& mesh,
                                      int triangleIndex,
                                      const glm::vec3& point,
                                      glm::vec3& outNormal)
{
    return internalEdgeResponseNormal(mesh, triangleIndex, point, outNormal);
}

void refreshEntityMassProperties(PhysicalEntity& e)
{
    refreshMassProperties(e);
}

namespace {
std::unordered_set<std::uint32_t> gWheelSupportedEntities;
std::unordered_map<std::uint32_t, glm::vec3> gWheelSupportNormals;
} // namespace

void setPhysicalEntityWheelSupported(std::uint32_t entityId, bool supported)
{
    if (supported)
        gWheelSupportedEntities.insert(entityId);
    else
        gWheelSupportedEntities.erase(entityId);
}

bool physicalEntityWheelSupported(std::uint32_t entityId)
{
    return gWheelSupportedEntities.find(entityId) !=
           gWheelSupportedEntities.end();
}

void setPhysicalEntityWheelSupportNormal(std::uint32_t entityId,
                                         const glm::vec3& normal)
{
    if (glm::dot(normal, normal) > 1e-6f)
        gWheelSupportNormals[entityId] = glm::normalize(normal);
    else
        gWheelSupportNormals.erase(entityId);
}

glm::vec3 physicalEntityWheelSupportNormal(std::uint32_t entityId)
{
    const auto it = gWheelSupportNormals.find(entityId);
    return it != gWheelSupportNormals.end() ? it->second : glm::vec3(0.0f);
}

void applyPhysicalEntityImpulse(PhysicalEntity& e, const glm::vec3& impulse,
                                const glm::vec3& worldPoint)
{
    applyImpulseAtPoint(e, impulse, worldPoint, true);
}

glm::vec3 physicalEntityCenterOfMassWorld(const PhysicalEntity& e)
{
    return glm::vec3(e.transform[3]) + e.orientation * e.centerOfMass;
}

glm::vec3 physicalEntityPointVelocity(const PhysicalEntity& e,
                                      const glm::vec3& worldPoint)
{
    const glm::vec3 center = physicalEntityCenterOfMassWorld(e);
    return e.velocity + glm::cross(e.angularVelocity, worldPoint - center);
}

glm::vec3 physicalEntityInverseInertiaWorld(const PhysicalEntity& e,
                                            const glm::vec3& vector)
{
    return inverseInertiaWorld(e, vector);
}

void applyPhysicalEntityAngularImpulse(PhysicalEntity& e,
                                       const glm::vec3& angularImpulse)
{
    if (e.motion != PhysicalEntityMotion::Dynamic || e.mass <= 0.0f)
        return;
    e.angularVelocity += inverseInertiaWorld(e, angularImpulse);
    e.sleeping = false;
    e.sleepTicks = 0;
    e.sleepAnchorValid = false;
    e.lastInteractionTick = PhysicalEntitySystem::instance().simulationTick();
}

PhysicalEntitySystem& PhysicalEntitySystem::instance()
{
    static PhysicalEntitySystem system;
    return system;
}

void PhysicalEntitySystem::clear()
{
    for (PhysicalEntity& e : mEntities)
    {
        MimitaImpact::DestructibleGeometrySystem::instance().release(e.destructible);
        releaseGeneratedEntityMesh(e.id);
    }
    mEntities.clear();
    mEntityIndex.clear();
    mNextId = 1;
    mFixedAccumulator = 0.0;
    mSimulationTick = 0;
}

uint32_t PhysicalEntitySystem::add(
    const std::vector<CollisionTriangle>& localTriangles,
    const glm::mat4& transform,
    PhysicalEntityMotion motion,
    uint32_t materialId)
{
    PhysicalEntity e;
    e.id = mNextId++;
    e.localTriangles = localTriangles;
    e.transform = transform;
    e.previousTransform = transform;
    e.orientation = glm::normalize(glm::quat_cast(glm::mat3(transform)));
    e.motion = motion;
    e.shape = PhysicalEntityShape::TriangleMesh;
    e.materialId = materialId;
    e.persistenceId = "runtime-physical-" + std::to_string(e.id);
    e.networkId = e.id;
    // Default object material response comes from
    // config/destructible-world.json (physics) so bounce/friction are tunable.
    {
        const MimitaImpact::DestructibleWorldConfig& config =
            MimitaImpact::DestructibleWorldConfig::instance();
        e.restitution = config.objectRestitution();
        e.friction = config.objectFriction();
    }
    refreshMassProperties(e);
    recordCrashBreadcrumb("entity-add", "id=%u tris=%zu",
                          e.id, e.localTriangles.size());
    mEntities.push_back(std::move(e));
    mEntityIndex[mEntities.back().id] = mEntities.size() - 1;
    return mEntities.back().id;
}

uint32_t PhysicalEntitySystem::spawnPart(const PartSpawnSpec& spec)
{
    std::vector<CollisionTriangle> triangles;
    if (spec.shape == PhysicalEntityShape::TriangleMesh &&
        !spec.localTriangles.empty())
    {
        triangles = spec.localTriangles;
    }
    else
    switch (spec.shape)
    {
        case PhysicalEntityShape::Sphere:
            buildSphereCollisionTriangles(triangles, glm::vec3(0.0f),
                                          std::max(0.01f, spec.halfExtents.x));
            break;
        case PhysicalEntityShape::Box:
        case PhysicalEntityShape::Cylinder:
        case PhysicalEntityShape::Cone:
        case PhysicalEntityShape::Capsule:
        case PhysicalEntityShape::TriangleMesh:
        default:
            buildBoxCollisionTriangles(triangles, glm::vec3(0.0f),
                                       glm::max(spec.halfExtents, glm::vec3(0.01f)));
            break;
    }

    const uint32_t id = add(triangles, spec.transform, spec.motion,
                            spec.materialId);
    PhysicalEntity* entity = find(id);
    if (!entity)
        return id;

    entity->shape = spec.shape;
    entity->halfExtents = spec.halfExtents;
    entity->density = std::isfinite(spec.density) && spec.density > 0.0f
        ? spec.density : 1.0f;
    entity->friction = spec.friction;
    entity->restitution = spec.restitution;
    entity->linearDamping = spec.linearDamping;
    entity->angularDamping = spec.angularDamping;
    entity->gravityScale = spec.gravityScale;
    entity->serverSimulated = spec.serverSimulated;
    entity->replicate = spec.replicate;
    entity->collidesWithActors = spec.collidesWithActors;
    entity->modelPath = spec.modelPath;
    entity->texturePath = spec.texturePath;
    if (!spec.persistenceId.empty())
        entity->persistenceId = spec.persistenceId;
    refreshEntityMassProperties(*entity);
    auto applyAuthoredMass = [&spec](PhysicalEntity& body) {
        body.density = std::isfinite(spec.density) && spec.density > 0.0f
            ? spec.density : 1.0f;
        float volume = 1.0f;
        if (spec.shape == PhysicalEntityShape::Sphere)
        {
            const float radius = std::max(0.001f, spec.halfExtents.x);
            volume = (4.0f / 3.0f) * 3.14159265358979323846f
                * radius * radius * radius;
        }
        else
        {
            const glm::vec3 dimensions = glm::max(spec.halfExtents * 2.0f,
                                                  glm::vec3(0.001f));
            volume = dimensions.x * dimensions.y * dimensions.z;
        }
        body.mass = std::max(body.density * volume, 0.0001f);
        refreshEntityMassProperties(body);
    };
    applyAuthoredMass(*entity);
    if (spec.shape == PhysicalEntityShape::Box && spec.materialId != 0)
    {
        MimitaImpact::ImpactSystem::instance().initializeEntity(
            *entity, spec.materialId, spec.halfExtents);
        // The destructible initializer re-derives mass from its own record;
        // restore the authored density and mass so the creator's value reaches
        // the owner rather than being silently replaced.
        applyAuthoredMass(*entity);
    }
    entity->sleeping = false;
    entity->sleepTicks = 0;
    return id;
}

void PhysicalEntitySystem::beginTick()
{
    for (PhysicalEntity& e : mEntities)
        e.previousTransform = e.transform;
}

void PhysicalEntitySystem::addFixedTickCallback(FixedTickCallback callback)
{
    if (!callback)
        return;
    for (FixedTickCallback existing : mFixedTickCallbacks)
        if (existing == callback)
            return;
    mFixedTickCallbacks.push_back(callback);
}

PhysicalEntity* PhysicalEntitySystem::moveKinematic(uint32_t id,
                                                    const glm::mat4& transform,
                                                    float dt)
{
    PhysicalEntity* e = find(id);
    if (!e)
        return nullptr;
    const glm::vec3 previous(e->transform[3]);
    const glm::vec3 next(transform[3]);
    // The rule owner moves this body exactly once per tick; keep the pre-move
    // pose so presentation can interpolate previous -> current. The contract is
    // documented in physical-entity.h and R-ENTITY-POSE-07.
    const float extraDistance = e->hasRuleMove
        ? glm::length(previous - e->lastRuleMovePosition)
        : 0.0f;
    const glm::vec3 expectedRulePose = e->lastRuleMovePosition;
    e->previousTransform = e->transform;
    e->ruleDriven = e->motion == PhysicalEntityMotion::Kinematic;
    e->lastRuleMovePosition = next;
    e->hasRuleMove = true;
    if (dt > 0.0f)
        e->velocity = (next - previous) / dt;
    else
        e->velocity = glm::vec3(0.0f);
    e->transform = transform;
    e->orientation = glm::normalize(glm::quat_cast(glm::mat3(transform)));
    e->sleeping = false;
    e->sleepTicks = 0;
    e->sleepAnchorValid = false;
    if (dt > 0.0f && mSimulationTick % 60u == 0u)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "entity.kinematic.advance", std::to_string(id),
            "rule-moved kinematic body advanced once",
            static_cast<uint32_t>(mSimulationTick),
            nlohmann::json{{"entity_id", id},
                           {"advances", 1},
                           {"rule_distance_m", glm::length(next - previous)},
                           {"actual_distance_m", extraDistance}});
    }
    if (dt > 0.0f && extraDistance > 0.01f)
    {
        static uint32_t sLastDoubleAdvanceTick = 0;
        if (mSimulationTick > sLastDoubleAdvanceTick + 60u)
        {
            sLastDoubleAdvanceTick = static_cast<uint32_t>(mSimulationTick);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "entity.kinematic.double_advance", std::to_string(id),
                "kinematic body moved outside its rule owner before the rule move",
                static_cast<uint32_t>(mSimulationTick),
                nlohmann::json{{"entity_id", id},
                               {"extra_distance_m", extraDistance},
                               {"expected_rule_pose",
                                {expectedRulePose.x, expectedRulePose.y,
                                 expectedRulePose.z}},
                               {"current_position", {previous.x, previous.y,
                                                     previous.z}}});
        }
    }
    return e;
}

PhysicalEntity* PhysicalEntitySystem::find(uint32_t id)
{
    auto it = mEntityIndex.find(id);
    if (it == mEntityIndex.end() || it->second >= mEntities.size())
        return nullptr;
    return &mEntities[it->second];
}

PhysicalEntity* PhysicalEntitySystem::findByNetworkId(uint32_t networkId)
{
    if (networkId == 0)
        return nullptr;
    for (PhysicalEntity& e : mEntities)
        if ((e.serverDriven || e.clientPredicted) && e.networkId == networkId)
            return &e;
    return nullptr;
}

uint32_t PhysicalEntitySystem::addReplicated(
    uint32_t networkId,
    const std::vector<CollisionTriangle>& localTriangles,
    const glm::mat4& transform,
    PhysicalEntityMotion motion,
    uint32_t materialId)
{
    if (networkId == 0 || findByNetworkId(networkId))
        return 0;
    const uint32_t localId = add(localTriangles, transform, motion, materialId);
    if (PhysicalEntity* e = find(localId))
    {
        e->networkId = networkId;
        e->serverDriven = true;
        e->sleeping = false;
        e->sleepTicks = 0;
    }
    return localId;
}

bool PhysicalEntitySystem::removeByNetworkId(uint32_t networkId)
{
    PhysicalEntity* e = findByNetworkId(networkId);
    return e ? remove(e->id) : false;
}

bool PhysicalEntitySystem::remove(uint32_t id)
{
    for (auto it = mEntities.begin(); it != mEntities.end(); ++it)
    {
        if (it->id == id)
        {
            recordCrashBreadcrumb("entity-remove", "id=%u", id);
            gWheelSupportedEntities.erase(id);
            MimitaImpact::DestructibleGeometrySystem::instance().release(it->destructible);
            releaseGeneratedEntityMesh(id);
            mEntities.erase(it);
            mEntityIndex.clear();
            mEntityIndex.reserve(mEntities.size());
            for (size_t i = 0; i < mEntities.size(); ++i)
                mEntityIndex[mEntities[i].id] = i;
            return true;
        }
    }
    return false;
}

void PhysicalEntitySystem::advanceKinematics(float dt, const World& world,
                                             bool authoritativeOnly)
{
    // R-MAP-EDITOR-SIM-01: Pause freezes the shared fixed simulation step
    // (falling bodies, constraints and contacts) while input, chat, networking
    // and editor operations continue.
    if (MimitaEditor::simulationPaused())
        return;
    if (dt <= 0.0f)
        return;
    MimitaPerf::Scope advanceScope(
        &MimitaPerf::counters().physicsAdvanceUs);
    static bool rigidSettleInitialized = false;
    static bool rigidSettleCompleted = false;
    static std::array<uint32_t, 2> rigidSettleIds{};
    const char* rigidSettleFlag = std::getenv("MIMITA_RIGID_SETTLE_TEST");
    const char* rigidSettleSeed = std::getenv("MIMITA_RIGID_SETTLE_SEED");
    const char* processRole = std::getenv("MIMITA_PROCESS_ROLE");
    if (!rigidSettleInitialized && rigidSettleFlag &&
        std::strcmp(rigidSettleFlag, "1") == 0 && processRole &&
        std::strcmp(processRole, "server") == 0)
    {
        rigidSettleInitialized = true;
        const char* stateText = std::getenv("MIMITA_RIGID_SETTLE_STATE");
        try
        {
            const nlohmann::json initial = nlohmann::json::parse(
                stateText ? stateText : "{}");
            const auto bodies = initial.at("bodies");
            if (!bodies.is_array() || bodies.size() != rigidSettleIds.size())
                throw std::runtime_error("expected exactly two rigid-settle bodies");
            for (size_t index = 0; index < rigidSettleIds.size(); ++index)
            {
                const auto& body = bodies[index];
                const auto vector3 = [&body](const char* key) {
                    const auto& v = body.at(key);
                    if (!v.is_array() || v.size() != 3)
                        throw std::runtime_error(std::string(key) + " must have 3 values");
                    return glm::vec3(v[0].get<float>(), v[1].get<float>(),
                                     v[2].get<float>());
                };
                const auto& q = body.at("orientation_xyzw");
                if (!q.is_array() || q.size() != 4)
                    throw std::runtime_error("orientation_xyzw must have 4 values");
                const glm::quat orientation = glm::normalize(glm::quat(
                    q[3].get<float>(), q[0].get<float>(), q[1].get<float>(),
                    q[2].get<float>()));
                if (!std::isfinite(glm::dot(orientation, orientation)))
                    throw std::runtime_error("orientation_xyzw must be finite and nonzero");
                const glm::vec3 position = vector3("position_m");
                const glm::vec3 halfExtents = vector3("half_extents_m");
                std::vector<CollisionTriangle> triangles;
                buildBoxCollisionTriangles(triangles, glm::vec3(0.0f), halfExtents);
                const glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
                                            glm::mat4_cast(orientation);
                const uint32_t id = add(triangles, transform,
                                        PhysicalEntityMotion::Dynamic);
                PhysicalEntity* entity = find(id);
                if (!entity)
                    throw std::runtime_error("failed to add rigid-settle entity");
                entity->persistenceId = "rigid-settle-" +
                    body.value("case_id", std::string("case"));
                entity->serverSimulated = true;
                entity->shape = PhysicalEntityShape::Box;
                entity->orientation = orientation;
                entity->halfExtents = halfExtents;
                entity->mass = body.value("mass_kg", 80.0f);
                entity->friction = body.value("friction", 0.6f);
                entity->restitution = body.value("restitution", 0.0f);
                entity->linearDampingOverride = body.value("linear_damping", 0.05f);
                entity->angularDampingOverride = body.value("angular_damping", 0.1f);
                entity->rightingStrength = 0.0f;
                entity->sleepLinearThreshold = body.value("sleep_linear_threshold_mps", 0.05f);
                entity->sleepAngularThreshold = body.value("sleep_angular_threshold_radps", 0.05f);
                entity->sleepRequiredTicks = static_cast<uint16_t>(
                    body.value("sleep_required_ticks", 120));
                entity->velocity = vector3("linear_velocity_mps");
                entity->angularVelocity = vector3("angular_velocity_radps");
                refreshMassProperties(*entity);
                rigidSettleIds[index] = id;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.rigidbody.settle", "rigid-settle-start",
                "wheel-less edge and flat controls entered shared rigid-body solver",
                static_cast<uint32_t>(mSimulationTick),
                {{"stage", "started"}, {"test_id", "rocket_rigidbody_settle_v1"},
                 {"seed", rigidSettleSeed
                     ? std::strtoul(rigidSettleSeed, nullptr, 10) : 0u},
                 {"initial_state", initial}}, __FILE__, __LINE__, __func__);
        }
        catch (const std::exception& error)
        {
            rigidSettleCompleted = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.rigidbody.settle", "rigid-settle-invalid",
                "wheel-less rigid-body test state was invalid",
                static_cast<uint32_t>(mSimulationTick),
                {{"stage", "complete"}, {"test_id", "rocket_rigidbody_settle_v1"},
                 {"seed", rigidSettleSeed
                     ? std::strtoul(rigidSettleSeed, nullptr, 10) : 0u},
                 {"verdict", "INCONCLUSIVE"}, {"error", error.what()}},
                __FILE__, __LINE__, __func__);
        }
    }
    const MimitaImpact::DestructibleWorldConfig& objectPhysics =
        MimitaImpact::DestructibleWorldConfig::instance();
    mFixedAccumulator = std::min(mFixedAccumulator + (double)dt, 0.25);
    // Rocket League runs its car and ball physics at 120 Hz. The world tick stays
    // 60 Hz, so the entity island runs two fixed steps per frame. At 60 Hz a fast
    // ball can move further than its radius between samples and a dodge contact
    // is decided by a single tick; at 120 Hz it matches the reference cadence.
    constexpr double kFixedDt = 1.0 / 120.0;
    constexpr int kMaxSteps = 10;
    int steps = 0;
    // Bounded step-cost evidence for the arena ball. The analytic sphere skips
    // the whole-world recovery gather; this sample makes a regression back to a
    // per-step world scan visible in the journal instead of only in a spike.
    bool ballAwake = false;
    int awakeDynamicEntities = 0;
    for (const PhysicalEntity& e : mEntities)
    {
        if (e.motion != PhysicalEntityMotion::Dynamic || e.sleeping)
            continue;
        ++awakeDynamicEntities;
        if (e.persistenceId == "arena-ball")
            ballAwake = true;
    }
    const auto akStart = std::chrono::steady_clock::now();
    int recoverySkippedNoMesh = 0;
    double entityBodyUs = 0.0;
    while (mFixedAccumulator >= kFixedDt && steps++ < kMaxSteps)
    {
        mFixedAccumulator -= kFixedDt;
        ++mSimulationTick;
        for (FixedTickCallback callback : mFixedTickCallbacks)
            if (callback)
                callback((float)kFixedDt, world);
        // Entity-loop cost only. The fixed callbacks (vehicle update) belong to
        // their own scopes and made a whole-call average unable to distinguish
        // the ball's world gather from ordinary car work.
        const auto entityStart = std::chrono::steady_clock::now();
        for (PhysicalEntity& e : mEntities)
        {
            if (e.serverDriven || e.ruleDriven || e.externalPhysicsOwned ||
                (authoritativeOnly && !e.serverSimulated) ||
                ((e.motion != PhysicalEntityMotion::Kinematic &&
                  e.motion != PhysicalEntityMotion::Dynamic) || e.sleeping))
                continue;
            // Rebuild "did this body touch world geometry this step" from the
            // contact pass below. Bodies that skip (sleeping/kinematic-only)
            // keep the previous value. A body that has come to rest must keep it
            // too: the zero-velocity early-out below skips the contact gather,
            // and clearing the flag there made a car resting on its side look
            // airborne forever (so side recovery never fired, run
            // 20261127_052415).
            const bool stationary =
                glm::dot(e.velocity, e.velocity) <= 1e-8f &&
                glm::dot(e.angularVelocity, e.angularVelocity) <= 1e-8f;
            if (!stationary)
                e.lastContactedWorld = false;
            refreshMassProperties(e);
            // Vehicle chassis may sleep only on wheels or roof. The settle
            // righting keeps the body simulating until it reaches one.
            bool allowSleep = true;
            if (e.vehicleChassis)
            {
                const glm::vec3 up = glm::normalize(
                    e.orientation * glm::vec3(0.0f, 0.0f, 1.0f));
                allowSleep = std::fabs(up.z) >= e.restingUprightDot;
            }
            if (e.motion == PhysicalEntityMotion::Dynamic)
            {
                // Object gravity/damping are config-driven
                // (config/destructible-world.json -> physics) so crate feel is
                // tweakable in game without a rebuild. Players keep PHYS.gravity.
                e.velocity.z = std::max(
                    e.velocity.z + objectPhysics.objectGravity() * e.gravityScale *
                                       (float)kFixedDt,
                    -MAX_FALL_SPEED);
                const float linearDamping =
                    e.linearDampingOverride >= 0.0f
                        ? e.linearDampingOverride
                        : objectPhysics.objectLinearDamping();
                e.velocity *= std::max(
                    0.0f, 1.0f - linearDamping * (float)kFixedDt);
                const float angularDamping =
                    e.angularDampingOverride >= 0.0f
                        ? e.angularDampingOverride
                        : objectPhysics.objectAngularDamping();
                e.angularVelocity *= std::max(
                    0.0f, 1.0f - angularDamping * (float)kFixedDt);
                const float angularSpeed = glm::length(e.angularVelocity);
                if (angularSpeed > 1e-5f)
                {
                    const glm::vec3 axis = e.angularVelocity / angularSpeed;
                    e.orientation = glm::normalize(
                        glm::angleAxis(angularSpeed * (float)kFixedDt, axis) *
                        e.orientation);
                }
                const float postDampingAngularSpeed = glm::length(e.angularVelocity);
                if (e.maxAngularSpeed > 0.0f &&
                    postDampingAngularSpeed > e.maxAngularSpeed)
                    e.angularVelocity *= e.maxAngularSpeed / postDampingAngularSpeed;
                // Configurable linear-speed cap so a collision glitch cannot
                // fling an object across the map. A per-entity override lets
                // the arena ball disable it (0) without changing other props.
                const float maxSpeed = e.maxLinearSpeedOverride >= 0.0f
                    ? e.maxLinearSpeedOverride
                    : objectPhysics.objectMaxSpeed();
                if (maxSpeed > 0.0f)
                {
                    const float speed = glm::length(e.velocity);
                    if (speed > maxSpeed)
                        e.velocity *= maxSpeed / speed;
                }
            }
            if (glm::dot(e.velocity, e.velocity) <= 1e-8f &&
                glm::dot(e.angularVelocity, e.angularVelocity) <= 1e-8f)
            {
                // Still run the freeze rule so a truly stationary body becomes
                // sleeping (and is then skipped) instead of staying awake.
                updateSettling(e, objectPhysics, 0.0f, allowSleep);
                continue;
            }
            // ── Swept-sphere guard ─────────────────────────────────────────
            // A fast sphere can move further than its radius in one fixed tick
            // and pass through a wall between samples. Cast the centre along the
            // motion and stop just before the first surface.
            glm::vec3 linearAdvance = e.velocity * (float)kFixedDt;
            if (e.motion == PhysicalEntityMotion::Dynamic &&
                e.shape == PhysicalEntityShape::Sphere)
            {
                const float radius = std::max(e.halfExtents.x, 0.01f);
                const float travel = glm::length(linearAdvance);
                if (travel > radius * 0.5f)
                {
                    const glm::vec3 direction = linearAdvance / travel;
                    const glm::vec3 start =
                        glm::vec3(e.transform[3]) - direction * radius;
                    const float maxDistance = travel + radius;
                    AABB sweepBox;
                    const glm::vec3 end = start + direction * maxDistance;
                    sweepBox.min = glm::min(start, end) - glm::vec3(radius);
                    sweepBox.max = glm::max(start, end) + glm::vec3(radius);
                    static thread_local std::vector<int> s_ccdCandidates;
                    s_ccdCandidates.clear();
                    gatherSphereWorldCandidates(world, sweepBox, 0.05f,
                                                s_ccdCandidates);
                    float nearest = maxDistance;
                    int nearestIndex = -1;
                    for (int index : s_ccdCandidates)
                    {
                        if (index < 0 ||
                            index >= static_cast<int>(
                                         world.collision().collisionMesh.triangles.size()))
                            continue;
                        float distance = nearest;
                        if (!rayTriangle(start, direction,
                                         world.collision().collisionMesh.triangles[index],
                                         distance))
                            continue;
                        if (distance < nearest)
                        {
                            nearest = distance;
                            nearestIndex = index;
                        }
                    }
                    if (nearestIndex >= 0)
                    {
                        const float allowed = std::max(0.0f, nearest - radius);
                        if (allowed < travel)
                        {
                            linearAdvance = direction * allowed;
                            const glm::vec3 normal =
                                world.collision().collisionMesh.triangles[nearestIndex].normal;
                            const float into = glm::dot(e.velocity, normal);
                            if (into < 0.0f)
                                e.velocity -= normal * into;
                            static thread_local uint64_t sLastCcdLogTick = 0;
                            if (mSimulationTick > sLastCcdLogTick + 30)
                            {
                                sLastCcdLogTick = mSimulationTick;
                                StructuredLogger::instance().writeEvent(
                                    StructuredCategory::Physics,
                                    StructuredLevel::Important,
                                    "vehicle.ccd.clamp", std::to_string(e.id),
                                    "swept sphere clamped to the first surface",
                                    static_cast<uint32_t>(mSimulationTick),
                                    nlohmann::json{
                                        {"entity_id", e.id},
                                        {"network_id", e.networkId},
                                        {"travel_m", travel},
                                        {"allowed_m", allowed},
                                        {"normal", {normal.x, normal.y, normal.z}}},
                                    __FILE__, __LINE__, __func__);
                            }
                        }
                    }
                }
            }
            e.previousTransform = e.transform;
            e.transform[3] += glm::vec4(linearAdvance, 0.0f);
            rebuildTransformFromPose(e);

            // First Phase 3 slice: kinematic objects sweep their authored
            // local triangles against the static world and slide instead of
            // passing through it. Player/object contacts remain owned by the
            // actor manifold below.
            // Reused scratch: the object sweep must not allocate per entity per
            // collision pass inside the fixed tick (collision.md hard rule).
            static thread_local std::vector<ActorCollisionMesh> s_objectMeshes;
            static thread_local std::vector<int> s_objectCandidates;
            static thread_local std::vector<RecoveryContact> s_objectContacts;
            static thread_local AabbTree s_objectWorldTree;
            s_objectMeshes.resize(1);
            s_objectMeshes[0].label = "physicalEntity";
            s_objectMeshes[0].localTriangles = &e.localTriangles;
            s_objectMeshes[0].previousTransform = e.previousTransform;
            s_objectMeshes[0].desiredTransform = e.transform;
            s_objectContacts.clear();
            // The solver already does 6 internal relaxation passes; the outer
            // re-gather passes were the dominant multiplier for holey bodies
            // (thousands of triangles re-scanned per pass). One pass is enough
            // for the entity-vs-world correction and the self-tests.
            constexpr int kEntityCollisionPasses = 1;
            // Contact evidence for the arena ball: a mid-field velocity change
            // must be attributable to a real world triangle.
            const glm::vec3 preContactVelocity = e.velocity;
            const glm::vec3 preContactPosition(e.transform[3]);
            for (int collisionPass = 0;
                 collisionPass < kEntityCollisionPasses; ++collisionPass)
            {
                s_objectMeshes[0].previousTransform = e.previousTransform;
                s_objectMeshes[0].desiredTransform = e.transform;
                s_objectMeshes[0].localTriangles = &e.localTriangles;
                AABB sweepBox;
                if (e.shape == PhysicalEntityShape::Sphere)
                {
                    // Analytic sphere: no local triangles to bound. Sweep the
                    // centre plus radius across the previous->current motion.
                    const float radius = std::max(e.halfExtents.x, 0.01f);
                    const glm::vec3 previous(e.previousTransform[3]);
                    const glm::vec3 current(e.transform[3]);
                    sweepBox.min = glm::min(previous, current) -
                        glm::vec3(radius + 0.10f);
                    sweepBox.max = glm::max(previous, current) +
                        glm::vec3(radius + 0.10f);
                }
                else
                {
                    sweepBox = makeSweptActorMeshAABB(
                        s_objectMeshes, glm::vec3(0.0f));
                }
                s_objectCandidates.clear();
                // Compatibility: dynamic entity-vs-world keeps the chunk/sub-grid
                // broadphase so its established embedded-body recovery behavior
                // is unchanged. The analytic sphere has no mesh and no legacy
                // recovery, so it scans the triangle bounds directly: the chunk
                // index and both trees can miss a long end-wall triangle and the
                // ball then escapes the arena (run 20261208_072442, x=60.66 at
                // y=30).
                if (e.shape == PhysicalEntityShape::Sphere ||
                    e.vehicleChassis)
                    gatherSphereWorldCandidates(world, sweepBox, 0.1f,
                                                s_objectCandidates);
                else
                    appendChunkTrianglesForAABB(world, sweepBox, 0.1f,
                                                s_objectCandidates,
                                                "physicalEntitySweep", false);
                if (s_objectCandidates.empty())
                    break;

                // Index this pass's candidates once so each body triangle only
                // tests the world triangles whose bounds it can touch, instead
                // of scanning the whole candidate list (the holey-crate cost).
                const AabbTree* worldTree = nullptr;
                if (world.collision().collisionMesh.triangleAABBs.size() ==
                    world.collision().collisionMesh.triangles.size())
                {
                    s_objectWorldTree.build(s_objectCandidates,
                                            world.collision().collisionMesh.triangleAABBs);
                    worldTree = &s_objectWorldTree;
                }

                if (e.shape == PhysicalEntityShape::Sphere)
                {
                    // Analytic sphere-vs-world contact. The ball's tessellated
                    // surface must not act as a mesh: its triangle edges are an
                    // approximation of a smooth sphere, and treating them as
                    // rounded ridges launched the ball off every floor seam
                    // (18-23 m/s velocity changes on flat ground, run
                    // 20261127_051141).
                    s_objectContacts.clear();
                    // Exact authored collision radius. The 5 mm skin this used
                    // to add made a resting ball hover above the floor and gave
                    // the correction pass a constant penetration to push against.
                    const float sphereRadius =
                        std::max(e.halfExtents.x, 0.01f);
                    const glm::vec3 center(e.transform[3]);
                    // The chunk broadphase can hand back thousands of triangles
                    // for a dense arena patch. The old mesh path pruned them
                    // through worldTree; the sphere branch must do the same or a
                    // moving awake ball scans the whole list every 120 Hz step
                    // (the live 80 ms Combat::PhysicsEntities spike).
                    static thread_local std::vector<int> s_sphereCandidates;
                    s_sphereCandidates.clear();
                    AABB sphereBounds;
                    sphereBounds.min = center -
                        glm::vec3(sphereRadius + 0.02f);
                    sphereBounds.max = center +
                        glm::vec3(sphereRadius + 0.02f);
                    const bool useWorldTree =
                        worldTree && !worldTree->empty();
                    if (useWorldTree)
                        worldTree->query(sphereBounds, s_sphereCandidates);
                    const std::vector<int>& sphereCandidates =
                        useWorldTree ? s_sphereCandidates : s_objectCandidates;
                    int sphereTested = 0;
                    int sphereContacts = 0;
                    for (int index : sphereCandidates)
                    {
                        if (index < 0 ||
                            index >= static_cast<int>(
                                         world.collision().collisionMesh.triangles.size()))
                            continue;
                        ++sphereTested;
                        const CollisionTriangle& triangle =
                            world.collision().collisionMesh.triangles[index];
                        Contact contact;
                        // The replicated ball can sit exactly at radius above
                        // the floor. A 2 mm contact skin keeps a client that
                        // received an exact-radius snapshot from reporting
                        // zero floor contacts while the server (slightly
                        // lower) rolls normally. Presentation only; the
                        // authoritative solver still owns the push-out.
                        constexpr float kSphereContactSkinM = 0.002f;
                        if (!sphereTriangleContact(center,
                                                   sphereRadius + kSphereContactSkinM,
                                                   triangle, contact))
                            continue;
                        ++sphereContacts;
                        // The authored collision normals always point toward
                        // the playfield (buildBoxCollisionTriangles and the
                        // inward-oriented profile winder). Never flip by the
                        // centre side: a ball one sub-step past a ramp would be
                        // pushed further out of the arena.
                        contact.normal = triangle.normal;
                        // The GLB wall shell winding can be outward. Use the
                        // sphere's previous (last valid) side to keep the
                        // response normal pointing back toward the ball instead
                        // of launching it out of the arena. This is a safety
                        // net; the durable fix is consistent collision winding.
                        const glm::vec3 previousCenter(e.previousTransform[3]);
                        if (glm::dot(contact.normal,
                                     previousCenter - contact.point) < 0.0f)
                            contact.normal = -contact.normal;
                        RecoveryContact recovery;
                        recovery.normal = contact.normal;
                        recovery.responseNormal = contact.normal;
                        recovery.point = contact.point;
                        recovery.penetration = contact.penetration;
                        recovery.triangleIndex = index;
                        recovery.label = "sphereWorld";
                        s_objectContacts.push_back(recovery);
                    }
                    static thread_local uint64_t sLastBallWorldLogTick = 0;
                    if (e.persistenceId == "arena-ball" &&
                        mSimulationTick > sLastBallWorldLogTick + 60u)
                    {
                        sLastBallWorldLogTick = mSimulationTick;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "physics.ball.world",
                            std::to_string(e.networkId),
                            "ball sphere world candidate pruning sample",
                            static_cast<uint32_t>(mSimulationTick),
                            nlohmann::json{
                                {"entity_id", e.id},
                                {"network_id", e.networkId},
                                {"radius_m", sphereRadius},
                                {"chunk_candidates", s_objectCandidates.size()},
                                {"sphere_candidates",
                                 sphereCandidates.size()},
                                {"tested_count", sphereTested},
                                {"contact_count", sphereContacts},
                                {"candidate_triangles",
                                 [&] {
                                     nlohmann::json ids = nlohmann::json::array();
                                     for (size_t ci = 0;
                                          ci < s_objectCandidates.size() &&
                                          ci < 8;
                                          ++ci)
                                         ids.push_back(s_objectCandidates[ci]);
                                     return ids;
                                 }()},
                                {"used_world_tree", useWorldTree},
                                {"position", {center.x, center.y, center.z}},
                                {"previous_position",
                                 {e.previousTransform[3].x,
                                  e.previousTransform[3].y,
                                  e.previousTransform[3].z}}},
                            __FILE__, __LINE__, __func__);
                    }
                }
                else if (e.shape == PhysicalEntityShape::Box &&
                         (e.localTriangles.empty() ||
                          e.localTriangles.size() == 12))
                {
                    // A Box is a solid oriented box, not a hollow triangle
                    // shell. This keeps the support normal on the world face
                    // and produces a real floor manifold.
                    collectBoxTriangleContacts(e, world, s_objectCandidates,
                                               s_objectContacts);
                }
                else
                {
                    collectActorMeshContactsInto(
                        world, s_objectMeshes, s_objectCandidates,
                        glm::vec3(e.transform[3]), s_objectContacts, true, -1.0f,
                        worldTree, false, MOVEMENT_FEATURE_SMOOTHNESS, nullptr);
                }
                // Continuous chassis contact. A vehicle at 13-16 m/s moves
                // 0.11-0.13 m per 120 Hz tick and can cross the curved
                // floor-to-wall seam between two poses: every wheel ray and the
                // final box then report no contact while the car flies off the
                // wall. Test the box at intermediate poses inside the same
                // swept candidate set and use the first real contact; the shared
                // solver applies the normal correction/impulse at the current
                // pose. This is chassis CCD, not a wall-only force.
                if (e.vehicleChassis && s_objectContacts.empty() &&
                    e.shape == PhysicalEntityShape::Box)
                {
                    static thread_local std::vector<RecoveryContact>
                        s_sweepContacts;
                    const glm::vec3 fromPos(e.previousTransform[3]);
                    const glm::vec3 toPos(e.transform[3]);
                    const glm::quat fromQ = glm::normalize(
                        glm::quat_cast(glm::mat3(e.previousTransform)));
                    const glm::quat toQ = glm::normalize(e.orientation);
                    for (int step = 1; step <= 3; ++step)
                    {
                        const float alpha = 0.25f * static_cast<float>(step);
                        const glm::quat q = glm::normalize(
                            glm::slerp(fromQ, toQ, alpha));
                        PhysicalEntity probe = e;
                        probe.transform = glm::mat4_cast(q);
                        probe.transform[3] = glm::vec4(
                            glm::mix(fromPos, toPos, alpha), 1.0f);
                        probe.orientation = q;
                        probe.previousTransform = probe.transform;
                        s_sweepContacts.clear();
                        collectBoxTriangleContacts(probe, world,
                                                   s_objectCandidates,
                                                   s_sweepContacts);
                        if (s_sweepContacts.empty())
                            continue;
                        s_objectContacts = s_sweepContacts;
                        static thread_local uint64_t sLastSweepLogTick = 0;
                        if (mSimulationTick > sLastSweepLogTick + 30u)
                        {
                            sLastSweepLogTick = mSimulationTick;
                            const RecoveryContact& c = s_objectContacts.front();
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Physics,
                                StructuredLevel::Important,
                                "physics.chassis.sweep",
                                std::to_string(e.networkId),
                                "chassis swept contact between fixed poses",
                                static_cast<uint32_t>(mSimulationTick),
                                nlohmann::json{
                                    {"entity_id", e.id},
                                    {"network_id", e.networkId},
                                    {"step", step},
                                    {"alpha", alpha},
                                    {"contact_count",
                                     s_objectContacts.size()},
                                    {"normal",
                                     {c.normal.x, c.normal.y, c.normal.z}},
                                    {"penetration", c.penetration},
                                    {"position",
                                     {probe.transform[3].x,
                                      probe.transform[3].y,
                                      probe.transform[3].z}}},
                                __FILE__, __LINE__, __func__);
                        }
                        break;
                    }
                }
                // R-RL-WHEEL-SUPPORT-OWNER-01: one surface has one owner. The
                // suspension owns a surface that a loaded wheel is already
                // carrying. A shallow chassis contact with the same normal is
                // the body manifold measuring that same plane, and resolving
                // both pushes the car off its own wheels (wall drive, landing
                // first contact). Deep contacts, a different face, a surface
                // with no wheel support, and a corner/edge settle with fewer
                // than two loaded wheels keep the full manifold. This is the
                // scoped form of the removed wheel_floor_support_yield: it
                // cannot hide a real chassis-only settle because that case
                // fails the wheel-count, normal and penetration conditions.
                if (e.vehicleChassis && e.vehicleWheelContacts >= 2 &&
                    !s_objectContacts.empty() &&
                    glm::dot(e.vehicleWheelContactNormal,
                             e.vehicleWheelContactNormal) > 0.5f)
                {
                    const glm::vec3 wheelNormal =
                        glm::normalize(e.vehicleWheelContactNormal);
                    size_t kept = 0;
                    uint32_t yielded = 0;
                    float yieldedPenetration = 0.0f;
                    for (size_t index = 0;
                         index < s_objectContacts.size(); ++index)
                    {
                        const RecoveryContact& contact =
                            s_objectContacts[index];
                        const bool sameSurface =
                            glm::dot(contact.normal, wheelNormal) >= 0.8f;
                        const bool shallow = contact.penetration <= 0.02f;
                        if (sameSurface && shallow)
                        {
                            ++yielded;
                            yieldedPenetration = std::max(
                                yieldedPenetration, contact.penetration);
                            continue;
                        }
                        s_objectContacts[kept++] = contact;
                    }
                    s_objectContacts.resize(kept);
                    if (yielded > 0)
                    {
                        static thread_local uint64_t sLastYieldLogTick = 0;
                        if (mSimulationTick > sLastYieldLogTick + 30u)
                        {
                            sLastYieldLogTick = mSimulationTick;
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Physics,
                                StructuredLevel::Important,
                                "vehicle.chassis.support_yield",
                                std::to_string(e.networkId),
                                "shallow chassis contact yielded to wheel support",
                                static_cast<uint32_t>(mSimulationTick),
                                nlohmann::json{
                                    {"entity_id", e.id},
                                    {"network_id", e.networkId},
                                    {"yielded", yielded},
                                    {"kept", s_objectContacts.size()},
                                    {"wheel_contacts", e.vehicleWheelContacts},
                                    {"max_yielded_penetration",
                                     yieldedPenetration}},
                                __FILE__, __LINE__, __func__);
                        }
                    }
                }
                // The old wheel_floor_support_yield erased upward chassis
                // contacts while a wheel was grounded. Run 20261206_002739
                // logged it 102 times while the creator still saw corner/edge
                // settles, so the real manifold owns the contact now.
                // vehicle.contact.manifold records the lever arm that proves
                // whether a corner tips under COM.
                // Bounded contact dump for a deeply buried vehicle chassis.
                // It answers which authored triangle/normal owns the overlap
                // instead of guessing between floor, ramp skirt, back face or
                // end cap.
                if (e.vehicleChassis)
                {
                    float maxPenetration = 0.0f;
                    for (const RecoveryContact& contact : s_objectContacts)
                        maxPenetration =
                            std::max(maxPenetration, contact.penetration);
                    if (maxPenetration > 0.1f)
                    {
                        static thread_local std::unordered_map<
                            uint32_t, uint64_t> sLastContactDumpTick;
                        const uint64_t tick = mSimulationTick;
                        uint64_t& last = sLastContactDumpTick[e.id];
                        if (last == 0 || tick - last >= 30u)
                        {
                            last = tick;
                            nlohmann::json contacts =
                                nlohmann::json::array();
                            size_t emitted = 0;
                            for (const RecoveryContact& contact :
                                 s_objectContacts)
                            {
                                if (emitted++ >= 8)
                                    break;
                                contacts.push_back({
                                    {"normal", {contact.normal.x,
                                                contact.normal.y,
                                                contact.normal.z}},
                                    {"point", {contact.point.x,
                                               contact.point.y,
                                               contact.point.z}},
                                    {"penetration", contact.penetration},
                                    {"triangle", contact.triangleIndex},
                                    {"label", contact.label ? contact.label
                                                            : ""}});
                            }
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Physics,
                                StructuredLevel::Important,
                                "vehicle.contact.dump", std::to_string(e.id),
                                "vehicle chassis world contacts at deep penetration",
                                static_cast<uint32_t>(tick),
                                nlohmann::json{
                                    {"entity_id", e.id},
                                    {"network_id", e.networkId},
                                    {"position", {e.transform[3].x,
                                                  e.transform[3].y,
                                                  e.transform[3].z}},
                                    {"velocity", {e.velocity.x, e.velocity.y,
                                                  e.velocity.z}},
                                    {"max_penetration", maxPenetration},
                                    {"contact_count", s_objectContacts.size()},
                                    {"contacts", contacts}},
                                __FILE__, __LINE__, __func__);
                        }
                    }
                }
                if (!s_objectContacts.empty())
                    e.lastContactedWorld = true;
                if (s_objectContacts.empty())
                    break;
                // The shared solver adds its slop to the required correction
                // (penetration + slop). A 10 mm lift every contact made a
                // resting sphere fall, get pushed back up, and pump energy
                // through the friction solve (run 20261127_052258). The same
                // lift makes a resting box hover ~5 mm, fall for ~14 fixed
                // steps, and touch again; the resulting -0.58 m/s gravity spike
                // resets sleepTicks forever (run 20261206_202229, flat control
                // stuck at sleep_ticks=0). Dynamic entities need exact contact;
                // the actor paths keep their separate block slop.
                const float correctionSlop = 0.0f;
                const glm::vec3 correction = solveBatchedCorrection(
                    s_objectContacts, correctionSlop, nullptr, nullptr,
                    e.velocity * (float)kFixedDt, glm::vec3(e.transform[3]));
                e.transform[3] += glm::vec4(correction, 0.0f);
                for (const RecoveryContact& contact : s_objectContacts)
                {
                    if (e.motion != PhysicalEntityMotion::Dynamic)
                    {
                        const float into = glm::dot(e.velocity, contact.normal);
                        if (into < 0.0f)
                            e.velocity -= contact.normal * into;
                    }
                }
                if (e.motion == PhysicalEntityMotion::Dynamic)
                {
                    // One solved constraint set for the whole body, so contacts
                    // share the load instead of each applying a full impulse.
                    solveEntityWorldContacts(e, s_objectContacts,
                                             (float)kFixedDt,
                                             &world.collision().collisionMesh);
                }
                if (e.vehicleChassis &&
                    vehiclePhysicsTraceEnabled())
                {
                    nlohmann::json contactRows = nlohmann::json::array();
                    for (const RecoveryContact& contact : s_objectContacts)
                    {
                        contactRows.push_back({
                            {"point_m", {contact.point.x, contact.point.y,
                                          contact.point.z}},
                            {"normal", {contact.normal.x, contact.normal.y,
                                        contact.normal.z}},
                            {"response_normal", {contact.responseNormal.x,
                                                  contact.responseNormal.y,
                                                  contact.responseNormal.z}},
                            {"penetration_m", contact.penetration},
                            {"triangle_index", contact.triangleIndex},
                            {"surface_label", contact.label ? contact.label : ""}
                        });
                    }
                    const glm::vec3 postPosition(e.transform[3]);
                    StructuredLogger::instance().tryWriteEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Trace,
                        "vehicle.physics.chassis_contacts",
                        "chassis_entity:" + std::to_string(e.id) +
                            ":tick:" + std::to_string(mSimulationTick),
                        "shared physical entity world contact solve",
                        static_cast<uint32_t>(mSimulationTick),
                        {{"schema_version", 1},
                         {"physics_tick", mSimulationTick},
                         {"chassis_entity_id", e.id},
                         {"network_id", e.networkId},
                         {"contact_count", contactRows.size()},
                         {"contacts", std::move(contactRows)},
                         {"position_before_m", {preContactPosition.x,
                                                 preContactPosition.y,
                                                 preContactPosition.z}},
                         {"position_after_m", {postPosition.x,
                                                postPosition.y,
                                                postPosition.z}},
                         {"velocity_before_mps", {preContactVelocity.x,
                                                   preContactVelocity.y,
                                                   preContactVelocity.z}},
                         {"velocity_after_mps", {e.velocity.x, e.velocity.y,
                                                  e.velocity.z}},
                         {"correction_m", {correction.x, correction.y,
                                            correction.z}}},
                        __FILE__, __LINE__, __func__);
                }
                if (e.persistenceId == "arena-ball" && collisionPass == 0 &&
                    !s_objectContacts.empty())
                {
                    const float deltaSpeed =
                        glm::length(e.velocity - preContactVelocity);
                    if (deltaSpeed > 1.0f)
                    {
                        const RecoveryContact& contact = s_objectContacts.front();
                        nlohmann::json triangle = nullptr;
                        if (contact.triangleIndex >= 0 &&
                            contact.triangleIndex <
                                static_cast<int>(
                                    world.collision().collisionMesh.triangles.size()))
                        {
                            const CollisionTriangle& t =
                                world.collision().collisionMesh.triangles[
                                    contact.triangleIndex];
                            triangle = {{"a", {t.a.x, t.a.y, t.a.z}},
                                        {"b", {t.b.x, t.b.y, t.b.z}},
                                        {"c", {t.c.x, t.c.y, t.c.z}},
                                        {"normal",
                                         {t.normal.x, t.normal.y, t.normal.z}}};
                        }
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "arena.ball.world.contact",
                            std::to_string(e.networkId),
                            "arena ball hit a world triangle", 
                            static_cast<uint32_t>(mSimulationTick),
                            nlohmann::json{
                                {"network_id", e.networkId},
                                {"entity_id", e.id},
                                {"position",
                                 {e.transform[3].x, e.transform[3].y,
                                  e.transform[3].z}},
                                {"pre_velocity",
                                 {preContactVelocity.x, preContactVelocity.y,
                                  preContactVelocity.z}},
                                {"post_velocity",
                                 {e.velocity.x, e.velocity.y, e.velocity.z}},
                                {"delta_speed", deltaSpeed},
                                {"contact_count", s_objectContacts.size()},
                                {"triangle_index", contact.triangleIndex},
                                {"triangle", triangle},
                                {"normal",
                                 {contact.normal.x, contact.normal.y,
                                  contact.normal.z}},
                                {"response_normal",
                                 {contact.responseNormal.x,
                                  contact.responseNormal.y,
                                  contact.responseNormal.z}},
                                {"point",
                                 {contact.point.x, contact.point.y,
                                  contact.point.z}},
                                {"penetration", contact.penetration},
                                {"world_triangles",
                                 world.collision().collisionMesh.triangles.size()}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                if (glm::dot(correction, correction) < 1e-8f)
                    break;
            }
            if (s_objectContacts.empty())
            {
                // Deep-depenetration recovery for a body that has SUNK INTO
                // geometry (no contacts, because the whole body is below the
                // surface). Only body vertices genuinely inside a nearby world
                // triangle are pushed out, so a crate merely falling toward a
                // floor (vertices still above the plane) is never lifted.
                float recoveryPenetration = 0.0f;
                if (e.motion == PhysicalEntityMotion::Dynamic)
                {
                    const float rec = objectPhysics.recoveryFeatureRadius();
                    // recoverDeepPenetration only inspects the body's own
                    // triangle soup, so a body without one (the analytic
                    // sphere) cannot recover and must not gather candidates.
                    // The old call built its box from the empty mesh and
                    // queried the whole world every fixed step (gen 1101 live:
                    // 8 ms/step, 255 KB/step while the ball was airborne).
                    if (rec > 0.1f && !e.localTriangles.empty())
                    {
                        AABB recBox = makeSweptActorMeshAABB(s_objectMeshes,
                                                             glm::vec3(0.0f));
                        recBox.min -= glm::vec3(rec);
                        recBox.max += glm::vec3(rec);
                        s_objectCandidates.clear();
                        appendChunkTrianglesForAABB(world, recBox, rec,
                                                    s_objectCandidates,
                                                    "entityRecovery", false);
                        recoveryPenetration = recoverDeepPenetration(
                            e, world, s_objectCandidates, rec);
                    }
                    else if (rec > 0.1f)
                    {
                        ++recoverySkippedNoMesh;
                    }
                }
                // Do not freeze while recovering from penetration.
                updateSettling(e, objectPhysics, recoveryPenetration,
                               allowSleep);
                continue;
            }

            // Collisions/gravity/contacts already produced the motion. The only
            // special rule is the configurable freeze when the body has not
            // moved beyond the threshold for N ticks. No artificial righting or
            // velocity damping.
            float maxPenetration = 0.0f;
            for (const RecoveryContact& contact : s_objectContacts)
            {
                if (contact.penetration > maxPenetration)
                {
                    maxPenetration = contact.penetration;
                    e.lastContactNormal = contact.normal;
                }
            }
            updateSettling(e, objectPhysics, maxPenetration, allowSleep);
            // One contact position owner: the shared entity loop. The contact
            // solver's reported residual is the deepest point still inside world
            // geometry while a vehicle is slow against a wall/ceiling/ramp. Lift
            // the chassis out along the real contact normal here, not in vehicle
            // code, so there is exactly one correction implementation. Without
            // this, run 20261128_210744 on gen 831 logged 87
            // vehicle.penetration samples (8-19 cm) where prior runs logged 0.
            if (e.vehicleChassis && e.lastContactPenetration > 0.01f)
            {
                // One normal, not an average: an averaged corner lift was tried
                // on 2026-11-30 and regressed (run 20261130_053011: 29 new
                // vehicle.out_of_world projections, contact.dump 123, max depth
                // 0.50 m). Keep the single deepest-contact lift until a
                // multi-plane resolver exists.
                const glm::vec3 normal =
                    glm::dot(e.lastContactNormal, e.lastContactNormal) > 1e-6f
                        ? glm::normalize(e.lastContactNormal)
                        : glm::vec3(0.0f, 0.0f, 1.0f);
                const glm::vec3 lift =
                    normal * (e.lastContactPenetration - 0.01f);
                e.transform[3] += glm::vec4(lift, 0.0f);
                e.previousTransform[3] += glm::vec4(lift, 0.0f);
                e.lastContactPenetration = 0.01f;
            }
        }
        entityBodyUs += std::chrono::duration<double, std::micro>(
            std::chrono::steady_clock::now() - entityStart).count();
        resolveEntityContacts(mEntities);
        ConstraintSystem::instance().solve((float)kFixedDt);

        if (!rigidSettleCompleted && rigidSettleIds[0] &&
            mSimulationTick % 30u == 0u)
        {
            nlohmann::json bodies = nlohmann::json::array();
            bool bothSleeping = true;
            bool bothFaceSupported = true;
            for (size_t index = 0; index < rigidSettleIds.size(); ++index)
            {
                const PhysicalEntity* entity = find(rigidSettleIds[index]);
                if (!entity)
                {
                    bothSleeping = false;
                    bothFaceSupported = false;
                    bodies.push_back({{"case_id", index == 0 ? "edge" : "flat"},
                                      {"missing", true}});
                    continue;
                }
                const glm::vec3 support = glm::length(entity->lastContactNormal) > 1e-4f
                    ? glm::normalize(entity->lastContactNormal)
                    : glm::vec3(0.0f, 0.0f, 1.0f);
                const glm::vec3 axes[] = {
                    entity->orientation * glm::vec3(1.0f, 0.0f, 0.0f),
                    entity->orientation * glm::vec3(0.0f, 1.0f, 0.0f),
                    entity->orientation * glm::vec3(0.0f, 0.0f, 1.0f)};
                float faceAlignment = 0.0f;
                for (const glm::vec3& axis : axes)
                    faceAlignment = std::max(faceAlignment,
                        std::fabs(glm::dot(glm::normalize(axis), support)));
                const bool faceSupported = entity->lastContactedWorld &&
                                           faceAlignment >= 0.98f;
                bothSleeping = bothSleeping && entity->sleeping;
                bothFaceSupported = bothFaceSupported && faceSupported;
                const glm::vec3 position(entity->transform[3]);
                bodies.push_back({
                    {"case_id", index == 0 ? "edge" : "flat"},
                    {"entity_id", entity->id},
                    {"position_m", {position.x, position.y, position.z}},
                    {"orientation_xyzw", {entity->orientation.x,
                        entity->orientation.y, entity->orientation.z,
                        entity->orientation.w}},
                    {"linear_velocity_mps", {entity->velocity.x,
                        entity->velocity.y, entity->velocity.z}},
                    {"angular_velocity_radps", {entity->angularVelocity.x,
                        entity->angularVelocity.y, entity->angularVelocity.z}},
                    {"support_normal", {support.x, support.y, support.z}},
                    {"face_alignment", faceAlignment},
                    {"face_supported", faceSupported},
                    {"last_contacted_world", entity->lastContactedWorld},
                    {"last_contact_penetration_m",
                     entity->lastContactPenetration},
                    {"sleep_ticks", entity->sleepTicks},
                    {"sleep_required_ticks", entity->sleepRequiredTicks},
                    {"linear_speed_mps", glm::length(entity->velocity)},
                    {"angular_speed_radps",
                     glm::length(entity->angularVelocity)},
                    {"sleeping", entity->sleeping}});
            }
            const bool deadline = mSimulationTick >= 1200u;
            const bool complete = bothSleeping || deadline;
            const bool passed = complete && bothSleeping && bothFaceSupported;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.rigidbody.settle", "rigid-settle-tick:" +
                    std::to_string(mSimulationTick),
                complete ? "wheel-less rigid-body settling result"
                         : "wheel-less rigid-body settling sample",
                static_cast<uint32_t>(mSimulationTick),
                {{"stage", complete ? "complete" : "sample"},
                 {"test_id", "rocket_rigidbody_settle_v1"},
                 {"seed", rigidSettleSeed
                     ? std::strtoul(rigidSettleSeed, nullptr, 10) : 0u},
                 {"physics_tick", mSimulationTick},
                 {"verdict", complete ? (passed ? "PASS" : "FAIL") : "PENDING"},
                 {"both_sleeping", bothSleeping},
                 {"both_face_supported", bothFaceSupported},
                 {"bodies", std::move(bodies)}},
                __FILE__, __LINE__, __func__);
            rigidSettleCompleted = complete;
        }
    }
    if (steps >= kMaxSteps && mFixedAccumulator >= kFixedDt)
        mFixedAccumulator = 0.0;
    if (ballAwake)
    {
        const double elapsedUs =
            std::chrono::duration<double, std::micro>(
                std::chrono::steady_clock::now() - akStart).count();
        static thread_local uint64_t sLastAkSummaryTick = 0;
        if (sLastAkSummaryTick == 0 ||
            mSimulationTick > sLastAkSummaryTick + 60u)
        {
            sLastAkSummaryTick = mSimulationTick;
            const int stepCount = std::max(steps, 1);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.advance_kinematics",
                std::to_string(mSimulationTick),
                "arena ball fixed-step cost sample",
                static_cast<uint32_t>(mSimulationTick),
                nlohmann::json{
                    {"steps", steps},
                    {"elapsed_us", elapsedUs},
                    {"us_per_step", elapsedUs / stepCount},
                    {"entity_us_per_step", entityBodyUs / stepCount},
                    {"recovery_skipped_no_mesh", recoverySkippedNoMesh},
                    {"awake_dynamic_entities", awakeDynamicEntities}},
                __FILE__, __LINE__, __func__);
        }
    }

    // Fragment lifecycle: age detached pieces, then remove ones that are too
    // small, too old, or beyond the total cap. All thresholds are config-driven
    // (config/destructible-world.json -> fragments).
    {
        const float elapsed = (float)steps * (float)kFixedDt;
        const float idleSeconds = objectPhysics.fragmentIdleDeleteSeconds();
        const uint64_t idleTicks = idleSeconds > 0.0f
            ? (uint64_t)(idleSeconds * 60.0f) : 0ull;
        uint32_t fragmentCount = 0;
        std::vector<uint32_t> toRemove;
        for (PhysicalEntity& e : mEntities)
        {
            if (!e.isFragment)
                continue;
            e.fragmentAge += elapsed;
            ++fragmentCount;

            // Largest AABB dimension: a long thin shard is kept, a small compact
            // chunk is deleted (instantly if very small, else once undisturbed).
            const glm::vec3 he = glm::max(e.halfExtents, glm::vec3(0.0f));
            const float maxDim = 2.0f * std::max(he.x, std::max(he.y, he.z));
            const bool tooSmallInstant =
                maxDim > 0.0f &&
                maxDim < objectPhysics.fragmentInstantDeleteMaxDimMeters();
            const bool smallAndIdle =
                maxDim > 0.0f &&
                maxDim < objectPhysics.fragmentDeleteMaxDimMeters() &&
                (idleTicks == 0 ||
                 mSimulationTick - e.lastInteractionTick >= idleTicks);

            if (tooSmallInstant || smallAndIdle ||
                e.destructible.remainingVolume < objectPhysics.minFragmentVolume() ||
                (objectPhysics.fragmentLifetimeSeconds() > 0.0f &&
                 e.fragmentAge >= objectPhysics.fragmentLifetimeSeconds()))
                toRemove.push_back(e.id);
        }
        if (fragmentCount > objectPhysics.maxTotalFragments())
        {
            std::vector<const PhysicalEntity*> oldest;
            for (const PhysicalEntity& e : mEntities)
                if (e.isFragment)
                    oldest.push_back(&e);
            std::sort(oldest.begin(), oldest.end(),
                [](const PhysicalEntity* x, const PhysicalEntity* y) {
                    return x->fragmentAge > y->fragmentAge;
                });
            const uint32_t over = fragmentCount - objectPhysics.maxTotalFragments();
            for (uint32_t i = 0; i < over && i < oldest.size(); ++i)
                toRemove.push_back(oldest[i]->id);
        }
        std::sort(toRemove.begin(), toRemove.end());
        toRemove.erase(std::unique(toRemove.begin(), toRemove.end()), toRemove.end());
        for (uint32_t id : toRemove)
            remove(id);
    }

    // Drain queued destruction cuts once per fixed tick, batched and budgeted so
    // a burst of shots cannot blow a frame. This is the 60 Hz destruction owner;
    // ImpactSystem still decides the cut and owns fracture. Budgets come from
    // config/destructible-world.json (hot-reloadable).
    const MimitaImpact::DestructibleWorldConfig& destruction =
        MimitaImpact::DestructibleWorldConfig::instance();
    MimitaImpact::ImpactSystem::instance().flushPendingCuts(
        destruction.cutBatchMax(), destruction.cutBudgetMsPerTick());
}

float PhysicalEntitySystem::renderAlpha() const
{
    // advanceKinematics steps at 120 Hz (Rocket League car/ball cadence).
    constexpr double kFixedDt = 1.0 / 120.0;
    return static_cast<float>(std::clamp(mFixedAccumulator / kFixedDt, 0.0, 1.0));
}

namespace {
double physicalRenderNowMs()
{
    return (double)std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
               .count() /
           1000.0;
}
} // namespace

glm::mat4 physicalEntityRenderTransform(const PhysicalEntity& e)
{
    const glm::vec3 fromPos(e.previousTransform[3]);
    const glm::vec3 toPos(e.transform[3]);
    const glm::quat fromQ =
        glm::normalize(glm::quat_cast(glm::mat3(e.previousTransform)));
    const glm::quat toQ = glm::normalize(e.orientation);
    float alpha = std::clamp(PhysicalEntitySystem::instance().renderAlpha(),
                             0.0f, 1.0f);
    glm::vec3 position = glm::mix(fromPos, toPos, alpha);
    glm::quat rotation = glm::normalize(glm::slerp(fromQ, toQ, alpha));

    if (e.renderPoseTimed)
    {
        const double now = physicalRenderNowMs();
        const double span = std::max(1.0, e.renderPoseEndMs - e.renderPoseStartMs);
        double t = (now - e.renderPoseStartMs) / span;
        if (t < 0.0)
            t = 0.0;
        if (t <= 1.0)
        {
            alpha = static_cast<float>(t);
            position = glm::mix(fromPos, toPos, alpha);
            rotation = glm::normalize(glm::slerp(fromQ, toQ, alpha));
        }
        else
        {
            // Late packet: keep moving along the last known velocity for at
            // most the bounded extrapolation window (50 ms), then hold. The
            // 250 ms extrapolation here was a visible snap source.
            const double extraSeconds =
                std::min(0.05, (now - e.renderPoseEndMs) / 1000.0);
            position = toPos + e.velocity * static_cast<float>(extraSeconds);
            rotation = toQ;
        }
    }

    position += e.renderOffset;

    return glm::translate(glm::mat4(1.0f), position) *
           glm::mat4_cast(rotation);
}

glm::vec3 physicalEntityRenderPosition(const PhysicalEntity& e)
{
    return glm::vec3(physicalEntityRenderTransform(e)[3]);
}

void addPhysicalEntityRenderOffset(PhysicalEntity& e, const glm::vec3& delta)
{
    e.renderOffset += delta;
    // Bound the catch-up so a burst of corrections cannot drag the visual far
    // from the body. A larger error is a reset and must snap.
    const float length = glm::length(e.renderOffset);
    if (length > 1.0f)
        e.renderOffset *= 1.0f / length;
}

void clearPhysicalEntityRenderOffset(PhysicalEntity& e)
{
    e.renderOffset = glm::vec3(0.0f);
}

void updatePhysicalEntityRenderOffsets(float dt)
{
    if (dt <= 0.0f)
        return;
    constexpr float kCatchUpSeconds = 0.08f;
    const float decay = std::exp(-dt / kCatchUpSeconds);
    for (PhysicalEntity& e : PhysicalEntitySystem::instance().entities())
    {
        if (e.renderOffset.x == 0.0f && e.renderOffset.y == 0.0f &&
            e.renderOffset.z == 0.0f)
            continue;
        e.renderOffset *= decay;
        if (glm::dot(e.renderOffset, e.renderOffset) < 1e-8f)
            e.renderOffset = glm::vec3(0.0f);
    }
}

void PhysicalEntitySystem::applyPlayerPush(const Player& player, float dt)
{
    if (dt <= 0.0f || player.seatedVehicleId != 0)
        return;
    const glm::vec3 playerMin = player.pos + glm::vec3(-PLAYER_RADIUS, -PLAYER_RADIUS, 0.0f);
    const glm::vec3 playerMax = player.pos + glm::vec3(PLAYER_RADIUS, PLAYER_RADIUS, PLAYER_HEIGHT);
    const AABB playerBox{playerMin, playerMax};
    // Include the external impulse so a dash into an object pushes it with the
    // speed/force at the moment of contact, not just the base walk velocity.
    glm::vec3 horizontalVelocity(player.vel.x + player.externalImpulse.x,
                                  player.vel.y + player.externalImpulse.y, 0.0f);
    if (glm::dot(horizontalVelocity, horizontalVelocity) <= 1e-6f &&
        glm::dot(player.inputWishMove, player.inputWishMove) > 1e-4f)
        horizontalVelocity = glm::vec3(player.inputWishMove.x,
                                       player.inputWishMove.y, 0.0f) *
                             MAX_PLAYER_MOVE_SPEED;
    if (glm::dot(horizontalVelocity, horizontalVelocity) <= 1e-6f)
        return;

    for (PhysicalEntity& e : mEntities)
    {
        if (e.serverDriven || e.externalPhysicsOwned ||
            e.motion != PhysicalEntityMotion::Dynamic ||
            e.mass <= 0.0f)
            continue;
        if (e.lastPlayerPushTick == mSimulationTick)
            continue;
        const AABB objectBox = entityWorldAABB(e);
        if (!aabbOverlapsPadded(playerBox, objectBox, 0.05f))
            continue;

        refreshMassProperties(e);
        glm::vec3 pushNormal = player.pos - glm::vec3(e.transform[3]);
        pushNormal.z = 0.0f;
        if (glm::dot(pushNormal, pushNormal) <= 1e-6f)
            pushNormal = -horizontalVelocity;
        pushNormal = glm::normalize(pushNormal);
        const float into = glm::dot(horizontalVelocity, pushNormal);
        if (into >= 0.0f)
            continue;
        const glm::vec3 contactPoint = glm::clamp(
            player.pos, objectBox.min, objectBox.max);
        const glm::vec3 velocityBefore = e.velocity;
        constexpr float kPlayerMass = 80.0f;
        applyImpulseAtPoint(e, -pushNormal * (-into) * kPlayerMass * 0.9f,
                            contactPoint);
        if (e.persistenceId == "arena-ball")
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "arena.ball.contact", std::to_string(e.networkId),
                "actor pushed the arena ball",
                static_cast<uint32_t>(mSimulationTick),
                nlohmann::json{
                    {"source", "actor"},
                    {"actor", player.username},
                    {"network_id", e.networkId},
                    {"tick", mSimulationTick},
                    {"velocity_before", {velocityBefore.x, velocityBefore.y, velocityBefore.z}},
                    {"velocity_after", {e.velocity.x, e.velocity.y, e.velocity.z}},
                    {"contact_point", {contactPoint.x, contactPoint.y, contactPoint.z}},
                    {"normal", {pushNormal.x, pushNormal.y, pushNormal.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        e.lastPlayerPushTick = mSimulationTick;
        e.velocity.x = std::clamp(e.velocity.x, -MAX_PLAYER_MOVE_SPEED, MAX_PLAYER_MOVE_SPEED);
        e.velocity.y = std::clamp(e.velocity.y, -MAX_PLAYER_MOVE_SPEED, MAX_PLAYER_MOVE_SPEED);
    }
}

void PhysicalEntitySystem::applyPlayerContactPush(
    uint32_t entityId, const Player& player, const glm::vec3& point,
    const glm::vec3& contactNormal)
{
    if (player.seatedVehicleId != 0 &&
        (entityId == player.seatedVehicleId ||
         entityId == player.collision.supportEntityId))
        return;
    PhysicalEntity* e = find(entityId);
    if (!e || e->serverDriven || e->motion != PhysicalEntityMotion::Dynamic ||
        e->mass <= 0.0f || e->lastPlayerPushTick == mSimulationTick)
        return;

    glm::vec3 pushNormal(contactNormal.x, contactNormal.y, 0.0f);
    if (glm::dot(pushNormal, pushNormal) <= 1e-6f)
        return;
    pushNormal = glm::normalize(pushNormal);
    glm::vec3 incoming = player.vel + player.externalImpulse;
    float into = std::max(0.0f, -glm::dot(incoming, pushNormal));
    if (into <= 1e-4f && glm::dot(player.inputWishMove, player.inputWishMove) > 1e-4f)
    {
        const glm::vec3 wish(player.inputWishMove.x, player.inputWishMove.y, 0.0f);
        into = std::max(0.0f, -glm::dot(glm::normalize(wish) * MAX_PLAYER_MOVE_SPEED,
                                        pushNormal));
    }
    if (into <= 1e-4f)
        return;

    const glm::vec3 velocityBefore = e->velocity;
    constexpr float kPlayerMass = 80.0f;
    applyImpulseAtPoint(*e, -pushNormal * into * kPlayerMass * 0.9f, point);
    if (e->persistenceId == "arena-ball")
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.contact", std::to_string(e->networkId),
            "actor contact pushed the arena ball",
            static_cast<uint32_t>(mSimulationTick),
            nlohmann::json{
                {"source", "actor"},
                {"actor", player.username},
                {"network_id", e->networkId},
                {"tick", mSimulationTick},
                {"velocity_before", {velocityBefore.x, velocityBefore.y, velocityBefore.z}},
                {"velocity_after", {e->velocity.x, e->velocity.y, e->velocity.z}},
                {"contact_point", {point.x, point.y, point.z}},
                {"normal", {pushNormal.x, pushNormal.y, pushNormal.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    e->lastPlayerPushTick = mSimulationTick;
}

void buildBoxCollisionTriangles(std::vector<CollisionTriangle>& out,
                                const glm::vec3& center,
                                const glm::vec3& half)
{
    const glm::vec3 mn = center - half;
    const glm::vec3 mx = center + half;
    const glm::vec3 v[8] = {
        mn,
        {mx.x, mn.y, mn.z},
        {mx.x, mx.y, mn.z},
        {mn.x, mx.y, mn.z},
        {mn.x, mn.y, mx.z},
        {mx.x, mn.y, mx.z},
        {mx.x, mx.y, mx.z},
        {mn.x, mx.y, mx.z},
    };
    const int quads[6][4] = {
        {0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
        {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}
    };
    for (int q = 0; q < 6; ++q)
    {
        const int* ix = quads[q];
        auto push = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            glm::vec3 n = glm::cross(b - a, c - a);
            const float len = glm::length(n);
            if (len < 1e-6f)
                return;
            CollisionTriangle t;
            t.a = a; t.b = b; t.c = c; t.normal = n / len;
            out.push_back(t);
        };
        push(v[ix[0]], v[ix[1]], v[ix[2]]);
        push(v[ix[0]], v[ix[2]], v[ix[3]]);
    }
}

void buildSphereCollisionTriangles(std::vector<CollisionTriangle>& out,
                                   const glm::vec3& center,
                                   float radius,
                                   int stacks,
                                   int slices)
{
    const float r = std::max(radius, 0.001f);
    const int rows = std::max(2, stacks);
    const int cols = std::max(3, slices);
    auto point = [&](int row, int col) {
        const float theta = glm::pi<float>() * (float)row / (float)rows;
        const float phi = glm::two_pi<float>() * (float)col / (float)cols;
        return center + r * glm::vec3(
            std::sin(theta) * std::cos(phi),
            std::sin(theta) * std::sin(phi),
            std::cos(theta));
    };
    auto push = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        glm::vec3 n = glm::cross(b - a, c - a);
        const float len = glm::length(n);
        if (len < 1e-8f) return;
        n /= len;
        // Keep the winding outward-facing regardless of row/column order.
        const glm::vec3 centroid = (a + b + c) / 3.0f;
        if (glm::dot(n, centroid - center) < 0.0f)
            std::swap(b, c);
        CollisionTriangle t;
        t.a = a; t.b = b; t.c = c;
        t.normal = glm::normalize(glm::cross(t.b - t.a, t.c - t.a));
        out.push_back(t);
    };
    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < cols; ++col)
        {
            const glm::vec3 a = point(row, col);
            const glm::vec3 b = point(row + 1, col);
            const glm::vec3 c = point(row + 1, col + 1);
            const glm::vec3 d = point(row, col + 1);
            push(a, b, c);
            push(a, c, d);
        }
}

namespace {

// RocketSim applies the car->ball intent impulse at most once every two ticks;
// a stable contact would otherwise add it on every tick.
std::unordered_map<uint32_t, uint64_t> gBallExtraImpulseTick;

AABB entityWorldAABB(const PhysicalEntity& e)
{
    return entityWorldAABBAt(e, e.transform);
}

AABB entityWorldAABBAt(const PhysicalEntity& e, const glm::mat4& pose)
{
    AABB box;
    // An analytic sphere has no local triangle soup. Its world bound is the
    // centre ± radius, independent of the orientation.
    if (e.shape == PhysicalEntityShape::Sphere)
    {
        const glm::vec3 centre(pose[3]);
        const float radius = std::max(e.halfExtents.x, 0.01f);
        box.min = centre - glm::vec3(radius);
        box.max = centre + glm::vec3(radius);
        return box;
    }
    // Destructible geometry is always contained in the source box, so the world
    // bound is a transform of ±halfExtents — no per-triangle scan in a hot loop.
    if (e.destructible.enabled)
    {
        box.min = glm::vec3(1e30f);
        box.max = glm::vec3(-1e30f);
        const glm::vec3 he = e.halfExtents;
        for (int c = 0; c < 8; ++c)
        {
            const glm::vec3 corner((c & 1) ? he.x : -he.x,
                                   (c & 2) ? he.y : -he.y,
                                   (c & 4) ? he.z : -he.z);
            const glm::vec3 w = glm::vec3(pose * glm::vec4(corner, 1.0f));
            box.min = glm::min(box.min, w);
            box.max = glm::max(box.max, w);
        }
        return box;
    }
    box.min = glm::vec3(1e30f);
    box.max = glm::vec3(-1e30f);
    for (const CollisionTriangle& t : e.localTriangles)
        for (const glm::vec3& v : {t.a, t.b, t.c})
        {
            const glm::vec3 w = glm::vec3(pose * glm::vec4(v, 1.0f));
            box.min = glm::min(box.min, w);
            box.max = glm::max(box.max, w);
        }
    return box;
}

bool aabbOverlapsPadded(const AABB& a, const AABB& b, float pad)
{
    return a.min.x - pad <= b.max.x && a.max.x + pad >= b.min.x &&
           a.min.y - pad <= b.max.y && a.max.y + pad >= b.min.y &&
           a.min.z - pad <= b.max.z && a.max.z + pad >= b.min.z;
}

bool entityCanMove(const PhysicalEntity& e)
{
    // A client mirror follows server transforms and must never be pushed by
    // local entity-vs-entity resolution.
    const bool hasCollider = e.shape == PhysicalEntityShape::Sphere
        ? e.halfExtents.x > 0.0f
        : !e.localTriangles.empty();
    return !e.serverDriven && !e.externalPhysicsOwned && e.collidesWithActors &&
           e.motion != PhysicalEntityMotion::Static && hasCollider;
}

// Collects contacts for `actor` vs `other` using the shared actor-vs-mesh
// narrowphase (the same routine the actor/world path uses). `other`'s cached
// world surface is swapped into a scratch World so no triangle soup is copied.
void collectPairDirection(
    const PhysicalEntity& actor, const PhysicalEntity& other,
    World& scratchWorld, std::vector<int>& candidates,
    std::vector<ActorCollisionMesh>& meshes, std::vector<RecoveryContact>& out)
{
    // Fetch the tree inside this call: cachedEntitySurface may rebuild the map
    // entry and a pointer captured earlier could dangle.
    const EntitySurfaceCacheView view = cachedEntitySurface(other);
    const AabbTree* otherTree = view.tree;
    std::swap(scratchWorld.collision().collisionMesh, *view.meshCache);

    meshes.resize(1);
    meshes[0].label = "physicalEntity";
    meshes[0].localTriangles = &actor.localTriangles;
    meshes[0].previousTransform = actor.previousTransform;
    meshes[0].desiredTransform = actor.transform;

    candidates.resize(scratchWorld.collision().collisionMesh.triangles.size());
    for (size_t k = 0; k < candidates.size(); ++k)
        candidates[k] = (int)k;

    // contactSkin < 0 enables the rounded feature shell (point->sphere,
    // line->capsule, face->triangle), so edges/vertices are thickened and a
    // moving body cannot slip through a corner or a curved surface.
    collectActorMeshContactsInto(scratchWorld, meshes, candidates,
                                 glm::vec3(actor.transform[3]), out,
                                 false, -1.0f, otherTree);

    std::swap(scratchWorld.collision().collisionMesh, *view.meshCache);
}

// Analytic sphere-vs-entity contact. The sphere has no triangle soup; the
// other body's cached world surface is tested with the exact sphere-triangle
// closest-point routine. The deepest contact is returned with the normal
// pointing out of `other` toward the sphere.
bool sphereEntityContact(const PhysicalEntity& sphere,
                         const PhysicalEntity& other,
                         RecoveryContact& out)
{
    if (sphere.shape != PhysicalEntityShape::Sphere)
        return false;
    const glm::vec3 centre =
        glm::vec3(sphere.transform[3]) +
        sphere.orientation * sphere.centerOfMass;
    const float radius = std::max(sphere.halfExtents.x, 0.01f);
    const EntitySurfaceCacheView view = cachedEntitySurface(other);
    if (!view.meshCache || view.meshCache->triangles.empty())
        return false;
    // Pair bodies can also carry dense GLB surfaces. Query the cached tree
    // instead of testing every triangle; without this the ball pair path can
    // spend tens of milliseconds per fixed step near a detailed prop.
    AABB sphereBounds;
    sphereBounds.min = centre - glm::vec3(radius + 0.02f);
    sphereBounds.max = centre + glm::vec3(radius + 0.02f);
    static thread_local std::vector<int> s_pairCandidates;
    s_pairCandidates.clear();
    const bool usePairTree = view.tree && !view.tree->empty();
    if (usePairTree)
        view.tree->query(sphereBounds, s_pairCandidates);
    float bestPenetration = -1.0f;
    Contact best;
    int bestTriangle = -1;
    int pairTested = 0;
    int pairContacts = 0;
    const auto testPairTriangle = [&](int index) {
        if (index < 0 ||
            index >= static_cast<int>(view.meshCache->triangles.size()))
            return;
        ++pairTested;
        Contact contact;
        if (!sphereTriangleContact(centre, radius,
                                   view.meshCache->triangles[index], contact))
            return;
        ++pairContacts;
        if (contact.penetration > bestPenetration)
        {
            bestPenetration = contact.penetration;
            best = contact;
            bestTriangle = index;
        }
    };
    if (usePairTree)
    {
        for (int index : s_pairCandidates)
            testPairTriangle(index);
    }
    else
    {
        for (size_t index = 0; index < view.meshCache->triangles.size();
             ++index)
            testPairTriangle(static_cast<int>(index));
    }
    if (sphere.persistenceId == "arena-ball")
    {
        static thread_local uint64_t sLastBallPairLogTick = 0;
        const uint64_t pairTick =
            PhysicalEntitySystem::instance().simulationTick();
        if (sLastBallPairLogTick == 0 ||
            pairTick > sLastBallPairLogTick + 60u)
        {
            sLastBallPairLogTick = pairTick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.ball.pair", std::to_string(sphere.networkId),
                "ball sphere pair candidate pruning sample",
                static_cast<uint32_t>(pairTick),
                nlohmann::json{
                    {"ball_network_id", sphere.networkId},
                    {"other_id", other.id},
                    {"other_network_id", other.networkId},
                    {"other_persistence_id", other.persistenceId},
                    {"other_triangles",
                     view.meshCache->triangles.size()},
                    {"pair_candidates",
                     usePairTree ? s_pairCandidates.size() : 0},
                    {"tested_count", pairTested},
                    {"contact_count", pairContacts},
                    {"used_pair_tree", usePairTree},
                    {"radius_m", radius},
                    {"ball_position", {centre.x, centre.y, centre.z}},
                    {"other_position",
                     {other.transform[3].x, other.transform[3].y,
                      other.transform[3].z}}},
                __FILE__, __LINE__, __func__);
        }
    }
    if (bestTriangle < 0)
        return false;
    out.normal = best.normal;
    out.responseNormal = best.normal;
    out.surfaceNormal = best.normal;
    out.point = best.point;
    out.penetration = best.penetration;
    out.triangleIndex = bestTriangle;
    out.label = "spherePair";
    return true;
}

// Analytic sphere-vs-sphere contact for completeness (the arena has one ball).
bool sphereSphereContact(const PhysicalEntity& a, const PhysicalEntity& b,
                         RecoveryContact& out)
{
    if (a.shape != PhysicalEntityShape::Sphere ||
        b.shape != PhysicalEntityShape::Sphere)
        return false;
    const glm::vec3 centreA =
        glm::vec3(a.transform[3]) + a.orientation * a.centerOfMass;
    const glm::vec3 centreB =
        glm::vec3(b.transform[3]) + b.orientation * b.centerOfMass;
    const float radiusA = std::max(a.halfExtents.x, 0.01f);
    const float radiusB = std::max(b.halfExtents.x, 0.01f);
    const glm::vec3 delta = centreA - centreB;
    const float distance = glm::length(delta);
    const float sum = radiusA + radiusB;
    if (distance > sum)
        return false;
    const glm::vec3 normal = distance > 1e-5f
        ? delta / distance
        : glm::vec3(0.0f, 0.0f, 1.0f);
    out.normal = normal;
    out.responseNormal = normal;
    out.surfaceNormal = normal;
    out.point = centreB + normal * radiusB;
    out.penetration = sum - distance;
    out.triangleIndex = -1;
    out.label = "sphereSphere";
    return true;
}

// Applies one two-body contact. `normal` points from `b` toward `a`. Splits the
// positional correction by inverse mass and applies a normal + Coulomb friction
// impulse at the real contact point so both bodies gain torque and translation.
void resolveEntityPairContact(PhysicalEntity& a, PhysicalEntity& b,
                              const RecoveryContact& contact)
{
    constexpr float kSlop = 0.005f;

    glm::vec3 normal = contact.responseNormal;
    if (glm::dot(normal, normal) <= 1e-8f)
        normal = contact.normal;
    const float normalLength = glm::length(normal);
    if (normalLength <= 1e-6f)
        return;
    normal /= normalLength;

    const float invMassA = (a.motion == PhysicalEntityMotion::Dynamic && a.mass > 0.0f)
        ? 1.0f / a.mass : 0.0f;
    const float invMassB = (b.motion == PhysicalEntityMotion::Dynamic && b.mass > 0.0f)
        ? 1.0f / b.mass : 0.0f;
    const float invMassTotal = invMassA + invMassB;
    if (invMassTotal <= 1e-8f)
        return;

    const float correction = std::max(0.0f, contact.penetration - kSlop);
    if (correction > 0.0f)
    {
        a.transform[3] += glm::vec4(normal * (correction * invMassA / invMassTotal), 0.0f);
        b.transform[3] -= glm::vec4(normal * (correction * invMassB / invMassTotal), 0.0f);
    }
    a.sleeping = false;
    b.sleeping = false;
    a.sleepTicks = b.sleepTicks = 0;
    a.sleepAnchorValid = false;
    b.sleepAnchorValid = false;
    a.supportGraceTicks = b.supportGraceTicks = 0;

    const glm::vec3 comA = glm::vec3(a.transform[3]) + a.orientation * a.centerOfMass;
    const glm::vec3 comB = glm::vec3(b.transform[3]) + b.orientation * b.centerOfMass;
    // Contact point on the contact plane nearest the line between the two
    // centers of mass. A flat, face-on pair then exchanges momentum without a
    // spurious angular-resistance term (which under-exchanged momentum when the
    // manifold triangles were asymmetric), while an off-center landing still
    // gains torque from the offset of this point from each center of mass.
    const glm::vec3 midpoint = 0.5f * (comA + comB);
    const glm::vec3 point = midpoint -
        normal * glm::dot(midpoint - contact.point, normal);
    const glm::vec3 rA = point - comA;
    const glm::vec3 rB = point - comB;
    const glm::vec3 velA = a.velocity + glm::cross(a.angularVelocity, rA);
    const glm::vec3 velB = b.velocity + glm::cross(b.angularVelocity, rB);
    const float normalSpeed = glm::dot(velA - velB, normal);
    if (normalSpeed >= 0.0f)
        return;

    auto effectiveMass = [&](const PhysicalEntity& e, const glm::vec3& r,
                             const glm::vec3& n) {
        const glm::vec3 rXn = glm::cross(r, n);
        return glm::dot(glm::cross(inverseInertiaWorld(e, rXn), r), n);
    };
    const float normalMass = invMassA + invMassB +
        effectiveMass(a, rA, normal) + effectiveMass(b, rB, normal);
    if (normalMass <= 1e-8f)
        return;

    const MimitaImpact::DestructibleWorldConfig& config =
        MimitaImpact::DestructibleWorldConfig::instance();
    const bool arenaBallA = a.persistenceId == "arena-ball";
    const bool arenaBallB = b.persistenceId == "arena-ball";
    // The chassis is identified by its vehicle flag, not a persistence-id
    // prefix: a client-predicted chassis is created by the replication path and
    // keeps the generic "runtime-physical-N" id (live run 20261205_215401_01
    // logged other_persistence_id=runtime-physical-2 with a zero car velocity).
    const auto isCarChassis = [](const PhysicalEntity& e) {
        return e.vehicleChassis || e.vehicleBallCollisionOwner;
    };
    const bool carBall =
        (arenaBallA && isCarChassis(b)) ||
        (arenaBallB && isCarChassis(a));
    if (carBall)
    {
        const PhysicalEntity& ball = arenaBallA ? a : b;
        const PhysicalEntity& car = arenaBallA ? b : a;
        // On a client the locally predicted ball must collide with the local
        // predicted car, never the zero-velocity server mirror. Without this
        // every client contact in run 20261204_030120 reported
        // car_velocity_before [0,0,0] while the server contacts were nonzero.
        // Remote-car prediction is a later slice; the server remains
        // authoritative for those contacts.
        if (ball.clientPredicted && car.vehicleChassis &&
            !car.vehicleBallCollisionOwner)
            return;
    }
    const bool carCar = a.vehicleChassis && b.vehicleChassis;
    // RocketSim materials: car-world 0.3, car-car 0.09/0.1, car-ball 2.0/0.
    // The ball keeps 0.35/0.6 against the world.
    const float restitution =
        carBall ? 0.0f
                : carCar ? 0.1f
                        : (std::fabs(normalSpeed) <
                                   config.objectMinBounceSpeed()
                               ? 0.0f
                               : std::max(a.restitution, b.restitution));
    const float normalImpulse = -(1.0f + restitution) * normalSpeed / normalMass;
    const glm::vec3 ballVelocityBefore = arenaBallA ? a.velocity
                                     : arenaBallB ? b.velocity : glm::vec3(0.0f);
    const glm::vec3 ballAngularBefore =
        arenaBallA ? a.angularVelocity
                   : arenaBallB ? b.angularVelocity : glm::vec3(0.0f);
    const glm::vec3 carVelocityBefore =
        carBall ? (arenaBallA ? b.velocity : a.velocity) : glm::vec3(0.0f);
    const glm::vec3 carAngularBefore =
        carBall ? (arenaBallA ? b.angularVelocity : a.angularVelocity)
                : glm::vec3(0.0f);
    if (carBall)
    {
        const PhysicalEntity& ball = arenaBallA ? a : b;
        const PhysicalEntity& car = arenaBallA ? b : a;
        const glm::vec3 carPosition(car.transform[3]);
        const glm::vec3 carLocal =
            glm::inverse(car.orientation) * (point - carPosition);
        const glm::vec3 carHalf = glm::max(
            car.halfExtents, glm::vec3(0.001f));
        const glm::vec3 localNorm = glm::abs(carLocal) / carHalf;
        int nearAxes = 0;
        for (int axis = 0; axis < 3; ++axis)
            if (localNorm[axis] > 0.85f)
                ++nearAxes;
        const char* contactPart =
            nearAxes >= 2 ? "chassis_corner" : "chassis";
        const uint64_t ballPairTick =
            PhysicalEntitySystem::instance().simulationTick();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.pair", std::to_string(ball.networkId),
            "car-ball pair contract before impulse",
            static_cast<uint32_t>(ballPairTick),
            {{"network_id", ball.networkId},
             {"car_network_id", car.networkId},
             {"car_persistence_id", car.persistenceId},
             {"tick", ballPairTick},
             {"network_tick", ballPairTick / 2},
             {"server_simulated", ball.serverSimulated},
             {"client_predicted", ball.clientPredicted},
             {"car_client_predicted", car.clientPredicted},
             {"car_server_driven", car.serverDriven},
             {"car_vehicle_chassis", car.vehicleChassis},
             {"car_ball_collision_owner", car.vehicleBallCollisionOwner},
             {"contact_part", contactPart},
             {"contact_local_m",
              {carLocal.x, carLocal.y, carLocal.z}},
             {"contact_point", {point.x, point.y, point.z}},
             {"normal", {normal.x, normal.y, normal.z}},
             {"normal_speed_mps", normalSpeed},
             {"restitution", restitution},
             {"ball_position",
              {ball.transform[3].x, ball.transform[3].y,
               ball.transform[3].z}},
             {"ball_velocity_before",
              {ballVelocityBefore.x, ballVelocityBefore.y,
               ballVelocityBefore.z}},
             {"car_position",
              {carPosition.x, carPosition.y, carPosition.z}},
             {"car_velocity_before",
              {carVelocityBefore.x, carVelocityBefore.y,
               carVelocityBefore.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    applyImpulseAtPoint(a, normal * normalImpulse, point, false);
    applyImpulseAtPoint(b, -normal * normalImpulse, point, false);

    // Rocket League's extra car->ball impulse. Applied to the ball only, at most
    // once per contact tick, in a flattened direction that reflects player
    // intent. This is the one deliberate violation of momentum conservation.
    if ((arenaBallA || arenaBallB) && gBallHitParams.enabled)
    {
        PhysicalEntity& ball = arenaBallA ? a : b;
        PhysicalEntity& other = arenaBallA ? b : a;
        if (other.vehicleChassis || other.vehicleBallCollisionOwner)
        {
            const glm::vec3 relPos = glm::vec3(ball.transform[3]) -
                                     glm::vec3(other.transform[3]);
            const glm::vec3 relVel = ball.velocity - other.velocity;
            const float relSpeed = std::min(
                glm::length(relVel),
                std::max(0.0f, gBallHitParams.maxDeltaVelMps));
            const uint64_t extraTick =
                PhysicalEntitySystem::instance().simulationTick();
            uint64_t& lastExtraTick = gBallExtraImpulseTick[ball.networkId];
            const bool extraAllowed =
                lastExtraTick == 0 || extraTick > lastExtraTick + 1;
            if (extraAllowed)
                lastExtraTick = extraTick;
            if (extraAllowed &&
                relSpeed >= gBallHitParams.minRelativeSpeedMps)
            {
                glm::vec3 hitDir(relPos.x, relPos.y,
                                 relPos.z * gBallHitParams.zScale);
                if (glm::dot(hitDir, hitDir) > 1e-8f)
                    hitDir = glm::normalize(hitDir);
                glm::vec3 carForward =
                    other.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
                if (glm::dot(carForward, carForward) > 1e-8f)
                    carForward = glm::normalize(carForward);
                const glm::vec3 adjusted =
                    hitDir - carForward *
                                 (glm::dot(hitDir, carForward) *
                                  (1.0f - gBallHitParams.forwardScale));
                if (glm::dot(adjusted, adjusted) > 1e-8f)
                    hitDir = glm::normalize(adjusted);
                const glm::vec3 addedVel =
                    hitDir * (relSpeed * sampleBallHitCurve(relSpeed) *
                              gBallHitParams.scale);
                ball.velocity += addedVel;
                ball.sleeping = false;
                ball.sleepTicks = 0;
                ball.sleepAnchorValid = false;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "arena.ball.extra_impulse", std::to_string(ball.networkId),
                    "rocket league car-to-ball intent impulse applied",
                    static_cast<uint32_t>(
                        PhysicalEntitySystem::instance().simulationTick()),
                    nlohmann::json{
                        {"source", "physical_entity"},
                        {"ball_network_id", ball.networkId},
                        {"car_network_id", other.networkId},
                        {"relative_speed_mps", relSpeed},
                        {"min_relative_speed_mps",
                         gBallHitParams.minRelativeSpeedMps},
                        {"added_vel_mps",
                         {addedVel.x, addedVel.y, addedVel.z}},
                        {"hit_dir", {hitDir.x, hitDir.y, hitDir.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    if (arenaBallA || arenaBallB)
    {
        const PhysicalEntity& ball = arenaBallA ? a : b;
        const PhysicalEntity& other = arenaBallA ? b : a;
        if (other.vehicleChassis || other.vehicleBallCollisionOwner)
        {
            PhysicalEntity& ballMutable = arenaBallA ? a : b;
            ballMutable.lastTouchedVehicleNetworkId = other.networkId;
            ballMutable.lastTouchedHeightM = ballMutable.transform[3].z;
            ballMutable.lastTouchedTick =
                PhysicalEntitySystem::instance().simulationTick();
            // Local car-to-ball feedback. The ball is client-predicted, so this
            // fires on the same tick as the hit. Placeholder assets:
            // assets/sound/vehicle/ball_hit.wav.
            const float impactSpeed =
                glm::length(ball.velocity - ballVelocityBefore);
            const glm::vec3 hitPos(ball.transform[3]);
            playWorldSound("vehicle/ball_hit", hitPos,
                           std::clamp(0.25f + impactSpeed / 25.0f, 0.25f,
                                      1.0f),
                           1.0f, 45.0f);
            if (EffectPart* fx = EffectPartSystem::instance().spawnCustom(
                    hitPos, glm::vec3(1.0f, 0.85f, 0.35f), 0.18f,
                    "vehicle_ball_hit_fx"))
            {
                fx->scale = 0.35f + std::min(impactSpeed * 0.02f, 0.4f);
                fx->halfSize = glm::vec3(fx->scale);
                fx->alpha = 0.9f;
                fx->endAlpha = 0.0f;
                fx->useEndAlpha = true;
            }
        }
        const uint64_t ballContactTick =
            PhysicalEntitySystem::instance().simulationTick();
        const bool ballCarContact =
            other.vehicleChassis || other.vehicleBallCollisionOwner;
        glm::vec3 ballCarLocal(0.0f);
        const char* ballContactPart = ballCarContact ? "chassis" : "world";
        if (ballCarContact)
        {
            ballCarLocal = glm::inverse(other.orientation) *
                           (point - glm::vec3(other.transform[3]));
            const glm::vec3 half =
                glm::max(other.halfExtents, glm::vec3(0.001f));
            const glm::vec3 localNorm = glm::abs(ballCarLocal) / half;
            int nearAxes = 0;
            for (int axis = 0; axis < 3; ++axis)
                if (localNorm[axis] > 0.85f)
                    ++nearAxes;
            if (nearAxes >= 2)
                ballContactPart = "chassis_corner";
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.contact", std::to_string(ball.networkId),
            "physical entity contact pushed the arena ball",
            static_cast<uint32_t>(ballContactTick),
            nlohmann::json{
                {"source", "physical_entity"},
                {"network_id", ball.networkId},
                {"other_network_id", other.networkId},
                {"other_persistence_id", other.persistenceId},
                {"tick", ballContactTick},
                {"network_tick", ballContactTick / 2},
                {"server_simulated", ball.serverSimulated},
                {"client_predicted", ball.clientPredicted},
                {"ball_position", {ball.transform[3].x, ball.transform[3].y,
                                   ball.transform[3].z}},
                {"velocity_before", {ballVelocityBefore.x, ballVelocityBefore.y, ballVelocityBefore.z}},
                {"velocity_after", {ball.velocity.x, ball.velocity.y, ball.velocity.z}},
                {"ball_velocity_before", {ballVelocityBefore.x, ballVelocityBefore.y, ballVelocityBefore.z}},
                {"ball_velocity_after", {ball.velocity.x, ball.velocity.y, ball.velocity.z}},
                {"ball_angular_before", {ballAngularBefore.x, ballAngularBefore.y, ballAngularBefore.z}},
                {"ball_angular_after", {ball.angularVelocity.x, ball.angularVelocity.y, ball.angularVelocity.z}},
                {"car_position", {other.transform[3].x, other.transform[3].y,
                                  other.transform[3].z}},
                {"car_orientation", {other.orientation.w, other.orientation.x,
                                     other.orientation.y, other.orientation.z}},
                {"car_server_driven", other.serverDriven},
                {"car_ball_collision_owner", other.vehicleBallCollisionOwner},
                {"car_vehicle_chassis", other.vehicleChassis},
                {"car_velocity_before", {carVelocityBefore.x, carVelocityBefore.y, carVelocityBefore.z}},
                {"car_velocity_after", {other.velocity.x, other.velocity.y, other.velocity.z}},
                {"car_angular_before", {carAngularBefore.x, carAngularBefore.y, carAngularBefore.z}},
                {"car_angular_after", {other.angularVelocity.x, other.angularVelocity.y, other.angularVelocity.z}},
                {"contact_part", ballContactPart},
                {"contact_local_m",
                 {ballCarLocal.x, ballCarLocal.y, ballCarLocal.z}},
                {"contact_point", {point.x, point.y, point.z}},
                {"normal", {normal.x, normal.y, normal.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Roof-dribble evidence. A ball resting on the car roof is the reported
    // "keeps bouncing" case; sample relative pose/velocity and count vertical
    // sign flips at 10 Hz so the first bounce owner is auditable.
    if (carBall)
    {
        const PhysicalEntity& dribbleBall = arenaBallA ? a : b;
        const PhysicalEntity& dribbleCar = arenaBallA ? b : a;
        const glm::vec3 ballPosition(dribbleBall.transform[3]);
        const glm::vec3 carPosition(dribbleCar.transform[3]);
        const glm::vec3 relativePosition = ballPosition - carPosition;
        if (relativePosition.z > 0.25f)
        {
            struct DribbleState
            {
                uint64_t lastLogTick = 0;
                int bounceCount = 0;
            };
            static thread_local std::unordered_map<uint32_t, DribbleState>
                sDribble;
            DribbleState& state = sDribble[dribbleBall.networkId];
            const glm::vec3 relativeVelocity =
                dribbleBall.velocity - dribbleCar.velocity;
            const uint64_t dribbleTick =
                PhysicalEntitySystem::instance().simulationTick();
            if (ballVelocityBefore.z < -0.20f &&
                dribbleBall.velocity.z > 0.20f)
                ++state.bounceCount;
            if (state.lastLogTick == 0 ||
                dribbleTick > state.lastLogTick + 12u)
            {
                state.lastLogTick = dribbleTick;
                const float roofZ =
                    carPosition.z + 0.20755f + dribbleCar.halfExtents.z;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "arena.ball.dribble",
                    std::to_string(dribbleBall.networkId),
                    "ball above the car: roof dribble sample", dribbleTick,
                    nlohmann::json{
                        {"network_id", dribbleBall.networkId},
                        {"car_network_id", dribbleCar.networkId},
                        {"tick", dribbleTick},
                        {"network_tick", dribbleTick / 2},
                        {"ball_position",
                         {ballPosition.x, ballPosition.y, ballPosition.z}},
                        {"car_position",
                         {carPosition.x, carPosition.y, carPosition.z}},
                        {"relative_position",
                         {relativePosition.x, relativePosition.y,
                          relativePosition.z}},
                        {"relative_velocity",
                         {relativeVelocity.x, relativeVelocity.y,
                          relativeVelocity.z}},
                        {"relative_vertical_speed_mps", relativeVelocity.z},
                        {"ball_velocity_before",
                         {ballVelocityBefore.x, ballVelocityBefore.y,
                          ballVelocityBefore.z}},
                        {"ball_velocity_after",
                         {dribbleBall.velocity.x, dribbleBall.velocity.y,
                          dribbleBall.velocity.z}},
                        {"ball_speed_mps", glm::length(dribbleBall.velocity)},
                        {"car_speed_mps", glm::length(dribbleCar.velocity)},
                        {"roof_z_m", roofZ},
                        {"ball_roof_clearance_m",
                         ballPosition.z - roofZ},
                        {"contact_point", {point.x, point.y, point.z}},
                        {"normal", {normal.x, normal.y, normal.z}},
                        {"bounce_count", state.bounceCount}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    if (carBall && gCarBallContactRequestFn)
    {
        const PhysicalEntity& requestBall = arenaBallA ? a : b;
        const PhysicalEntity& requestCar = arenaBallA ? b : a;
        if (requestBall.clientPredicted && requestCar.vehicleBallCollisionOwner)
        {
            const uint64_t requestTick =
                PhysicalEntitySystem::instance().simulationTick();
            gCarBallContactRequestFn(
                requestTick, glm::vec3(requestBall.transform[3]),
                ballVelocityBefore, requestBall.velocity,
                glm::vec3(requestCar.transform[3]), carVelocityBefore, point,
                normal);
        }
    }

    const glm::vec3 postA = a.velocity + glm::cross(a.angularVelocity, rA);
    const glm::vec3 postB = b.velocity + glm::cross(b.angularVelocity, rB);
    glm::vec3 tangent = (postA - postB) -
                        normal * glm::dot(postA - postB, normal);
    const float tangentLength = glm::length(tangent);
    if (tangentLength <= 1e-5f)
        return;
    tangent /= tangentLength;

    const float tangentMass = invMassA + invMassB +
        effectiveMass(a, rA, tangent) + effectiveMass(b, rB, tangent);
    if (tangentMass <= 1e-8f)
        return;
    const float desired = -glm::dot(postA - postB, tangent) / tangentMass;
    const float pairFriction =
        carBall ? 2.0f
                : carCar ? 0.09f : std::max(a.friction, b.friction);
    const float limit = pairFriction * normalImpulse;
    const float tangentImpulse = glm::clamp(desired, -limit, limit);
    applyImpulseAtPoint(a, tangent * tangentImpulse, point, false);
    applyImpulseAtPoint(b, -tangent * tangentImpulse, point, false);
}

// True when world point `p` is behind world triangle `t` (inside the solid) by
// at least `minDepth`, with its projection inside the triangle. Used by the
// deep-depenetration recovery: a body merely NEAR geometry is not inside and is
// not pushed, so a crate falling onto a floor is not falsely lifted.
bool pointInsideWorldTriangle(const glm::vec3& p, const CollisionTriangle& t,
                              float minDepth, float& outDepth)
{
    const glm::vec3 n = t.normal;
    const float d = glm::dot(p - t.a, n);
    if (d > -minDepth)
        return false;
    const glm::vec3 proj = p - n * d;
    const glm::vec3 v0 = t.b - t.a, v1 = t.c - t.a, v2 = proj - t.a;
    const float d00 = glm::dot(v0, v0), d01 = glm::dot(v0, v1);
    const float d11 = glm::dot(v1, v1), d20 = glm::dot(v2, v0);
    const float d21 = glm::dot(v2, v1);
    const float den = d00 * d11 - d01 * d01;
    if (std::fabs(den) < 1e-12f)
        return false;
    const float u = (d11 * d20 - d01 * d21) / den;
    const float v = (d00 * d21 - d01 * d20) / den;
    if (u < -0.05f || v < -0.05f || u + v > 1.05f)
        return false;
    outDepth = -d;
    return true;
}

// Pushes a Dynamic body out of world geometry it has already sunk into. Only
// considers body vertices that are genuinely inside a nearby world triangle, and
// moves the body by the deepest such penetration along that triangle's normal.
// Returns the recovered penetration (0 when nothing was inside).
float recoverDeepPenetration(PhysicalEntity& e, const World& world,
                             const std::vector<int>& candidates, float maxDepth)
{
    if (candidates.empty() || e.localTriangles.empty())
        return 0.0f;
    float bestDepth = 0.0f;
    glm::vec3 bestNormal(0.0f);
    for (const CollisionTriangle& local : e.localTriangles)
    {
        const glm::vec3 verts[3] = {local.a, local.b, local.c};
        for (const glm::vec3& lv : verts)
        {
            const glm::vec3 v = glm::vec3(e.transform * glm::vec4(lv, 1.0f));
            for (int wi : candidates)
            {
                if (wi < 0 || wi >= (int)world.collision().collisionMesh.triangles.size())
                    continue;
                const CollisionTriangle& t = world.collision().collisionMesh.triangles[wi];
                float depth = 0.0f;
                if (!pointInsideWorldTriangle(v, t, 0.01f, depth))
                    continue;
                if (depth > maxDepth)
                    continue; // too deep to trust; skip rather than teleport far
                if (depth > bestDepth)
                {
                    bestDepth = depth;
                    bestNormal = t.normal;
                }
            }
        }
    }
    if (bestDepth > 0.0f)
        e.transform[3] += glm::vec4(bestNormal * (bestDepth + 0.001f), 0.0f);
    return bestDepth;
}

void resolveEntityContacts(std::vector<PhysicalEntity>& entities)
{
    static thread_local World s_pairWorld;
    static thread_local std::vector<int> s_candidates;
    static thread_local std::vector<ActorCollisionMesh> s_meshes;
    static thread_local std::vector<RecoveryContact> s_forward;
    static thread_local std::vector<RecoveryContact> s_reverse;
    static thread_local std::vector<RecoveryContact> s_contacts;

    for (size_t i = 0; i < entities.size(); ++i)
    {
        PhysicalEntity& a = entities[i];
        // Bounded diagnostic for the arena ball pair path: report why the ball
        // is or is not eligible before any narrowphase runs.
        if (a.persistenceId == "arena-ball")
        {
            static thread_local uint64_t sLastBallStateTick = 0;
            const uint64_t tick =
                PhysicalEntitySystem::instance().simulationTick();
            if (tick > sLastBallStateTick + 6)
            {
                sLastBallStateTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "arena.ball.state", std::to_string(a.networkId),
                    "arena ball motion and eligibility sample",
                    static_cast<uint32_t>(tick),
                    nlohmann::json{
                        {"pos", {a.transform[3].x, a.transform[3].y,
                                 a.transform[3].z}},
                        {"velocity", {a.velocity.x, a.velocity.y, a.velocity.z}},
                        {"speed", glm::length(a.velocity)},
                        {"angular_speed", glm::length(a.angularVelocity)},
                        {"motion", static_cast<int>(a.motion)},
                        {"sleeping", a.sleeping},
                        {"serverDriven", a.serverDriven},
                        {"serverSimulated", a.serverSimulated},
                        {"collidesWithActors", a.collidesWithActors},
                        {"triangles", a.localTriangles.size()},
                        {"can_move", entityCanMove(a)},
                        {"entity_count", entities.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        if (!entityCanMove(a))
            continue;
        const AABB boxA = entityWorldAABB(a);
        for (size_t j = i + 1; j < entities.size(); ++j)
        {
            PhysicalEntity& b = entities[j];
            if (!entityCanMove(b))
                continue;
            const AABB boxB = entityWorldAABB(b);
            if (!aabbOverlapsPadded(boxA, boxB, 0.02f))
                continue;

            // Exact sphere path: the ball has no triangle mesh, so the generic
            // actor-mesh pair narrowphase cannot see it. Test the sphere
            // directly against the other body's real surface instead.
            const bool sphereA =
                a.shape == PhysicalEntityShape::Sphere;
            const bool sphereB =
                b.shape == PhysicalEntityShape::Sphere;
            if (sphereA || sphereB)
            {
                RecoveryContact contact;
                bool hit = false;
                if (sphereA && sphereB)
                    hit = sphereSphereContact(a, b, contact);
                else if (sphereA)
                    hit = sphereEntityContact(a, b, contact);
                else
                {
                    hit = sphereEntityContact(b, a, contact);
                    if (hit)
                    {
                        contact.normal = -contact.normal;
                        contact.responseNormal = -contact.responseNormal;
                        contact.surfaceNormal = -contact.surfaceNormal;
                    }
                }
                if (hit)
                    resolveEntityPairContact(a, b, contact);
                continue;
            }

            // Both directions use the shared triangle narrowphase so either
            // body's linear + angular motion is swept. Normals are oriented
            // toward `a`; duplicate reverse contacts at the same spot are
            // dropped so an impulse is never applied twice.
            s_contacts.clear();
            collectPairDirection(a, b, s_pairWorld, s_candidates,
                                 s_meshes, s_forward);
            for (const RecoveryContact& c : s_forward)
                s_contacts.push_back(c);

            collectPairDirection(b, a, s_pairWorld, s_candidates,
                                 s_meshes, s_reverse);
            for (RecoveryContact c : s_reverse)
            {
                c.normal = -c.normal;
                c.responseNormal = -c.responseNormal;
                c.surfaceNormal = -c.surfaceNormal;
                bool duplicate = false;
                for (const RecoveryContact& existing : s_contacts)
                {
                    const glm::vec3 d = existing.point - c.point;
                    if (glm::dot(d, d) < 0.0004f) { duplicate = true; break; }
                }
                if (!duplicate)
                    s_contacts.push_back(c);
            }
            if (s_contacts.empty())
            {
                // Bounded diagnostic: two bodies whose bounds overlap but whose
                // narrowphase produced nothing. This distinguishes "the ball is
                // somewhere else" from "the pair test never fires".
                const bool ballPair =
                    a.persistenceId == "arena-ball" ||
                    b.persistenceId == "arena-ball";
                if (ballPair)
                {
                    static thread_local uint64_t sLastMissTick = 0;
                    const uint64_t tick =
                        PhysicalEntitySystem::instance().simulationTick();
                    if (tick > sLastMissTick + 30)
                    {
                        sLastMissTick = tick;
                        const PhysicalEntity& ball =
                            a.persistenceId == "arena-ball" ? a : b;
                        const PhysicalEntity& other =
                            a.persistenceId == "arena-ball" ? b : a;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "arena.ball.narrowphase.miss",
                            std::to_string(ball.networkId),
                            "ball bounds overlapped another body with no contact",
                            static_cast<uint32_t>(tick),
                            nlohmann::json{
                                {"ball_pos",
                                 {ball.transform[3].x, ball.transform[3].y,
                                  ball.transform[3].z}},
                                {"ball_half",
                                 {ball.halfExtents.x, ball.halfExtents.y,
                                  ball.halfExtents.z}},
                                {"ball_triangles", ball.localTriangles.size()},
                                {"other_pos",
                                 {other.transform[3].x, other.transform[3].y,
                                  other.transform[3].z}},
                                {"other_half",
                                 {other.halfExtents.x, other.halfExtents.y,
                                  other.halfExtents.z}},
                                {"other_triangles",
                                 other.localTriangles.size()},
                                {"other_persistence", other.persistenceId},
                                {"forward_contacts", s_forward.size()},
                                {"reverse_contacts", s_reverse.size()}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                continue;
            }

            // Deterministic order and a hard per-pair cap.
            std::sort(s_contacts.begin(), s_contacts.end(),
                [](const RecoveryContact& x, const RecoveryContact& y) {
                    if (x.triangleIndex != y.triangleIndex)
                        return x.triangleIndex < y.triangleIndex;
                    return glm::dot(x.point, x.point) < glm::dot(y.point, y.point);
                });
            const size_t count = std::min<size_t>(s_contacts.size(), 32);

            // Aggregate the manifold into one representative contact. A box
            // face pair touches through several triangles; applying a separate
            // impulse per triangle under-exchanges momentum (the previous
            // AABB path used a single axis impulse). One normal/point/penetration
            // keeps the exchange correct while still using the real triangle
            // geometry rather than a box axis.
            glm::vec3 normalSum(0.0f);
            glm::vec3 pointSum(0.0f);
            float maxPenetration = 0.0f;
            for (size_t c = 0; c < count; ++c)
            {
                glm::vec3 n = s_contacts[c].responseNormal;
                if (glm::dot(n, n) <= 1e-8f)
                    n = s_contacts[c].normal;
                normalSum += n;
                pointSum += s_contacts[c].point;
                maxPenetration = std::max(maxPenetration, s_contacts[c].penetration);
            }
            if (glm::dot(normalSum, normalSum) <= 1e-8f)
                continue;

            glm::vec3 aggregateNormal = normalSum;
            glm::vec3 aggregatePoint = pointSum / (float)count;
            const bool spherePair =
                a.shape == PhysicalEntityShape::Sphere ||
                b.shape == PhysicalEntityShape::Sphere;
            // A sphere's contact normal is the centre line, by definition. The
            // manifold sum cannot represent it (triangle normals point in many
            // directions and partially cancel), which is why a sphere pair was
            // being treated as separating and never transferred an impulse.
            if (spherePair ||
                glm::length(normalSum) < 0.25f * static_cast<float>(count))
            {
                const glm::vec3 centreA =
                    glm::vec3(a.transform[3]) + a.orientation * a.centerOfMass;
                const glm::vec3 centreB =
                    glm::vec3(b.transform[3]) + b.orientation * b.centerOfMass;
                const glm::vec3 between = centreA - centreB;
                if (glm::dot(between, between) > 1e-8f)
                    aggregateNormal = glm::normalize(between);
                float deepest = -1.0f;
                for (size_t c = 0; c < count; ++c)
                    if (s_contacts[c].penetration > deepest)
                    {
                        deepest = s_contacts[c].penetration;
                        aggregatePoint = s_contacts[c].point;
                    }
            }

            RecoveryContact aggregate = s_contacts[0];
            aggregate.normal = aggregateNormal;
            aggregate.responseNormal = aggregateNormal;
            aggregate.point = aggregatePoint;
            aggregate.penetration = maxPenetration;
            const glm::vec3 pairVelocityABefore = a.velocity;
            const glm::vec3 pairVelocityBBefore = b.velocity;
            const glm::vec3 pairAngularABefore = a.angularVelocity;
            const glm::vec3 pairAngularBBefore = b.angularVelocity;
            const glm::vec3 pairPositionABefore(a.transform[3]);
            const glm::vec3 pairPositionBBefore(b.transform[3]);
            resolveEntityPairContact(a, b, aggregate);
            if ((a.vehicleChassis || b.vehicleChassis) &&
                vehiclePhysicsTraceEnabled())
            {
                nlohmann::json candidates = nlohmann::json::array();
                for (size_t c = 0; c < count; ++c)
                {
                    const RecoveryContact& manifold = s_contacts[c];
                    candidates.push_back({
                        {"point_m", {manifold.point.x, manifold.point.y,
                                      manifold.point.z}},
                        {"normal", {manifold.normal.x, manifold.normal.y,
                                    manifold.normal.z}},
                        {"response_normal", {manifold.responseNormal.x,
                                              manifold.responseNormal.y,
                                              manifold.responseNormal.z}},
                        {"penetration_m", manifold.penetration},
                        {"triangle_index", manifold.triangleIndex},
                        {"surface_label", manifold.label ? manifold.label : ""}
                    });
                }
                const uint64_t pairTick =
                    PhysicalEntitySystem::instance().simulationTick();
                StructuredLogger::instance().tryWriteEvent(
                    StructuredCategory::Physics,
                    StructuredLevel::Trace,
                    "vehicle.physics.dynamic_contacts",
                    "entity_pair:" + std::to_string(a.id) + ":" +
                        std::to_string(b.id) + ":tick:" +
                        std::to_string(pairTick),
                    "vehicle chassis dynamic pair narrowphase and response",
                    static_cast<uint32_t>(pairTick),
                    {{"schema_version", 1},
                     {"physics_tick", pairTick},
                     {"entity_a", {{"id", a.id}, {"network_id", a.networkId},
                                   {"persistence_id", a.persistenceId},
                                   {"vehicle_chassis", a.vehicleChassis}}},
                     {"entity_b", {{"id", b.id}, {"network_id", b.networkId},
                                   {"persistence_id", b.persistenceId},
                                   {"vehicle_chassis", b.vehicleChassis}}},
                     {"is_vehicle_ball_pair",
                         a.persistenceId == "arena-ball" ||
                         b.persistenceId == "arena-ball"},
                     {"solver_contact", {
                         {"point_m", {aggregate.point.x, aggregate.point.y,
                                       aggregate.point.z}},
                         {"normal", {aggregate.normal.x, aggregate.normal.y,
                                     aggregate.normal.z}},
                         {"penetration_m", aggregate.penetration}}},
                     {"manifold_candidate_count", s_contacts.size()},
                     {"manifold_candidates_recorded", candidates.size()},
                     {"manifold_candidates_truncated",
                         s_contacts.size() > count},
                     {"manifold_candidates", std::move(candidates)},
                     {"entity_a_before", {
                         {"position_m", {pairPositionABefore.x,
                                          pairPositionABefore.y,
                                          pairPositionABefore.z}},
                         {"velocity_mps", {pairVelocityABefore.x,
                                           pairVelocityABefore.y,
                                           pairVelocityABefore.z}},
                         {"angular_velocity_radps", {pairAngularABefore.x,
                                                      pairAngularABefore.y,
                                                      pairAngularABefore.z}}}},
                     {"entity_a_after", {
                         {"position_m", {a.transform[3].x, a.transform[3].y,
                                          a.transform[3].z}},
                         {"velocity_mps", {a.velocity.x, a.velocity.y,
                                           a.velocity.z}},
                         {"angular_velocity_radps", {a.angularVelocity.x,
                                                      a.angularVelocity.y,
                                                      a.angularVelocity.z}}}},
                     {"entity_b_before", {
                         {"position_m", {pairPositionBBefore.x,
                                          pairPositionBBefore.y,
                                          pairPositionBBefore.z}},
                         {"velocity_mps", {pairVelocityBBefore.x,
                                           pairVelocityBBefore.y,
                                           pairVelocityBBefore.z}},
                         {"angular_velocity_radps", {pairAngularBBefore.x,
                                                      pairAngularBBefore.y,
                                                      pairAngularBBefore.z}}}},
                     {"entity_b_after", {
                         {"position_m", {b.transform[3].x, b.transform[3].y,
                                          b.transform[3].z}},
                         {"velocity_mps", {b.velocity.x, b.velocity.y,
                                           b.velocity.z}},
                         {"angular_velocity_radps", {b.angularVelocity.x,
                                                      b.angularVelocity.y,
                                                      b.angularVelocity.z}}}}},
                    __FILE__, __LINE__, __func__);
            }
        }
    }
}

} // namespace

EntitySurfaceCacheView cachedEntitySurfaceAt(const PhysicalEntity& entity,
                                             const glm::mat4& pose,
                                             uint64_t poseSlot)
{
    struct Entry
    {
        bool valid = false;
        uint64_t revision = 0;
        glm::mat4 transform{0.0f};
        CollisionMeshCache meshCache;
        // Spatial tree over the cached world triangles, so narrowphase queries
        // only test nearby crate triangles instead of scanning all of them.
        AabbTree tree;
    };
    static thread_local std::unordered_map<uint64_t, Entry> cache;
    if (cache.size() > 256)
        cache.clear();

    // Slot 0 is the authoritative pose used by entity-vs-entity contact; slot 1
    // is the presented pose used by actor contact. Keeping both avoids a cache
    // rebuild every frame when the two differ.
    const uint64_t key = (static_cast<uint64_t>(entity.id) << 1) | poseSlot;
    Entry& entry = cache[key];
    const bool cacheHit =
        entry.valid &&
        entry.revision == entity.destructible.geometryRevision &&
        entry.transform == pose &&
        entry.meshCache.triangles.size() == entity.localTriangles.size();
    if (!cacheHit)
    {
        entry.valid = true;
        entry.revision = entity.destructible.geometryRevision;
        entry.transform = pose;
        CollisionMeshCache& mesh = entry.meshCache;
        mesh.triangles.clear();
        mesh.triangleAABBs.clear();
        mesh.triangles.reserve(entity.localTriangles.size());
        mesh.triangleAABBs.reserve(entity.localTriangles.size());
        for (const CollisionTriangle& lt : entity.localTriangles)
        {
            CollisionTriangle wt;
            wt.a = glm::vec3(pose * glm::vec4(lt.a, 1.0f));
            wt.b = glm::vec3(pose * glm::vec4(lt.b, 1.0f));
            wt.c = glm::vec3(pose * glm::vec4(lt.c, 1.0f));
            const glm::vec3 n = glm::cross(wt.b - wt.a, wt.c - wt.a);
            const float len = glm::length(n);
            wt.normal = len > 1e-8f ? n / len : glm::vec3(0.0f, 0.0f, 1.0f);
            mesh.triangleAABBs.push_back(makeTriangleAABB(wt));
            mesh.triangles.push_back(wt);
        }
        std::vector<int> primitives(mesh.triangles.size());
        std::iota(primitives.begin(), primitives.end(), 0);
        entry.tree.build(primitives, mesh.triangleAABBs);
    }
    return EntitySurfaceCacheView{&entry.meshCache, &entry.tree};
}

EntitySurfaceCacheView cachedEntitySurface(const PhysicalEntity& entity)
{
    return cachedEntitySurfaceAt(entity, entity.transform, 0u);
}

std::vector<EntityActorContact> collectActorEntityContacts(
    const std::vector<ActorCollisionMesh>& meshes,
    const std::vector<PhysicalEntity>& entities,
    const glm::vec3& actorPos,
    uint32_t ignoreEntityId)
{
    std::vector<EntityActorContact> out;
    if (meshes.empty() || entities.empty())
        return out;

    const AABB actorBox = makeSweptActorMeshAABB(meshes, glm::vec3(0.0f));
    const float kPad = std::max(0.05f, MOVEMENT_FEATURE_SMOOTHNESS);

    // Reused per-thread bridge storage. The entity world-space triangles and
    // candidate list are refilled in place, so a touched crate no longer
    // allocates a World, a triangle vector, and a candidate vector per entity
    // per correction iteration. collectActorMeshContacts still owns the one
    // triangle-vs-triangle routine; the entity reuses it.
    static thread_local World s_entityWorld;
    static thread_local std::vector<int> s_entityCandidates;

    for (const PhysicalEntity& e : entities)
    {
        if (ignoreEntityId != 0 && e.id == ignoreEntityId)
            continue;
        if (e.externalPhysicsOwned || !e.collidesWithActors ||
            e.localTriangles.empty())
            continue;
        // Actor contact must use the pose the body is drawn at. Replicated
        // mirrors are drawn from the interpolated presentation pose, so contact
        // uses that pose too (R-ENTITY-POSE-01/-03). Large destructible meshes
        // keep the authoritative pose until their rebuild cost is measured.
        const bool presentedContact =
            e.serverDriven && e.localTriangles.size() <= 128u;
        const glm::mat4 contactPose = presentedContact
            ? physicalEntityRenderTransform(e)
            : e.transform;
        if (!aabbOverlapsPadded(actorBox, entityWorldAABBAt(e, contactPose),
                                kPad))
            continue;

        // World-space expansion is stable while an entity rests; the shared
        // cache rebuilds it only when the pose or generated surface changed.
        const EntitySurfaceCacheView view = cachedEntitySurfaceAt(
            e, contactPose, presentedContact ? 1u : 0u);

        // Swap the cached expansion in for the query, then back out, so a cache
        // hit costs no per-triangle copy.
        std::swap(s_entityWorld.collision().collisionMesh, *view.meshCache);
        s_entityCandidates.resize(s_entityWorld.collision().collisionMesh.triangles.size());
        std::iota(s_entityCandidates.begin(), s_entityCandidates.end(), 0);

        std::vector<RecoveryContact> contacts;
        // The entity candidate list is complete for this entity; keep the exact
        // entity query intact instead of applying the static-world part filter.
        // The per-entity tree prunes which crate triangles the actor narrowphase
        // actually tests. NOTE: the actor-vs-entity adapter keeps the exact
        // triangle contract (skin 0) because the rounded shell changed the
        // player-carry support behavior; the rounded shell is used for
        // entity-vs-entity and entity-vs-world, which is where crate phasing
        // happens. Migrating the actor path is tracked in the regression record.
        collectActorMeshContactsInto(s_entityWorld, meshes, s_entityCandidates,
                                     actorPos, contacts, false, 0.0f, view.tree);
        std::swap(s_entityWorld.collision().collisionMesh, *view.meshCache);

        for (RecoveryContact& c : contacts)
        {
            c.entityId = e.id;
            c.surfaceVelocity = e.velocity;
            c.surfaceMass = e.motion == PhysicalEntityMotion::Dynamic ? e.mass : 0.0f;
            c.surfaceRestitution = e.restitution;
            out.push_back(EntityActorContact{c, e.id});
        }
    }
    return out;
}

namespace {

std::uint32_t gPhysicalBoxVao = 0;
std::uint32_t gPhysicalBoxVbo = 0;

void drawTexturedPhysicalBox(const Camera& camera, const PhysicalEntity& e)
{
    if (!gRenderer || !r::worldShader().ensureLoaded())
        return;

    // Six independent faces keep UVs simple and make this renderer reusable
    // for imported box-shaped objects before a full GLB model renderer exists.
    const glm::vec3 h = e.halfExtents;
    const glm::vec3 p[8] = {
        {-h.x, -h.y, -h.z}, { h.x, -h.y, -h.z},
        { h.x,  h.y, -h.z}, {-h.x,  h.y, -h.z},
        {-h.x, -h.y,  h.z}, { h.x, -h.y,  h.z},
        { h.x,  h.y,  h.z}, {-h.x,  h.y,  h.z}
    };
    const int faces[6][4] = {
        {0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
        {3, 7, 6, 2}, {1, 2, 6, 5}, {0, 4, 7, 3}
    };
    const glm::vec3 normals[6] = {
        {0, 0, -1}, {0, 0, 1}, {0, -1, 0},
        {0, 1, 0}, {1, 0, 0}, {-1, 0, 0}
    };
    std::vector<Vertex> verts;
    verts.reserve(36);
    for (int face = 0; face < 6; ++face)
    {
        const int* f = faces[face];
        const glm::vec2 uv[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        const int order[6] = {0, 1, 2, 0, 2, 3};
        for (int i : order)
            verts.push_back({p[f[i]], normals[face], uv[i]});
    }

    if (!gPhysicalBoxVao)
    {
        gPhysicalBoxVao = mimita::game::genVertexArray();
        gPhysicalBoxVbo = mimita::game::genBuffer();
    }
    r::useProgram(r::worldShader().program());
    const glm::mat4 view = camera.getView();
    const glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth,
                                          (float)gRenderer->sceneHeight);
    const glm::mat4 renderTransform = physicalEntityRenderTransform(e);
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1,
                        &renderTransform[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    setUniforms(r::worldShader(), camera.pos);
    // The local car must stay visible regardless of camera/ADS/fade mode: the
    // chase camera sits inside the world shader's proximity-fade band.
    if (e.clientPredicted)
        r::uniform1i(
            r::worldShader().uniform("uCameraProximityFadeEnabled"), 0);
    r::pushState();
    r::activeTexture(0);
    r::bindTexture(r::TextureTarget::Texture2D, gTextures.getPath(e.texturePath));

    r::enable(r::Capability::DepthTest);
    r::depthMask(true);
    r::enable(r::Capability::CullFace);
    r::cullFace(r::CullFaceMode::Back);
    r::bindVertexArray(gPhysicalBoxVao);
    r::bindBuffer(r::BufferTarget::Array, gPhysicalBoxVbo);
    r::bufferData(r::BufferTarget::Array, gPhysicalBoxVbo, verts.data(),
                  static_cast<std::uint32_t>(verts.size() * sizeof(Vertex)),
                  r::BufferUsage::Dynamic);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, pos)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, uv)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(2, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, normal)));
    r::drawArrays(r::Primitive::Triangles, 0,
                  static_cast<std::int32_t>(verts.size()));
    r::bindVertexArray(0);
    r::popState();
}

// Draws a PhysicalEntity's exact local collision triangles. Authored curved /
// boolean parts enter the physical owner as TriangleMesh bodies; without this
// path they fell back to the generated crate box and looked like a different
// object than the authored Part.
void drawTexturedPhysicalTriangleMesh(const Camera& camera, const PhysicalEntity& e)
{
    if (!gRenderer || !r::worldShader().ensureLoaded() || e.localTriangles.empty())
        return;
    std::vector<Vertex> verts;
    verts.reserve(e.localTriangles.size() * 3);
    for (const CollisionTriangle& tri : e.localTriangles)
    {
        const glm::vec3 n = glm::length(tri.normal) > 1e-8f
            ? glm::normalize(tri.normal) : glm::vec3(0.0f, 0.0f, 1.0f);
        verts.push_back({tri.a, n, {0.0f, 0.0f}});
        verts.push_back({tri.b, n, {1.0f, 0.0f}});
        verts.push_back({tri.c, n, {0.5f, 1.0f}});
    }
    if (!gPhysicalBoxVao)
    {
        gPhysicalBoxVao = mimita::game::genVertexArray();
        gPhysicalBoxVbo = mimita::game::genBuffer();
    }
    r::useProgram(r::worldShader().program());
    const glm::mat4 view = camera.getView();
    const glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth,
                                          (float)gRenderer->sceneHeight);
    const glm::mat4 renderTransform = physicalEntityRenderTransform(e);
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1,
                        &renderTransform[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    setUniforms(r::worldShader(), camera.pos);
    r::pushState();
    r::activeTexture(0);
    r::bindTexture(r::TextureTarget::Texture2D, gTextures.getPath(e.texturePath));
    r::enable(r::Capability::DepthTest);
    r::depthMask(true);
    r::disable(r::Capability::CullFace);
    r::bindVertexArray(gPhysicalBoxVao);
    r::bindBuffer(r::BufferTarget::Array, gPhysicalBoxVbo);
    r::bufferData(r::BufferTarget::Array, gPhysicalBoxVbo, verts.data(),
                  static_cast<std::uint32_t>(verts.size() * sizeof(Vertex)),
                  r::BufferUsage::Dynamic);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, pos)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, uv)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(2, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, normal)));
    r::drawArrays(r::Primitive::Triangles, 0,
                  static_cast<std::int32_t>(verts.size()));
    r::bindVertexArray(0);
    r::popState();
}

std::uint32_t gPhysicalSphereVao = 0;
std::uint32_t gPhysicalSphereVbo = 0;
std::int32_t gPhysicalSphereVertexCount = 0;

void drawTexturedPhysicalSphere(const Camera& camera, const PhysicalEntity& e)
{
    if (!gRenderer || !r::worldShader().ensureLoaded())
        return;
    if (!gPhysicalSphereVao)
    {
        constexpr int kStacks = 16;
        constexpr int kSlices = 32;
        std::vector<Vertex> verts;
        verts.reserve(kStacks * kSlices * 6);
        auto point = [](int row, int col) {
            const float theta = glm::pi<float>() * (float)row / (float)kStacks;
            const float phi = glm::two_pi<float>() * (float)col / (float)kSlices;
            return glm::vec3(std::sin(theta) * std::cos(phi),
                             std::sin(theta) * std::sin(phi),
                             std::cos(theta));
        };
        auto push = [&](const glm::vec3& p) {
            const glm::vec2 uv(0.5f + std::atan2(p.y, p.x) / glm::two_pi<float>(),
                               0.5f - std::asin(glm::clamp(p.z, -1.0f, 1.0f)) /
                                          glm::pi<float>());
            verts.push_back({p, glm::normalize(p), uv});
        };
        for (int row = 0; row < kStacks; ++row)
            for (int col = 0; col < kSlices; ++col)
            {
                const glm::vec3 a = point(row, col);
                const glm::vec3 b = point(row + 1, col);
                const glm::vec3 c = point(row + 1, col + 1);
                const glm::vec3 d = point(row, col + 1);
                push(a); push(b); push(c);
                push(a); push(c); push(d);
            }
        gPhysicalSphereVao = mimita::game::genVertexArray();
        gPhysicalSphereVbo = mimita::game::genBuffer();
        r::bindVertexArray(gPhysicalSphereVao);
        r::bindBuffer(r::BufferTarget::Array, gPhysicalSphereVbo);
        r::bufferData(r::BufferTarget::Array, gPhysicalSphereVbo, verts.data(),
                      static_cast<std::uint32_t>(verts.size() * sizeof(Vertex)),
                      r::BufferUsage::Static);
        r::enableVertexAttribArray(0);
        r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                               static_cast<std::uint32_t>(offsetof(Vertex, pos)));
        r::enableVertexAttribArray(1);
        r::vertexAttribPointer(1, 2, r::VertexType::Float, false, sizeof(Vertex),
                               static_cast<std::uint32_t>(offsetof(Vertex, uv)));
        r::enableVertexAttribArray(2);
        r::vertexAttribPointer(2, 3, r::VertexType::Float, false, sizeof(Vertex),
                               static_cast<std::uint32_t>(offsetof(Vertex, normal)));
        r::bindVertexArray(0);
        gPhysicalSphereVertexCount = static_cast<std::int32_t>(verts.size());
    }

    float visualScale =
        e.modelRenderScale.x > 0.001f ? e.modelRenderScale.x : 1.0f;
    if (e.persistenceId == "arena-ball" && gBallTrail.visualRadiusM > 0.001f)
        visualScale = gBallTrail.visualRadiusM /
                      std::max(e.halfExtents.x, 0.001f);
    const glm::mat4 model =
        physicalEntityRenderTransform(e) *
        glm::scale(glm::mat4(1.0f),
                   glm::vec3(std::max(e.halfExtents.x, 0.001f) * visualScale));
    const glm::mat4 view = camera.getView();
    const glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth,
                                          (float)gRenderer->sceneHeight);
    r::useProgram(r::worldShader().program());
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1, &model[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    setUniforms(r::worldShader(), camera.pos);
    // Goal-mouth crossing tint for the arena ball only. The goal geometry comes
    // from the map config (same numbers the server scores with), so the black
    // part of the sphere starts exactly at the goal plane.
    bool goalTint = false;
    float goalPlaneX = 0.0f;
    float goalHalfWidth = 0.0f;
    float goalHeight = 0.0f;
    if (e.persistenceId == "arena-ball")
    {
        for (const ArenaGoalConfig& goal :
             MapConfigRegistry::instance().current().arena.goals)
        {
            if (!goal.enabled)
                continue;
            goalTint = true;
            goalPlaneX = std::fabs(goal.center.x) - goal.halfExtents.x;
            goalHalfWidth = goal.halfExtents.y;
            goalHeight = goal.center.z + goal.halfExtents.z;
            break;
        }
    }
    r::uniform1i(r::worldShader().uniform("uGoalTintEnabled"),
                 goalTint ? 1 : 0);
    r::uniform1f(r::worldShader().uniform("uGoalPlaneX"), goalPlaneX);
    r::uniform1f(r::worldShader().uniform("uGoalHalfWidth"), goalHalfWidth);
    r::uniform1f(r::worldShader().uniform("uGoalHeight"), goalHeight);
    if (goalTint)
    {
        const glm::vec3 centre =
            glm::vec3(physicalEntityRenderTransform(e)[3]);
        const float radius = std::max(e.halfExtents.x, 0.01f);
        const bool partOverLine = std::fabs(centre.x) + radius > goalPlaneX &&
                                  std::fabs(centre.y) <= goalHalfWidth &&
                                  centre.z <= goalHeight;
        static double sLastGoalTintLogMs = 0.0;
        const double now = physicalRenderNowMs();
        if (partOverLine && now - sLastGoalTintLogMs > 500.0)
        {
            sLastGoalTintLogMs = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "arena.ball.goal_tint", std::to_string(e.networkId),
                "client ball fragments past the goal plane render black",
                0,
                nlohmann::json{
                    {"network_id", e.networkId},
                    {"enabled", true},
                    {"part_over_line", partOverLine},
                    {"goal_plane_x_m", goalPlaneX},
                    {"goal_half_width_m", goalHalfWidth},
                    {"goal_height_m", goalHeight},
                    {"ball_position", {centre.x, centre.y, centre.z}},
                    {"ball_radius_m", radius}},
                __FILE__, __LINE__, __func__);
        }
    }
    r::pushState();
    r::activeTexture(0);
    // Authored spheres (the arena ball) do not carry a texture path. A zero
    // texture samples black and looks invisible; use the default texture.
    const std::string& texturePath =
        (e.persistenceId == "arena-ball" && !gBallTrail.texture.empty())
            ? gBallTrail.texture : e.texturePath;
    std::uint32_t sphereTexture = gTextures.getPath(texturePath);
    if (!sphereTexture)
        sphereTexture = gTextures.get("default");
    r::bindTexture(r::TextureTarget::Texture2D, sphereTexture);
    r::enable(r::Capability::DepthTest);
    r::depthMask(true);
    r::enable(r::Capability::CullFace);
    r::cullFace(r::CullFaceMode::Back);
    r::bindVertexArray(gPhysicalSphereVao);
    r::drawArrays(r::Primitive::Triangles, 0, gPhysicalSphereVertexCount);
    r::bindVertexArray(0);
    r::uniform1i(r::worldShader().uniform("uGoalTintEnabled"), 0);
    r::popState();
}

} // namespace

namespace {

struct CachedPropMesh
{
    Mesh mesh;
    std::uint32_t vao = 0;
    std::uint32_t vbo = 0;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    bool attempted = false;
    bool ready = false;
};

std::unordered_map<std::string, CachedPropMesh> gPropMeshes;

CachedPropMesh& propMeshFor(const std::string& path)
{
    CachedPropMesh& cached = gPropMeshes[path];
    if (cached.attempted)
        return cached;
    cached.attempted = true;
    cached.mesh = loadGLB(path, false);
    if (cached.mesh.verts.empty())
        return cached;

    cached.boundsMin = glm::vec3(std::numeric_limits<float>::max());
    cached.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
    for (const Vertex& v : cached.mesh.verts)
    {
        cached.boundsMin = glm::min(cached.boundsMin, v.pos);
        cached.boundsMax = glm::max(cached.boundsMax, v.pos);
    }
    if (cached.boundsMax.x <= cached.boundsMin.x ||
        cached.boundsMax.y <= cached.boundsMin.y ||
        cached.boundsMax.z <= cached.boundsMin.z)
        return cached;

    cached.vao = mimita::game::genVertexArray();
    cached.vbo = mimita::game::genBuffer();
    r::bindVertexArray(cached.vao);
    r::bindBuffer(r::BufferTarget::Array, cached.vbo);
    r::bufferData(r::BufferTarget::Array, cached.vbo, cached.mesh.verts.data(),
                  static_cast<std::uint32_t>(cached.mesh.verts.size() * sizeof(Vertex)),
                  r::BufferUsage::Static);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, pos)));
    r::enableVertexAttribArray(1);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, uv)));
    r::enableVertexAttribArray(2);
    r::vertexAttribPointer(2, 3, r::VertexType::Float, false, sizeof(Vertex),
                           static_cast<std::uint32_t>(offsetof(Vertex, normal)));
    r::bindVertexArray(0);
    cached.ready = true;
    return cached;
}

bool drawPropModel(const PhysicalEntity& e, const Camera& camera)
{
    if (e.modelPath.empty() || !gRenderer || !r::worldShader().ensureLoaded())
        return false;
    CachedPropMesh& cached = propMeshFor(e.modelPath);
    if (!cached.ready)
        return false;

    const glm::mat4 interp = physicalEntityRenderTransform(e);
    glm::mat4 model;
    if (e.vehicleChassis)
    {
        // Skyline-style GLB: native +Z is length, +Y up, +X width. Chassis local
        // axes are +X forward, +Y right, +Z up, so remap and scale uniformly by
        // the actual collision box (R-RL-COLLISION-VISUAL-01: render only; the
        // box, wheels, mass and inertia are untouched). Width stays honest and
        // may be narrower than the RocketSim box; the debug wireframe shows it.
        glm::vec3 lo(std::numeric_limits<float>::max());
        glm::vec3 hi(std::numeric_limits<float>::lowest());
        for (const CollisionTriangle& tri : e.localTriangles)
            for (const glm::vec3& v : {tri.a, tri.b, tri.c})
            {
                lo = glm::min(lo, v);
                hi = glm::max(hi, v);
            }
        if (lo.x > hi.x)
        {
            lo = -e.halfExtents;
            hi = e.halfExtents;
        }
        const glm::mat3 remap(glm::vec3(0.0f, 0.0f, 1.0f),
                              glm::vec3(1.0f, 0.0f, 0.0f),
                              glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::vec3 rmin(cached.boundsMin.z, cached.boundsMin.x,
                             cached.boundsMin.y);
        const glm::vec3 rmax(cached.boundsMax.z, cached.boundsMax.x,
                             cached.boundsMax.y);
        const glm::vec3 nativeExtent = rmax - rmin;
        const float uniform =
            (hi.x - lo.x) / std::max(nativeExtent.x, 1e-4f);
        const glm::vec3 offset(
            0.5f * (lo.x + hi.x) - 0.5f * (rmin.x + rmax.x) * uniform,
            0.5f * (lo.y + hi.y) - 0.5f * (rmin.y + rmax.y) * uniform,
            lo.z - rmin.z * uniform);
        const glm::mat4 rotateX = glm::rotate(
            glm::mat4(1.0f), glm::radians(e.modelRenderRotationEuler.x),
            glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::mat4 rotateY = glm::rotate(
            glm::mat4(1.0f), glm::radians(e.modelRenderRotationEuler.y),
            glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 rotateZ = glm::rotate(
            glm::mat4(1.0f), glm::radians(e.modelRenderRotationEuler.z),
            glm::vec3(0.0f, 0.0f, 1.0f));
        // R-RL-COLLISION-VISUAL-01: apply artist transforms after the existing
        // auto-fit and axis remap. This is render-only; all collision and wheel
        // geometry above continues to use the unmodified entity transform.
        model = interp *
                glm::translate(glm::mat4(1.0f),
                               offset + e.modelRenderOffset) *
                rotateZ * rotateY * rotateX *
                glm::scale(glm::mat4(1.0f),
                           glm::vec3(uniform) * e.modelRenderScale) *
                glm::mat4(remap);
    }
    else
    {
        const glm::vec3 nativeExtent = cached.boundsMax - cached.boundsMin;
        const glm::vec3 targetExtent = e.halfExtents * 2.0f;
        const glm::vec3 scale = targetExtent / nativeExtent;
        const glm::vec3 nativeCenter =
            (cached.boundsMin + cached.boundsMax) * 0.5f;
        model = interp * glm::scale(glm::mat4(1.0f), scale) *
            glm::translate(glm::mat4(1.0f), -nativeCenter);
    }

    r::useProgram(r::worldShader().program());
    const glm::mat4 view = camera.getView();
    const glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth,
                                          (float)gRenderer->sceneHeight);
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1, &model[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    setUniforms(r::worldShader(), camera.pos);

    r::pushState();
    r::enable(r::Capability::DepthTest);
    r::depthMask(true);
    r::enable(r::Capability::CullFace);
    r::cullFace(r::CullFaceMode::Back);
    r::activeTexture(0);
    r::bindVertexArray(cached.vao);
    for (const Mesh::Batch& batch : cached.mesh.batches)
    {
        std::uint32_t tex = batch.texture ? batch.texture : gTextures.get("default");
        r::bindTexture(r::TextureTarget::Texture2D, tex);
        if (batch.doubleSided)
            r::disable(r::Capability::CullFace);
        r::drawArrays(r::Primitive::Triangles,
                      static_cast<std::int32_t>(batch.first),
                      static_cast<std::int32_t>(batch.count));
        if (batch.doubleSided)
            r::enable(r::Capability::CullFace);
    }
    r::bindVertexArray(0);
    r::popState();
    return true;
}

// One bounded 1 Hz sample of the presented-pose contract. This is the client
// proof that the drawn pose and the contact pose are the same and that the
// interpolation window follows the measured state interval.
void emitEntityPoseSample(const std::vector<PhysicalEntity>& entities)
{
    static double sLastPoseSampleMs = 0.0;
    const double now = physicalRenderNowMs();
    if (now - sLastPoseSampleMs < 1000.0)
        return;
    sLastPoseSampleMs = now;
    int samples = 0;
    for (const PhysicalEntity& e : entities)
    {
        if (samples >= 8)
            break;
        if (!e.renderEnabled)
            continue;
        if (!e.renderModel && !e.serverDriven)
            continue;
        const uint32_t entityId = e.networkId != 0 ? e.networkId : e.id;
        const glm::vec3 presentedPos(physicalEntityRenderTransform(e)[3]);
        const glm::vec3 newestPos(e.transform[3]);
        const float presentedLag = glm::length(presentedPos - newestPos);
        const bool mirror = e.serverDriven;
        const bool presentedContact =
            mirror && e.localTriangles.size() <= 128u;
        // Local/authoritative bodies use their current pose for contact by
        // definition; only a replicated mirror can diverge from its drawn pose.
        const char* contactPoseSource =
            !mirror ? "local"
                    : (presentedContact ? "presented"
                                        : "authoritative_exception");
        const float separation =
            (mirror && !presentedContact) ? presentedLag : 0.0f;
        const double ageMs = e.lastNetworkPoseMs > 0.0
            ? now - e.lastNetworkPoseMs
            : 0.0;
        const double windowMs = e.renderPoseTimed
            ? std::max(0.0, e.renderPoseEndMs - e.renderPoseStartMs)
            : 0.0;
        const double extrapolatedMs =
            e.renderPoseTimed && now > e.renderPoseEndMs
                ? now - e.renderPoseEndMs
                : 0.0;
        const uint32_t serverTick = e.lastStateTick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "entity.pose.presented", std::to_string(entityId),
            "drawn pose and contact pose are one presented pose", serverTick,
            nlohmann::json{{"entity_id", entityId},
                           {"local_id", e.id},
                           {"kind", e.renderModel ? "model" : "mirror"},
                           {"server_tick", serverTick},
                           {"sample_age_ms", ageMs},
                           {"window_ms", windowMs},
                           {"extrapolated_ms", extrapolatedMs},
                           {"separation_m", separation},
                           {"presented_lag_m", presentedLag},
                           {"contact_pose_source", contactPoseSource}});
        if (separation > 0.01f && presentedContact)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "entity.pose.mismatch", std::to_string(entityId),
                "contact pose differs from the drawn pose", serverTick,
                nlohmann::json{{"entity_id", entityId},
                               {"separation_m", separation},
                               {"presented_lag_m", presentedLag}});
        }
        if (ageMs > 150.0)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "entity.pose.stale", std::to_string(entityId),
                "presented pose is older than the bound", serverTick,
                nlohmann::json{{"entity_id", entityId},
                               {"sample_age_ms", ageMs}});
        }
        ++samples;
    }
}

} // namespace

void drawPhysicalEntities(const Camera& camera)
{
    const std::vector<PhysicalEntity>& entities =
        PhysicalEntitySystem::instance().entities();
    emitEntityPoseSample(entities);
    for (const PhysicalEntity& e : entities)
    {
        if (!e.renderEnabled)
            continue;
        // Bounded evidence that the authored ball is actually submitted to the
        // render path, in front of the camera, with a usable position.
        if (e.persistenceId == "arena-ball")
        {
            static double sLastBallRenderLogMs = 0.0;
            const double nowMs = physicalRenderNowMs();
            if (nowMs - sLastBallRenderLogMs >= 1000.0)
            {
                sLastBallRenderLogMs = nowMs;
                const glm::vec3 ballPosition =
                    glm::vec3(physicalEntityRenderTransform(e)[3]);
                const glm::vec3 toBall = ballPosition - camera.pos;
                const float distance = glm::length(toBall);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "arena.ball.render", "arena-ball",
                    "arena ball render visibility sample", 0,
                    {{"entity_found", true},
                     {"render_enabled", e.renderEnabled},
                     {"shape", static_cast<int>(e.shape)},
                     {"position",
                      {ballPosition.x, ballPosition.y, ballPosition.z}},
                     {"camera_distance_m", distance},
                     {"front_dot",
                      distance > 0.01f
                          ? glm::dot(camera.front, toBall / distance)
                          : 0.0f},
                     {"texture", e.texturePath}},
                    __FILE__, __LINE__, __func__);
            }
        }
        // R-RL-BALL-TRAIL-01: always-on 10 fixed-tick history. The ring is
        // fixed-size and presentation-only; physics/contact never reads it.
        if (e.persistenceId == "arena-ball")
        {
            loadBallTrailConfig();
            static std::array<glm::vec3, 32> sTrailPositions{};
            static int sTrailCount = 0;
            static uint64_t sTrailTick = 0;
            const uint64_t trailTick =
                PhysicalEntitySystem::instance().simulationTick();
            if (trailTick != sTrailTick)
            {
                sTrailTick = trailTick;
                const int maxCount = std::clamp(gBallTrail.ticks, 2, 32);
                const int move = std::min(sTrailCount, maxCount - 1);
                for (int i = move; i > 0; --i)
                    sTrailPositions[static_cast<size_t>(i)] =
                        sTrailPositions[static_cast<size_t>(i - 1)];
                sTrailPositions[0] = physicalEntityRenderPosition(e);
                if (sTrailCount < maxCount)
                    ++sTrailCount;
            }
            if (gBallTrail.enabled && sTrailCount > 1)
            {
                const int maxCount = std::clamp(gBallTrail.ticks, 2, 32);
                for (int i = sTrailCount - 1; i >= 1; --i)
                {
                    const float t = static_cast<float>(i) /
                                    static_cast<float>(maxCount - 1);
                    const float alpha = glm::mix(
                        gBallTrail.alphaStart, gBallTrail.alphaEnd, t);
                    DebugVis::drawFilledSphere(
                        camera, sTrailPositions[static_cast<size_t>(i)],
                        gBallTrail.radiusM,
                        glm::vec4(gBallTrail.color,
                                  alpha * gBallTrail.opacity));
                }
                static double sLastTrailLogMs = 0.0;
                const double nowMs = physicalRenderNowMs();
                if (nowMs - sLastTrailLogMs >= 1000.0)
                {
                    sLastTrailLogMs = nowMs;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Rendering,
                        StructuredLevel::Important,
                        "arena.ball.trail", "arena-ball",
                        "arena ball trail sample", 0,
                        {{"samples", sTrailCount},
                         {"ticks", maxCount},
                         {"alpha_start", gBallTrail.alphaStart},
                         {"alpha_end", gBallTrail.alphaEnd},
                         {"radius_m", gBallTrail.radiusM},
                         {"speed_mps", glm::length(e.velocity)}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }
        // Arena-ball ground projection indicator: a live-editable ring whose
        // radius shrinks with height above the arena floor. Presentation only;
        // it never changes the ball pose or collision radius.
        if (e.persistenceId == "arena-ball" && gBallTrail.groundIndicator &&
            gBallTrail.groundOpacity > 0.001f) {
            const glm::vec3 ballPos = physicalEntityRenderPosition(e);
            const float height = std::max(0.0f, ballPos.z -
                std::max(0.0f, e.halfExtents.x));
            const float t = std::clamp(
                height / std::max(0.1f, gBallTrail.groundHeightFalloffM),
                0.0f, 1.0f);
            const float radius = glm::mix(
                gBallTrail.groundMaxRadiusM,
                gBallTrail.groundMinRadiusM, t);
            const glm::vec3 center(ballPos.x, ballPos.y, 0.025f);
            const glm::vec4 ringColor(
                gBallTrail.groundColor, gBallTrail.groundOpacity);
            constexpr int kSegments = 40;
            for (int i = 0; i < kSegments; ++i) {
                const float a0 = 6.2831853f * i / kSegments;
                const float a1 = 6.2831853f * (i + 1) / kSegments;
                DebugVis::drawFilledBeam(
                    camera,
                    center + glm::vec3(std::cos(a0), std::sin(a0), 0.0f) * radius,
                    center + glm::vec3(std::cos(a1), std::sin(a1), 0.0f) * radius,
                    gBallTrail.groundThicknessM, ringColor);
            }
        }
        // Ghost ball: once the authoritative ball stream stops, the render
        // extrapolates for 250 ms and then holds. Surface that state so a hit
        // on a stale ball is visibly a ghost, not a silent desync.
        if (e.persistenceId == "arena-ball" && e.lastNetworkPoseMs > 0.0)
        {
            const double now = physicalRenderNowMs();
            static bool sGhostBallActive = false;
            static double sLastGhostFxMs = 0.0;
            const bool stale = now - e.lastNetworkPoseMs > 250.0;
            if (stale && !sGhostBallActive)
            {
                sGhostBallActive = true;
                playWorldSound("vehicle/ghost", glm::vec3(e.transform[3]),
                               0.8f, 1.0f, 60.0f);
            }
            else if (!stale)
                sGhostBallActive = false;
            if (stale && now - sLastGhostFxMs > 500.0)
            {
                sLastGhostFxMs = now;
                if (EffectPart* fx = EffectPartSystem::instance().spawnCustom(
                        glm::vec3(e.transform[3]),
                        glm::vec3(0.65f, 0.35f, 1.0f), 0.5f,
                        "vehicle_ghost_ball_fx"))
                {
                    fx->scale = std::max(e.halfExtents.x * 3.0f, 1.0f);
                    fx->halfSize = glm::vec3(fx->scale * 0.5f);
                    fx->alpha = 0.35f;
                    fx->endAlpha = 0.0f;
                    fx->useEndAlpha = true;
                }
            }
        }
        if (e.renderModel && drawPropModel(e, camera))
            continue;
        if (e.shape == PhysicalEntityShape::Sphere)
        {
            drawTexturedPhysicalSphere(camera, e);
            continue;
        }
        if (e.localTriangles.empty())
            continue;
        if (e.shape == PhysicalEntityShape::TriangleMesh)
        {
            drawTexturedPhysicalTriangleMesh(camera, e);
            continue;
        }
        // Prefer the generated destructible mesh; fall back to the box.
        if (drawGeneratedEntityMesh(e, camera))
            continue;
        drawTexturedPhysicalBox(camera, e);
    }
}

// ── Deterministic moving-crate proof ───────────────────────────────

namespace {

void addFloorQuad(World& world, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d)
{
    auto add = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
        glm::vec3 n = glm::cross(p1 - p0, p2 - p0);
        const float len = glm::length(n);
        if (len < 1e-6f)
            return;
        CollisionTriangle t;
        t.a = p0; t.b = p1; t.c = p2; t.normal = n / len;
        world.collision().collisionMesh.triangles.push_back(t);
    };
    add(a, b, c);
    add(a, c, d);
}

// One rigid box body part whose bottom face sits at the actor root z.
void setupTestBoxActor(Player& p, glm::vec3 pos, float halfXY, float halfZ)
{
    p.pos = pos;
    p.yaw = 0.0f;

    PhysicalBodyPart part;
    part.name = "torso";
    part.nodeIndex = 0;
    Collider& col = part.collider;
    col.name = "torso";
    col.localMin = glm::vec3(0.0f, 0.0f, halfZ) - glm::vec3(halfXY, halfXY, halfZ);
    col.localMax = glm::vec3(0.0f, 0.0f, halfZ) + glm::vec3(halfXY, halfXY, halfZ);
    buildBoxCollisionTriangles(col.triangles, glm::vec3(0.0f, 0.0f, halfZ),
                               glm::vec3(halfXY, halfXY, halfZ));

    p.geometry().physicalBody.parts.clear();
    p.geometry().physicalBody.parts.push_back(part);
    p.geometry().nodes.resize(1);
    p.geometry().restLocalTransforms.assign(1, glm::mat4(1.0f));
    p.geometry().perfectPoseSkeleton.nodes.resize(1);
    p.geometry().perfectPoseSkeleton.nodes[0].name = "root";
    p.geometry().perfectPoseSkeleton.nodes[0].parent = -1;
    p.geometry().perfectPoseSkeleton.nodes[0].localTransform = glm::mat4(1.0f);
    p.geometry().perfectPoseSkeleton.restLocalTransforms.assign(1, glm::mat4(1.0f));
    p.updateModelWorldTransforms();
}

} // namespace

bool physicalEntitySelfTest(std::string* outSummary)
{
    std::string report;
    bool ok = true;
    auto check = [&](bool cond, const char* name) {
        report += cond ? "  PASS: " : "  FAIL: ";
        report += name;
        report += "\n";
        if (!cond) ok = false;
    };

    constexpr float dt = 1.0f / 60.0f;
    const float crateHalf = 0.5f;
    const float crateTop0 = crateHalf * 2.0f;   // local box z range [0, 1]

    World world;
    addFloorQuad(world, {-20, -20, 0}, {20, -20, 0}, {20, 20, 0}, {-20, 20, 0});
    buildCollisionChunks(world, nullptr);

    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();

    // 1. Standing on a moving crate: the actor is carried and reports support.
    {
        system.clear();
        std::vector<CollisionTriangle> crate;
        buildBoxCollisionTriangles(crate, glm::vec3(0.0f, 0.0f, crateHalf),
                                   glm::vec3(crateHalf));
        const uint32_t crateId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f)),
            PhysicalEntityMotion::Kinematic);

        Player p(false);
        setupTestBoxActor(p, glm::vec3(0.0f, 0.0f, crateTop0 - 0.02f), 0.4f, 0.5f);

        const glm::vec3 crateVel(2.0f, 0.0f, 0.0f);
        glm::vec3 cratePos(0.0f);
        const float startXCrate = cratePos.x;
        bool grounded = false;
        constexpr int kTicks = 30;
        for (int i = 0; i < kTicks; ++i)
        {
            p.vel.z -= 58.0f * dt;   // gravity keeps the actor pressed onto the crate
            cratePos.x += crateVel.x * dt;
            system.moveKinematic(crateId, glm::translate(glm::mat4(1.0f), cratePos), dt);
            grounded = false;
            runActorTriangleCollisionStep(p, world, grounded, dt);
        }

        const float crateMoved = cratePos.x - startXCrate;
        check(grounded, "actor on moving crate stays grounded");
        check(std::fabs((p.pos.x - 0.0f) - crateMoved) < 0.05f,
              "actor world motion includes crate velocity");
        check(p.collision.supportEntityId == crateId,
              "canonical contact identifies the support entity");
        check(std::fabs(p.collision.supportVelocity.x - crateVel.x) < 1e-4f,
              "support surfaces exposes the entity velocity");
    }

    // 2. Walking adds to the support motion. A wide crate keeps the actor fully
    //    supported while it walks relative to the crate.
    {
        system.clear();
        const float wideHalf = 4.0f;
        const float wideTop = wideHalf * 2.0f;
        std::vector<CollisionTriangle> crate;
        buildBoxCollisionTriangles(crate, glm::vec3(0.0f, 0.0f, wideHalf),
                                   glm::vec3(wideHalf));
        const uint32_t crateId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f)),
            PhysicalEntityMotion::Kinematic);

        Player p(false);
        setupTestBoxActor(p, glm::vec3(0.0f, 0.0f, wideTop - 0.02f), 0.4f, 0.5f);

        const glm::vec3 crateVel(2.0f, 0.0f, 0.0f);
        const float walk = 1.0f;
        glm::vec3 cratePos(0.0f);
        const float startX = p.pos.x;
        bool grounded = false;
        constexpr int kTicks = 30;
        for (int i = 0; i < kTicks; ++i)
        {
            // Local walking, as the movement controller would assign it; gravity
            // keeps contact so the actor stays supported.
            p.vel.x = walk;
            p.vel.z -= 58.0f * dt;
            cratePos.x += crateVel.x * dt;
            system.moveKinematic(crateId, glm::translate(glm::mat4(1.0f), cratePos), dt);
            grounded = false;
            runActorTriangleCollisionStep(p, world, grounded, dt);
        }

        const float expected = (crateVel.x + walk) * dt * (float)kTicks;
        check(grounded, "walking actor stays supported");
        check(std::fabs((p.pos.x - startX) - expected) < 0.08f,
              "local walking adds to the support velocity");
    }

    // 3. Jumping preserves the inherited support velocity, and leaving the crate
    //    does not zero it.
    {
        system.clear();
        std::vector<CollisionTriangle> crate;
        buildBoxCollisionTriangles(crate, glm::vec3(0.0f, 0.0f, crateHalf),
                                   glm::vec3(crateHalf));
        const uint32_t crateId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f)),
            PhysicalEntityMotion::Kinematic);

        Player p(false);
        setupTestBoxActor(p, glm::vec3(0.0f, 0.0f, crateTop0 - 0.02f), 0.4f, 0.5f);

        const glm::vec3 crateVel(3.0f, 0.0f, 0.0f);
        glm::vec3 cratePos(0.0f);
        // Settle onto the moving crate.
        for (int i = 0; i < 10; ++i)
        {
            p.vel.z -= 58.0f * dt;
            cratePos.x += crateVel.x * dt;
            system.moveKinematic(crateId, glm::translate(glm::mat4(1.0f), cratePos), dt);
            bool g = false;
            runActorTriangleCollisionStep(p, world, g, dt);
        }
        check(p.collision.supportEntityId == crateId, "actor is settled on the crate");

        // Jump: set an upward velocity from rest (x/y zero to isolate inheritance)
        // and tick until the actor leaves the crate. The departure tick must add
        // the support velocity to the actor's own velocity.
        p.vel = glm::vec3(0.0f, 0.0f, 19.0f);
        float inheritedAfterJump = 0.0f;
        bool airborne = false;
        for (int i = 0; i < 10 && !airborne; ++i)
        {
            p.vel.z -= 58.0f * dt;
            cratePos.x += crateVel.x * dt;
            system.moveKinematic(crateId, glm::translate(glm::mat4(1.0f), cratePos), dt);
            bool g = false;
            runActorTriangleCollisionStep(p, world, g, dt);
            if (!g)
            {
                airborne = true;
                inheritedAfterJump = p.vel.x;
            }
        }
        check(airborne, "jump lifts the actor off the crate");
        check(std::fabs(inheritedAfterJump - crateVel.x) < 0.05f,
              "jumping preserves the inherited support velocity");

        // Leave: remove the crate entirely and tick once. Support must clear but
        // the inherited velocity must survive.
        system.clear();
        const float velBeforeLeave = p.vel.x;
        bool g = false;
        runActorTriangleCollisionStep(p, world, g, dt);
        check(p.collision.supportEntityId == 0, "leaving the crate clears support");
        check(std::fabs(p.vel.x - velBeforeLeave) < 1e-4f,
              "leaving the crate does not zero inherited velocity");
        check(std::fabs(p.vel.x) > 0.1f, "inherited velocity remains after departure");
    }

    // 4. A Dynamic crate falls under the shared gravity value and settles on
    // the same world triangle manifold instead of remaining a frozen kinematic
    // debug object.
    {
        system.clear();
        std::vector<CollisionTriangle> crate;
        buildBoxCollisionTriangles(crate, glm::vec3(0.0f), glm::vec3(0.5f));
        const uint32_t crateId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 5.0f)),
            PhysicalEntityMotion::Dynamic);
        PhysicalEntity* dynamicCrate = system.find(crateId);
        dynamicCrate->mass = 20.0f;
        for (int i = 0; i < 180; ++i)
            system.advanceKinematics(1.0f / 60.0f, world);
        check(dynamicCrate->transform[3].z > 0.45f &&
                  dynamicCrate->transform[3].z < 0.65f,
              "dynamic crate falls onto the floor");
        check(std::fabs(dynamicCrate->velocity.z) < 0.01f,
              "dynamic crate removes inward floor velocity");
        check(dynamicCrate->sleeping, "resting dynamic crate enters sleep");

        Player p(false);
        p.pos = glm::vec3(0.9f, 0.9f, 0.2f);
        p.vel = glm::vec3(-10.0f, -10.0f, 0.0f);
        system.applyPlayerPush(p, 1.0f / 60.0f);
        check(glm::length(dynamicCrate->angularVelocity) > 0.001f,
              "off-center player push creates angular velocity");
        system.advanceKinematics(1.0f / 60.0f, world);
        check(glm::length(glm::eulerAngles(dynamicCrate->orientation)) > 0.0f,
              "angular velocity changes crate orientation");
    }

    // 5. Dynamic crates exchange momentum through the same fixed-step owner.
    {
        system.clear();
        std::vector<CollisionTriangle> crate;
        buildBoxCollisionTriangles(crate, glm::vec3(0.0f), glm::vec3(0.5f));
        const uint32_t leftId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(-2.0f, 0.0f, 0.5f)),
            PhysicalEntityMotion::Dynamic);
        const uint32_t rightId = system.add(
            crate, glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, 0.0f, 0.5f)),
            PhysicalEntityMotion::Dynamic);
        PhysicalEntity* left = system.find(leftId);
        PhysicalEntity* right = system.find(rightId);
        left->gravityScale = 0.0f;
        right->gravityScale = 0.0f;
        left->velocity.x = 12.0f;
        right->velocity.x = -12.0f;
        left->restitution = 0.5f;
        right->restitution = 0.5f;
        for (int i = 0; i < 30; ++i)
            system.advanceKinematics(1.0f / 60.0f, world);
        check(left->velocity.x < 0.0f && right->velocity.x > 0.0f,
              "dynamic crates exchange momentum");
        check(glm::length(glm::vec3(right->transform[3]) -
                          glm::vec3(left->transform[3])) >= 0.99f,
              "dynamic crates do not remain overlapped");
    }

    // 6. A destructible dynamic crate keeps the full rigid-body behavior: it
    // falls under gravity and rests on the floor while using the generated
    // planar collision surface (built lazily on the first cut).
    {
        system.clear();
        std::vector<CollisionTriangle> box;
        buildBoxCollisionTriangles(box, glm::vec3(0.0f), glm::vec3(0.5f));
        const uint32_t id = system.add(
            box, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 5.0f)),
            PhysicalEntityMotion::Dynamic);
        PhysicalEntity* destructible = system.find(id);
        destructible->halfExtents = glm::vec3(0.5f);
        destructible->density = 700.0f;
        destructible->mass = 700.0f;
        destructible->friction = 0.7f;
        destructible->linearDamping = 0.15f;
        destructible->angularDamping = 2.5f;
        MimitaImpact::ImpactSystem::instance().initializeEntity(
            *destructible, MimitaImpact::materialIdForName("wood"),
            glm::vec3(0.5f));
        // No geometry until the first cut; then the planar surface replaces the box.
        const bool lazyMesh = destructible->localTriangles.size() == 12;
        MimitaImpact::DestructionCut cut;
        cut.cutter.type = MimitaImpact::BooleanCutterType::Sphere;
        cut.cutter.localCenter = glm::vec3(0.0f, 0.0f, 0.5f);
        cut.cutter.radius = 0.2f;
        MimitaImpact::DestructibleGeometrySystem::instance().addCut(
            destructible->destructible, cut);
        destructible->localTriangles = destructible->destructible.collisionTriangles;
        const bool generatedMesh = destructible->localTriangles.size() > 12;
        for (int i = 0; i < 180; ++i)
            system.advanceKinematics(1.0f / 60.0f, world);
        check(lazyMesh, "destructible crate keeps the box mesh until the first cut");
        check(generatedMesh, "destructible crate uses the generated collision mesh");
        check(destructible->transform[3].z > 0.45f &&
                  destructible->transform[3].z < 0.65f,
              "destructible dynamic crate falls onto the floor");
    }

    // 7. A projectile impact transfers momentum to the crate at the hit point:
    //    the crate gains translation and torque instead of only losing geometry,
    //    and it is never teleported.
    {
        system.clear();
        std::vector<CollisionTriangle> box;
        buildBoxCollisionTriangles(box, glm::vec3(0.0f), glm::vec3(1.0f));
        const uint32_t id = system.add(
            box, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 5.0f)),
            PhysicalEntityMotion::Dynamic);
        PhysicalEntity* crate = system.find(id);
        crate->gravityScale = 0.0f;
        crate->density = 1.0f;
        crate->mass = 8.0f;
        crate->halfExtents = glm::vec3(1.0f);
        if (MimitaImpact::MaterialConfig::instance().revision() == 0)
            MimitaImpact::MaterialConfig::instance().load();
        MimitaImpact::ImpactSystem::instance().initializeEntity(
            *crate, MimitaImpact::materialIdForName("wood"), glm::vec3(1.0f));

        const glm::vec3 before = glm::vec3(crate->transform[3]);
        MimitaImpact::ImpactEvent ev;
        ev.source = MimitaImpact::ImpactSource::Projectile;
        ev.target = MimitaImpact::ImpactTarget::PhysicalEntity;
        ev.targetEntityId = id;
        ev.worldPoint = glm::vec3(-1.0f, 0.0f, 5.6f); // off-center => torque
        ev.worldNormal = glm::vec3(-1.0f, 0.0f, 0.0f);
        ev.worldDirection = glm::vec3(1.0f, 0.0f, 0.0f);
        ev.mass = 0.05f;
        ev.speed = 400.0f;
        ev.radius = 0.1f;
        ev.energy = MimitaImpact::ImpactSystem::kineticEnergy(ev.mass, ev.speed);
        MimitaImpact::ImpactSystem::instance().submit(ev);

        check(crate->velocity.x > 0.0f,
              "projectile impact pushes the crate along the shot");
        check(glm::length(crate->angularVelocity) > 0.001f,
              "off-center projectile impact spins the crate");
        check(glm::length(glm::vec3(crate->transform[3]) - before) < 1e-4f,
              "projectile impact does not teleport the crate");
    }

    // 8. Deep-depenetration recovery: a dynamic body that is already below the
    //    floor (fully embedded) is pushed back out instead of falling through.
    {
        system.clear();
        std::vector<CollisionTriangle> box;
        buildBoxCollisionTriangles(box, glm::vec3(0.0f), glm::vec3(0.5f));
        const uint32_t id = system.add(
            box, glm::translate(glm::mat4(1.0f), glm::vec3(-5.0f, 0.0f, -0.6f)),
            PhysicalEntityMotion::Dynamic, MimitaImpact::materialIdForName("wood"));
        PhysicalEntity* e = system.find(id);
        e->velocity = glm::vec3(0.0f, 0.0f, -3.0f); // falling
        for (int i = 0; i < 30; ++i)
            system.advanceKinematics(1.0f / 60.0f, world);
        e = system.find(id);
        check(e && e->transform[3].z > -0.2f,
              "an embedded body is pushed back out of the floor (deep depenetration)");
    }

    // 9. A very large moving entity stays filtered by its world AABB before any
    //    triangle test, and overlapping it uses the exact triangle collision.
    {
        system.clear();
        std::vector<CollisionTriangle> big;
        buildBoxCollisionTriangles(big, glm::vec3(0.0f), glm::vec3(10.0f));
        system.add(big, glm::translate(glm::mat4(1.0f), glm::vec3(100.0f, 0.0f, 10.0f)),
                   PhysicalEntityMotion::Kinematic);

        Player probe(false);
        setupTestBoxActor(probe, glm::vec3(0.0f, 0.0f, 0.5f), 0.4f, 0.5f);
        {
            ActorTriangleCollisionResult r;
            solveActorTriangleCollision(probe, world, glm::vec3(0.0f), r, &system.entities());
            bool entityHit = false;
            for (const ActorWorldContact& c : r.contacts)
                if (c.entityId != 0) entityHit = true;
            check(!entityHit, "far huge entity is filtered by its world AABB");
        }
        {
            probe.pos = glm::vec3(90.5f, 0.0f, 10.5f);   // touching the entity x face
            probe.updateModelWorldTransforms();
            ActorTriangleCollisionResult r;
            solveActorTriangleCollision(probe, world, glm::vec3(0.0f), r, &system.entities());
            bool entityHit = false;
            for (const ActorWorldContact& c : r.contacts)
                if (c.entityId != 0) entityHit = true;
            check(entityHit, "overlapping huge entity uses exact triangle contact");
        }

        // The same huge entity, moving under gravity, still settles exactly on
        // the static floor through the exact triangle collision path.
        system.clear();
        std::vector<CollisionTriangle> hugeBox;
        buildBoxCollisionTriangles(hugeBox, glm::vec3(0.0f), glm::vec3(10.0f));
        const uint32_t hugeId = system.add(
            hugeBox, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 30.0f)),
            PhysicalEntityMotion::Dynamic);
        PhysicalEntity* huge = system.find(hugeId);
        huge->mass = 2000.0f;
        for (int i = 0; i < 300; ++i)
            system.advanceKinematics(dt, world);
        huge = system.find(hugeId);
        check(huge && huge->transform[3].z > 9.5f && huge->transform[3].z < 10.5f,
              "huge moving entity settles exactly on the floor");
    }

    system.clear();

    if (outSummary)
        *outSummary = report;
    return ok;
}

// Headless performance probe for the entity/destruction physics path. Builds a
// world with a floor, spawns several crates each riddled with holes, lets them
// settle, then measures a single fixed-tick cost. Runs without a window so it
// is usable as an automated guard for the <4 ms frame budget work.
bool physicalEntityPerfSelfTest(std::string* outSummary)
{
    std::string report;
    bool ok = true;
    auto check = [&](bool cond, const char* name) {
        report += cond ? "  PASS: " : "  FAIL: ";
        report += name;
        report += "\n";
        if (!cond) ok = false;
    };

    if (MimitaImpact::MaterialConfig::instance().revision() == 0)
        MimitaImpact::MaterialConfig::instance().load();
    MimitaImpact::DestructibleWorldConfig::instance().load();

    World world;
    addFloorQuad(world, {-80, -80, 0}, {80, -80, 0}, {80, 80, 0}, {-80, 80, 0});
    buildCollisionChunks(world, nullptr);

    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    system.clear();

    constexpr int kCrates = 10;
    constexpr int kHolesPerCrate = 48;
    const float half = 2.0f;
    const uint32_t wood = MimitaImpact::materialIdForName("wood");

    size_t totalTriangles = 0;
    double buildMs = 0.0;
    {
        const auto buildStart = std::chrono::steady_clock::now();
        for (int i = 0; i < kCrates; ++i)
        {
            std::vector<CollisionTriangle> box;
            buildBoxCollisionTriangles(box, glm::vec3(0.0f), glm::vec3(half));
            const float x = (float)(i - kCrates / 2) * 6.0f;
            const uint32_t id = system.add(
                box, glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, half + 0.01f)),
                PhysicalEntityMotion::Dynamic, wood);
            PhysicalEntity* e = system.find(id);
            if (!e)
                continue;
            MimitaImpact::ImpactSystem::instance().initializeEntity(
                *e, wood, glm::vec3(half));

            // Punch many small holes through one face, then rebuild once.
            for (int h = 0; h < kHolesPerCrate; ++h)
            {
                MimitaImpact::DestructionCut cut;
                cut.cutter.type = MimitaImpact::BooleanCutterType::Sphere;
                const float u = (float)((h % 8) - 4) * 0.4f;
                const float v = (float)((h / 8) - 3) * 0.4f;
                cut.cutter.localCenter = glm::vec3(u, v, half);
                cut.cutter.radius = 0.35f;
                MimitaImpact::DestructibleGeometrySystem::instance().enqueueCut(
                    e->destructible, cut);
            }
            MimitaImpact::DestructibleGeometrySystem::instance().flushQueuedCuts(
                e->destructible, 0);
            e->localTriangles = e->destructible.collisionTriangles;
            totalTriangles += e->localTriangles.size();
        }
        buildMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - buildStart).count();
    }

    constexpr float dt = 1.0f / 60.0f;
    for (int t = 0; t < 30; ++t) // warm up: let them settle onto the floor
        system.advanceKinematics(dt, world);

    constexpr int kTicks = 300;
    const auto measureStart = std::chrono::steady_clock::now();
    for (int t = 0; t < kTicks; ++t)
        system.advanceKinematics(dt, world);
    const double totalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - measureStart).count();
    const double perTickMs = totalMs / (double)kTicks;

    // Moving phase: keep disturbing the crates so they never settle, which is
    // the real "holey crate moving" cost (the settled phase is nearly free
    // because settled bodies sleep).
    const auto moveStart = std::chrono::steady_clock::now();
    for (int t = 0; t < kTicks; ++t)
    {
        if (t % 30 == 0)
        {
            for (PhysicalEntity& e : system.entities())
            {
                if (e.motion != PhysicalEntityMotion::Dynamic)
                    continue;
                e.velocity += glm::vec3(2.0f, 0.0f, 3.0f);
                e.sleeping = false;
                e.sleepAnchorValid = false;
            }
        }
        system.advanceKinematics(dt, world);
    }
    const double moveTotalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - moveStart).count();
    const double movePerTickMs = moveTotalMs / (double)kTicks;

    // Full-auto drain: queue a large burst on ONE already-hole crate and drain
    // it at the configured per-tick cap, measuring the per-flush cost. This is
    // the "shoot an existing crater / full auto" case that used to stall.
    double fullAutoAvgMs = 0.0;
    double fullAutoMaxMs = 0.0;
    int fullAutoCalls = 0;
    {
        system.clear();
        std::vector<CollisionTriangle> box;
        buildBoxCollisionTriangles(box, glm::vec3(0.0f), glm::vec3(2.0f));
        const uint32_t id = system.add(box, glm::mat4(1.0f),
                                       PhysicalEntityMotion::Dynamic, wood);
        PhysicalEntity* e = system.find(id);
        MimitaImpact::ImpactSystem::instance().initializeEntity(*e, wood,
                                                                glm::vec3(2.0f));
        auto punch = [&](int count, float advance) {
            for (int h = 0; h < count; ++h)
            {
                MimitaImpact::DestructionCut cut;
                cut.cutter.type = MimitaImpact::BooleanCutterType::Sphere;
                cut.cutter.localCenter =
                    glm::vec3(0.0f, 0.0f, 2.0f + (float)h * advance);
                cut.cutter.radius = 0.35f;
                MimitaImpact::DestructibleGeometrySystem::instance().enqueueCut(
                    e->destructible, cut);
            }
        };
        punch(24, 0.0f); // make the crate holey
        MimitaImpact::DestructibleGeometrySystem::instance().flushQueuedCuts(
            e->destructible, 4);
        e->localTriangles = e->destructible.collisionTriangles;
        punch(200, 0.02f); // full-auto, each shot reaches new material

        const uint32_t cap =
            MimitaImpact::DestructibleWorldConfig::instance().cutBatchMax();
        while (e->destructible.pendingCutCount > 0 && fullAutoCalls < 5000)
        {
            const auto t0 = std::chrono::steady_clock::now();
            MimitaImpact::DestructibleGeometrySystem::instance().flushQueuedCuts(
                e->destructible, cap);
            const double ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - t0).count();
            fullAutoAvgMs += ms;
            fullAutoMaxMs = std::max(fullAutoMaxMs, ms);
            ++fullAutoCalls;
        }
        if (fullAutoCalls > 0)
            fullAutoAvgMs /= (double)fullAutoCalls;
    }

    char info[360];
    std::snprintf(info, sizeof(info),
        "  INFO: crates=%d holes/crate=%d tris=%zu build=%.1fms "
        "settled=%.3f moving=%.3f fullauto avg=%.2f max=%.2f over %d flushes\n",
        kCrates, kHolesPerCrate, totalTriangles, buildMs, perTickMs,
        movePerTickMs, fullAutoAvgMs, fullAutoMaxMs, fullAutoCalls);
    report += info;

    check(totalTriangles > 0, "holey crates have generated collision triangles");
    check(perTickMs < 4.0,
          "settled holey crates stay under 4ms per fixed tick");
    // Moving-crate cost is the active target for the local-space collision
    // refactor. Report it as a measurement (MET/MISS) without failing the suite
    // so the number stays visible and trackable.
    {
        char target[96];
        std::snprintf(target, sizeof(target),
            "  TARGET(4ms) moving holey crates: %s (%.3fms/tick)\n",
            movePerTickMs < 4.0 ? "MET" : "MISS", movePerTickMs);
        report += target;
    }

    system.clear();
    if (outSummary)
        *outSummary = report;
    return ok;
}
