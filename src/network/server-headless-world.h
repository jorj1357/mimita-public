#pragma once

#include "physics/collision-primitives.h"
#include "network/net_common.h"
#include "network/actor-lifecycle.h"
#include "network/schema/packet-avatar.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-common.h"
#include "network/disagreement-rate-limit.h"
#include "network/ice/ice-agent.h"
#include "network/movement-validation-types.h"
#include "physics/movement/movement-types.h"
#include "entities/avatar-rig.h"
#include "entities/actor-body.h"
#include "combat/weapon-physical-contact.h"
#include "combat/attack-timeline.h"
#include "combat/weapon-quick-hit-state.h"
#include "combat/weapon-spyknife-state.h"
#include "vip/vip-appearance.h"
#include "ragdoll/ragdoll-replication.h"

#include <memory>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

class NpcSystem;
class Npc;
struct World;
struct Player;
struct NavigationAgentProfile;
class RecastNavMeshCandidate;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

namespace MimitaNet {

struct ServerSpawnPoint
{
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    // Node name from the map GLB (e.g. "spawnpoint.CT"). Used to separate
    // team spawn groups; empty when the node name is unknown.
    std::string tag;
};

struct HeadlessIVec3Hash {
    size_t operator()(const glm::ivec3& v) const {
        return std::hash<int>()(v.x) ^ std::hash<int>()(v.y) ^ std::hash<int>()(v.z);
    }
};

// Second-level sub-grid inside each chunk (mirrors client CollisionSubGrid)
struct HeadlessSubGrid
{
    float subSize = 0.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, HeadlessIVec3Hash> cells;
};

struct HeadlessGLBObject
{
    std::string id;
    std::string name;
    int nodeIndex = -1;
    uint32_t solidId = 0;
    glm::vec3 basePosition{0.0f};
    glm::vec3 position{0.0f};
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    std::string materialName;
    size_t triangleFirst = 0;
    size_t triangleCount = 0;
};

struct HeadlessWorld
{
    // Flat authored connected-world tiles share one horizontal support plane.
    // The server resolves it in its fixed movement tick without retaining an
    // unbounded set of generated triangles.
    bool connectedFlatGround = false;
    float connectedFlatGroundZ = 0.0f;
    std::vector<CollisionTriangle> triangles;
    std::vector<uint32_t> solidIds;
    std::vector<uint32_t> destructionBaselineSolidIds;
    std::unordered_map<int, uint32_t> activeDestructibleNodes;
    std::unordered_set<int> rejectedDestructibleNodes;
    uint32_t lastDestructionMatchId = 0;
    uint64_t lastNpcDestructionRevision = 0;
    std::vector<HeadlessGLBObject> glbObjects;
    uint32_t nextSolidId = 1;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    std::vector<ServerSpawnPoint> spawnPoints;
    // Authored spawnpoint entities are appended after the GLB spawn list. Keep
    // the base count so a rebuild removes only the previously appended entries.
    size_t authoredSpawnPointBaseCount = 0;
    bool authoredSpawnPointsApplied = false;

    // Uniform spatial grid for accelerating projectile-triangle queries
    float collisionChunkSize = 6.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, HeadlessIVec3Hash> collisionChunks;
    std::vector<int> collisionLargeTriangles;

    // Second-level sub-grid inside each chunk (mirrors client collisionSubGrids)
    std::unordered_map<glm::ivec3, HeadlessSubGrid, HeadlessIVec3Hash> collisionSubGrids;

    // Pristine GLB triangles and object ranges captured before decimation,
    // static union, and face removal. Authored GLB overrides must be applied to
    // these stable ranges first; the resulting world is then finalized.
    bool rawBaseValid = false;
    std::vector<CollisionTriangle> rawTriangles;
    std::vector<uint32_t> rawSolidIds;
    std::vector<HeadlessGLBObject> rawGlbObjects;
    std::vector<ServerSpawnPoint> rawSpawnPoints;
    glm::vec3 rawBoundsMin{0.0f};
    glm::vec3 rawBoundsMax{0.0f};
    uint32_t rawNextSolidId = 1;
};

} // namespace MimitaNet
