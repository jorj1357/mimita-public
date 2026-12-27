// C:\important\quiet\n\mimita-public\mimita-public\src\world\world.h not cpp 
// dec 16 2025
/**
 * purpose
 * define World data (blocks, spheres)
 * make chunks 
 * helper for chunks
 * so we can do multi pass
 * so collisions work 
 */

// dec 19 2025
/*
// Coordinate system (engine-wide):
// X = right
// Y = forward
// Z = up
// Blender exports are already Z-up.
// No basis conversion anywhere.
*/

#pragma once

#include <memory>
#include <vector>
#include <unordered_map>
#include <array>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <string>
#include <cstdint>
#include <glm/gtc/quaternion.hpp>

struct Triangle;
struct WorldCollisionState;
struct WorldRenderState;

// Opaque deep-copying aspect handles. Definitions live in world-render.h and
// world-collision.h so those heavy types are included only by their readers.
class WorldRenderHandle {
public:
    WorldRenderHandle();
    ~WorldRenderHandle();
    WorldRenderHandle(const WorldRenderHandle& other);
    WorldRenderHandle& operator=(const WorldRenderHandle& other);
    WorldRenderHandle(WorldRenderHandle&& other) noexcept;
    WorldRenderHandle& operator=(WorldRenderHandle&& other) noexcept;

    WorldRenderState& get() { return mImpl ? *mImpl : ensure(); }
    const WorldRenderState& get() const
    {
        return mImpl ? static_cast<const WorldRenderState&>(*mImpl) : emptyState();
    }

private:
    std::unique_ptr<WorldRenderState> mImpl;
    WorldRenderState& ensure();
    const WorldRenderState& emptyState() const;
};

class WorldCollisionHandle {
public:
    WorldCollisionHandle();
    ~WorldCollisionHandle();
    WorldCollisionHandle(const WorldCollisionHandle& other);
    WorldCollisionHandle& operator=(const WorldCollisionHandle& other);
    WorldCollisionHandle(WorldCollisionHandle&& other) noexcept;
    WorldCollisionHandle& operator=(WorldCollisionHandle&& other) noexcept;

    WorldCollisionState& get() { return mImpl ? *mImpl : ensure(); }
    const WorldCollisionState& get() const
    {
        return mImpl ? static_cast<const WorldCollisionState&>(*mImpl) : emptyState();
    }

private:
    std::unique_ptr<WorldCollisionState> mImpl;
    WorldCollisionState& ensure();
    const WorldCollisionState& emptyState() const;
};

// todo for jorj figure out what  this does 
// and how to make cross platform happy for entire whole big fat repo 
// Hash function for glm::ivec3 to use as key in unordered_map
namespace std {
    template<>
    struct hash<glm::ivec3> {
        size_t operator()(const glm::ivec3& v) const {
            size_t h1 = std::hash<int>()(v.x);
            size_t h2 = std::hash<int>()(v.y);
            size_t h3 = std::hash<int>()(v.z);
            return h1 ^ (h2 << 1) ^ (h3 << 2);
        }
    };
}

// --------------------
// Position helpers 
// --------------------

// no static goes here only struct and stuff 

// --------------------
// World primitives
// --------------------

struct Block {
    glm::vec3 pos;
    glm::vec3 size;
    // toYUp THE ONLY CALL OF toYUp, blenderPosToEngine, blenderRotToEngine, convertToEngineSpace, OR ANY OTHER WORLD FLIPPING SHOULD BE IN WORLD.CPP dec 19 2025
    glm::vec3 rotEuler; // from JSON, degrees, Blender space
    // glm::mat3 rot;
    // setting rot as 1.0f for the default to keep things safe 
    glm::mat3 rot = glm::mat3(1.0f);  // <- default identity
    // TEMP: per-face texture indices
    // order: +X, -X, +Y, -Y, +Z, -Z
    // nevermind we do smth else
    // uint8_t tex[6];
    // todo use this feb 4 2026
    // nvm feb 9 2026 we just going to skip slopes bc its stupid and make me sad 
    bool isSlope = false;
    std::string texName;
    // Optional per-face texture names in render order:
    // bottom, top, left, right, front, back. Empty entries fall back to texName.
    std::array<std::string, 6> faceTexName;
};

struct Sphere {
    glm::vec3 pos;
    float radius;
    uint8_t tex; // texture index
};

// --------------------
// Chunking
// --------------------

struct Chunk {
    std::vector<Block*> blocks;
    std::vector<Sphere*> spheres;
};

struct IVec3Hash {
    size_t operator()(const glm::ivec3& v) const noexcept {
        size_t h1 = std::hash<int>{}(v.x);
        size_t h2 = std::hash<int>{}(v.y);
        size_t h3 = std::hash<int>{}(v.z);
        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

struct Plane {
    glm::vec3 point;
    glm::vec3 normal;

    glm::vec3 tangent;   // direction along ramp
    glm::vec3 bitangent; // width direction

    float halfLength;    // along tangent
    float halfWidth;     // along bitangent
};

// --------------------
// Spawn Points
// --------------------

struct SpawnPoint {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    std::string tag;
    int arenaIndex = -1;
    // Stable source identity for inherited meshless GLB spawn nodes. Explorer
    // and per-world overrides address the node through these fields without
    // changing the shared GLB asset.
    std::string nodeName;
    int nodeIndex = -1;
    std::string stableId;
};

// --------------------
// World
// --------------------

struct World {
    World();
    float chunkSize;

    std::vector<Block> blocks;
    std::vector<Sphere> spheres;
    std::unordered_map<glm::ivec3, Chunk, IVec3Hash> chunks;

    std::vector<SpawnPoint> spawnPoints;
    int selectedSpawnIndex = -1;

    WorldRenderHandle renderState;
    WorldCollisionHandle collisionState;

    WorldRenderState& render() { return renderState.get(); }
    const WorldRenderState& render() const { return renderState.get(); }
    WorldCollisionState& collision() { return collisionState.get(); }
    const WorldCollisionState& collision() const { return collisionState.get(); }

    void clear();
    void rebuildChunks();

    void getNearby(
        const glm::vec3& pos,
        std::vector<Block*>& outBlocks,
        std::vector<Sphere*>& outSpheres
    ) const;

    SpawnPoint* pickSpawnPoint(const std::string& tag = "", int arenaIndex = -1);

    std::vector<Plane> planes;

    void finalize();
};
