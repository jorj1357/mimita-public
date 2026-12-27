// C:\important\quiet\n\mimita-public\mimita-public\src\world\world.cpp
// dec 18 2025
/**
 * purpose
 * define chunking functions and world laoding i think
 * for the json conversion
 * it said delete this file and then recreate it ok buddy
 * vibe coder andy
 * dec 19 2025 we are doing z = up like blender, no more converting
 */

// mar 7 2026
// i have a idea that putting block phys mult from config.h in here
// might break things
// but i dont know 
// bc C:\important\quiet\n\mimita-priv-v7\src\physics\movement\physics-collision.cpp
// has a issue right now where i fall thru sometimes

#include "map/map-mesh-types.h"
#include "world.h"
#include "world/world-render.h"
#include "world/world-collision.h"
#include "map/map-glb-authored.h"
#include "physics/chunk-size.h"
#include "physics/config.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

// --------------------
// Helpers
// --------------------

static glm::ivec3 chunkCoord(const glm::vec3& p, float size)
{
    return glm::ivec3(
        (int)floor(p.x / size),
        (int)floor(p.y / size),
        0 // z is up dec 19 2025 
    );
}


static glm::mat3 eulerXYZDegToMat3(const glm::vec3& deg)
{
    glm::vec3 r = glm::radians(deg);

    glm::mat3 Rx = glm::mat3(glm::rotate(glm::mat4(1.0f), r.x, glm::vec3(1,0,0)));
    glm::mat3 Ry = glm::mat3(glm::rotate(glm::mat4(1.0f), r.y, glm::vec3(0,1,0)));
    glm::mat3 Rz = glm::mat3(glm::rotate(glm::mat4(1.0f), r.z, glm::vec3(0,0,1)));

    return Rz * Ry * Rx;
}

// --------------------
// World aspect handles
// --------------------

WorldRenderHandle::WorldRenderHandle()
    : mImpl(std::make_unique<WorldRenderState>()) {}
WorldRenderHandle::~WorldRenderHandle() = default;
WorldRenderHandle::WorldRenderHandle(const WorldRenderHandle& other)
    : mImpl(other.mImpl ? std::make_unique<WorldRenderState>(*other.mImpl) : nullptr) {}
WorldRenderHandle& WorldRenderHandle::operator=(const WorldRenderHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<WorldRenderState>(*other.mImpl) : nullptr;
    return *this;
}
WorldRenderHandle::WorldRenderHandle(WorldRenderHandle&& other) noexcept = default;
WorldRenderHandle& WorldRenderHandle::operator=(WorldRenderHandle&& other) noexcept = default;
WorldRenderState& WorldRenderHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<WorldRenderState>();
    return *mImpl;
}
const WorldRenderState& WorldRenderHandle::emptyState() const
{
    static const WorldRenderState empty;
    return empty;
}

WorldCollisionHandle::WorldCollisionHandle()
    : mImpl(std::make_unique<WorldCollisionState>()) {}
WorldCollisionHandle::~WorldCollisionHandle() = default;
WorldCollisionHandle::WorldCollisionHandle(const WorldCollisionHandle& other)
    : mImpl(other.mImpl ? std::make_unique<WorldCollisionState>(*other.mImpl) : nullptr) {}
WorldCollisionHandle& WorldCollisionHandle::operator=(const WorldCollisionHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<WorldCollisionState>(*other.mImpl) : nullptr;
    return *this;
}
WorldCollisionHandle::WorldCollisionHandle(WorldCollisionHandle&& other) noexcept = default;
WorldCollisionHandle& WorldCollisionHandle::operator=(WorldCollisionHandle&& other) noexcept = default;
WorldCollisionState& WorldCollisionHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<WorldCollisionState>();
    return *mImpl;
}
const WorldCollisionState& WorldCollisionHandle::emptyState() const
{
    static const WorldCollisionState empty;
    return empty;
}

// --------------------
// World methods
// --------------------

World::World()
    : chunkSize(CHUNK_SIZE) {}

void World::rebuildChunks()
{
    chunks.clear();

    for (auto& b : blocks) {

        glm::vec3 half = b.size * 0.5f;

        glm::vec3 minP = b.pos - half;
        glm::vec3 maxP = b.pos + half;

        glm::ivec3 c0 = chunkCoord(minP, chunkSize);
        glm::ivec3 c1 = chunkCoord(maxP, chunkSize);

        for (int x = c0.x; x <= c1.x; x++)
        for (int y = c0.y; y <= c1.y; y++) {
            glm::ivec3 c(x, y, 0);
            chunks[c].blocks.push_back(&b);

        }
    }

    for (auto& s : spheres) {
        glm::ivec3 c = chunkCoord(s.pos, chunkSize);
        chunks[c].spheres.push_back(&s);
    }
}

// dec 19 2025 todo understand why const 
void World::getNearby(
    const glm::vec3& pos,
    std::vector<Block*>& outBlocks,
    std::vector<Sphere*>& outSpheres
) const
{
    outBlocks.clear();
    outSpheres.clear();

    glm::ivec3 base = chunkCoord(pos, chunkSize);

    // z up dec 19 2025 
    for (int x = -1; x <= 1; x++)
    for (int y = -1; y <= 1; y++)
    {
        glm::ivec3 c = base + glm::ivec3(x, y, 0);
        auto it = chunks.find(c);
        if (it == chunks.end()) continue;

        outBlocks.insert(
            outBlocks.end(),
            it->second.blocks.begin(),
            it->second.blocks.end()
        );

        outSpheres.insert(
            outSpheres.end(),
            it->second.spheres.begin(),
            it->second.spheres.end()
        );
    }
    

}

void World::clear()
{
    WorldRenderState& visual = render();
    MapGLBAuthoredState::instance().clear(&visual.mesh);
    blocks.clear();
    spheres.clear();
    chunks.clear();
    planes.clear();
    spawnPoints.clear();
    selectedSpawnIndex = -1;
    visual.authoredGeometryApplied = false;
    visual.authoredObjects.clear();
    visual.authoredGLBBases.clear();
    visual.authoredBaseVertexCount = 0;
    visual.authoredBaseBatchCount = 0;
    visual.mesh = Mesh{};
    visual.skyMesh = Mesh{};
    WorldCollisionState& physics = collision();
    physics.collisionMesh.clear();
    physics.collisionChunks.clear();
    physics.collisionLargeTriangles.clear();
    physics.collisionSubGrids.clear();
    physics.collisionLargeChunks.clear();
    physics.collisionTree.clear();
    physics.streamedCollisionTree.clear();
}

SpawnPoint* World::pickSpawnPoint(const std::string& tag, int arenaIndex)
{
    std::vector<SpawnPoint*> candidates;
    for (auto& sp : spawnPoints) {
        if (!tag.empty() && sp.tag != tag) continue;
        if (arenaIndex >= 0 && sp.arenaIndex != arenaIndex) continue;
        candidates.push_back(&sp);
    }
    if (candidates.empty()) return nullptr;
    return candidates[rand() % candidates.size()];
}

void World::finalize()
{
    for (auto& b : blocks) {
        b.rot = eulerXYZDegToMat3(b.rotEuler);
    }
}
