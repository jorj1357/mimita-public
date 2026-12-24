// C:\important\quiet\n\mimita-public\mimita-public\src\physics\physics-types.h
// dec 16 2025
/**
 * purpose
 * stop having phsics cpp be so full of shish
 */

/**
 * feb 10 2026
 * i know its a small ridiculous tiniest whi is this here at all file
 * idc 
 * its not 1 billion trillion lines and thats what i like 
 * if its short then cool
 */

#pragma once
#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <limits>

// Absolute sanity limit for one world-space coordinate. The chunk broadphase
// works for any finite position; this only rejects absurd/garbage values before
// they reach integer chunk-coordinate casts, and must stay large enough not to
// clip legitimate large maps (bhop1's spawn is near x = -21855).
inline constexpr float kMaxWorldExtent = 1.0e7f;
inline constexpr float kMaxWorldAABBSize = kMaxWorldExtent * 2.0f;

// Collision solid identity sentinels. These are distinct: a removed/destructible
// solid must not be collidable, while union output is real static collision.
inline constexpr uint32_t kRemovedCollisionSolidId = 0xFFFFFFFFu;
inline constexpr uint32_t kUnionCollisionSolidId = 0xFFFFFFFEu;

// Boolean-authored custom parts are closed triangle shells whose visible hole
// must remain physically open. Their solid IDs live in a reserved high range
// so collision decimation and static face cleanup leave their exact baked
// surface untouched while containment still sees each part as a real solid.
inline constexpr uint32_t kBooleanExactSolidIdBase = 0xFFFF0000u;
inline bool isBooleanExactSolidId(uint32_t id)
{
    return (id & 0xFFFF0000u) == kBooleanExactSolidIdBase &&
           id != kRemovedCollisionSolidId && id != kUnionCollisionSolidId;
}
inline uint32_t makeBooleanExactSolidId(uint32_t sequence)
{
    return kBooleanExactSolidIdBase | (sequence & 0x0000FFFEu);
}

struct Capsule
{
    glm::vec3 a;
    glm::vec3 b;
    float r;
};

struct TransformNode
{
    std::string name;
    int parent = -1;
    std::vector<int> children;
    glm::mat4 localTransform{1.0f};
    glm::mat4 worldTransform{1.0f};
};

struct Force
{
    glm::vec3 vector{0.0f};
    glm::vec3 point{0.0f};
    float strength = 0.0f;
};

struct CollisionTriangle
{
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
    glm::vec3 c{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
};

struct SweepHit
{
    bool hit = false;
    float time = 1.0f;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    int triangleIndex = -1;
    uint32_t entityId = 0;
    glm::vec3 surfaceVelocity{0.0f};
    std::string colliderName;
};

struct Contact
{
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float penetration = 0.0f;
    int triangleIndex = -1;
};

struct Collider
{
    std::string name;
    std::vector<CollisionTriangle> triangles;
    std::vector<glm::vec3> samplePoints;
    glm::vec3 localMin{0.0f};
    glm::vec3 localMax{0.0f};
};

struct SpringState
{
    glm::vec3 value{0.0f};
    glm::vec3 velocity{0.0f};
};

struct ProceduralPose
{
    glm::vec3 translation{0.0f};
    glm::vec3 rotationEuler{0.0f};
    glm::vec3 scale{1.0f};
};

struct BodyPart
{
    std::string name;
    int nodeIndex = -1;
    Collider collider;
    ProceduralPose pose;
    SpringState translationSpring;
    SpringState rotationSpring;
};

struct PhysicsBody
{
    TransformNode transform;
    std::vector<Collider> colliders;
    std::vector<Force> forces;
    glm::vec3 velocity{0.0f};
    float mass = 1.0f;
};

struct AABB {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
};

// Conservative triangle-oriented prism used only for broadphase rejection.
// The original CollisionTriangle remains the authoritative collision shape.
struct CollisionTriangleOBB
{
    glm::vec3 origin{0.0f};
    glm::vec3 axisU{1.0f, 0.0f, 0.0f};
    glm::vec3 axisV{0.0f, 1.0f, 0.0f};
    glm::vec3 axisN{0.0f, 0.0f, 1.0f};
    glm::vec3 localMin{0.0f};
    glm::vec3 localMax{0.0f};
    bool valid = false;
};

struct CollisionSmoothEdge
{
    int triangleA = -1;
    int edgeA = -1;
    int triangleB = -1;
    int edgeB = -1;
    glm::vec3 normalA{0.0f};
    glm::vec3 normalB{0.0f};
};

struct CollisionSmoothVertex
{
    glm::vec3 normal{0.0f};
    float minAlignment = 1.0f;
};

// Compact per-triangle collision provenance. CollisionMeshCache keeps one
// interned owner record per source object and a parallel uint32 index per
// triangle so hot queries never allocate or copy strings.
enum class CollisionOwnerKind : uint32_t
{
    Unknown = 0,
    GlbObject = 1,
    GlbClone = 2,
    AuthoredBlock = 3,
    ChunkPart = 4,
    CollisionOnly = 5,
    Streamed = 6,
    Other = 7
};

inline const char* collisionOwnerKindName(CollisionOwnerKind kind)
{
    switch (kind)
    {
    case CollisionOwnerKind::GlbObject: return "glb_object";
    case CollisionOwnerKind::GlbClone: return "glb_clone";
    case CollisionOwnerKind::AuthoredBlock: return "authored_block";
    case CollisionOwnerKind::ChunkPart: return "chunk_part";
    case CollisionOwnerKind::CollisionOnly: return "collision_only";
    case CollisionOwnerKind::Streamed: return "streamed";
    case CollisionOwnerKind::Other: return "other";
    case CollisionOwnerKind::Unknown:
    default: return "unknown";
    }
}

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
