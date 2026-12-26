#pragma once

#include "physics/collision-primitives.h"
#include <vector>
#include <glm/glm.hpp>


struct World;
class Npc;

namespace NpcNavigation {

// Minimum normal.z a surface needs to count as walkable ground rather than a
// wall. Matches the shared physics walkable-slope limit (src/physics/config.h
// MAX_WALKABLE_SLOPE_DOT) so the brain and the body agree on what a ramp is.
constexpr float kWalkableSlopeDot = 0.80f;

// Ray vs a single collision triangle (Moller-Trumbore). Returns true and sets
// outT (> 0.01 and < maxT) when the ray hits. Shared by navigation planners.
bool rayTriangle(const glm::vec3& origin, const glm::vec3& dir,
                 const CollisionTriangle& tri, float maxT, float& outT);

glm::vec3 wallAvoidDirection(const Npc& npc, glm::vec3 desiredDir, const World& world);

glm::vec3 wallAvoidDirection(const Npc& npc, glm::vec3 desiredDir, const World& world, const std::vector<int>& candidates);

bool isStuck(const Npc& npc);

glm::vec3 unstuckDirection(const Npc& npc, unsigned int& rng, const World& world);

glm::vec3 unstuckDirection(const Npc& npc, unsigned int& rng, const World& world, const std::vector<int>& candidates);

// Returns true if there is a climbable wall in front of the NPC.
// If so, outWallNormal is set to the wall direction the NPC should face.
bool isClimbableWall(const Npc& npc, glm::vec3 moveDir, const World& world, glm::vec3& outWallNormal);

bool isClimbableWall(const Npc& npc, glm::vec3 moveDir, const World& world, glm::vec3& outWallNormal, const std::vector<int>& candidates);

// Returns true if there's an obstacle (wall) in the movement direction within checkDist.
bool obstacleInDirection(const Npc& npc, glm::vec3 dir, float checkDist, const World& world);

bool obstacleInDirection(const Npc& npc, glm::vec3 dir, float checkDist, const World& world, const std::vector<int>& candidates);

// True when a LOW obstacle blocks `dir` at leg height but the space above it is
// clear enough for the actor's torso to pass over it (e.g. a leg-high crate or
// ledge). Two horizontal rays are cast ~`probeDist` ahead: one at
// `body.pos.z + lowOffset` (legs) and one at `body.pos.z + highOffset` (torso).
// A hop is warranted when the low ray hits a non-walkable face and the high ray
// does not. A tall wall blocks both, so it is correctly rejected.
bool lowObstacleAhead(const Npc& npc, glm::vec3 dir, const World& world,
                      float probeDist, float lowOffset, float highOffset,
                      const std::vector<int>& candidates);

// Returns a direction toward nearby cover (a position where LOS to threatPos is blocked).
// Returns zero vector if no nearby cover found.
glm::vec3 findCoverDirection(const Npc& npc, glm::vec3 threatPos, const World& world);

// Height of the highest solid floor triangle below `pos` (same x/y, casting
// down up to searchDist, sampling within a horizontal radius). Returns the
// floor's world z, or -1e6f if no floor is found within searchDist. Used by
// the server to pin NPCs onto the ground when the headless collision world
// lets them fall through the floor.
float groundHeightAt(const World& world, const glm::vec3& pos, float searchDist, float radius);

// Highest floor normal under `pos` (same downward ray as groundHeightAt).
// Returns false when no surface is found. `outNormal` is the up-facing
// triangle normal, so callers can tell a walkable floor from a ramp/lip.
bool groundNormalAt(const World& world, const glm::vec3& pos, float searchDist,
                    float radius, glm::vec3& outNormal, float& outZ);

} // namespace NpcNavigation
