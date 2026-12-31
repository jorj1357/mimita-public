// 09 10 2026
/* purpose
* Bounded rolling-horizon navigation for NPCs.
* Builds a small multi-level ground grid around the actor, paths to the goal
* with walk/jump/drop traversal rules (gated by the actor's MovementConfig),
* caches the route, and returns a steering direction + traversal requirements.
* Rule: R-NPC-NAV-01 (bounded, time-sliced open-direction fan).
* Does NOT decide goals, apply combat, or generate physical input.
* Does NOT add a global graph/navmesh (maps here are far too large for this slice).
*/

#include "physics/collision-primitives.h"
#include <nlohmann/json.hpp>
#include "physics/movement/player-movement-state.h"
#include "npc/npc-navigator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <unordered_map>

#include "npc/npc.h"
#include "npc/npc-navigation.h"
#include "npc/npc-navigation-settings.h"
#include "npc/npc-movement-policy.h"
#include "npc/npc-nav-request.h"
#include "npc/npc-nav-graph.h"
#include "npc/npc-difficulty-config.h"
#include "npc/recast-navigation.h"
#include "config/movement-config.h"
#include "gamemode/map-config.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "debug/structured-log.h"
#include "physics/movement/physics-collision.h"
#include "debug/debug-log.h"
#include "perf/perf.h"

namespace {

// Navigation tuning is resolved per NPC from the behavior profile and the
// global fallback. These helpers only read it; they do not own numbers.

bool recastCompareEnabled()
{
    const char* value = std::getenv("MIMITA_NPC_NAV_COMPARE");
    return value && (std::string(value) == "1" || std::string(value) == "true");
}

// Explicit navigation backend selection. Never inferred from gamemode. The
// default is custom; compare keeps the custom route authoritative while
// Recast is observed; recast promotes the Recast/Detour route, with the custom
// planner retained as a bounded fallback.
enum class RecastBackend { Custom, Compare, Recast };

// Backend resolution order: explicit dev override (env) > the actor's behavior
// profile (`navigation_backend`) > the legacy compare env > custom. The profile
// is the durable, general configuration; the env var is a development override.
RecastBackend recastBackendMode(const std::string& profileBackend)
{
    const char* value = std::getenv("MIMITA_NPC_NAV_BACKEND");
    if (value) {
        const std::string v(value);
        if (v == "recast") return RecastBackend::Recast;
        if (v == "compare") return RecastBackend::Compare;
        if (v == "custom") return RecastBackend::Custom;
    }
    if (profileBackend == "recast") return RecastBackend::Recast;
    if (profileBackend == "compare") return RecastBackend::Compare;
    if (profileBackend == "custom") return RecastBackend::Custom;
    return recastCompareEnabled() ? RecastBackend::Compare : RecastBackend::Custom;
}
constexpr float kWalkableNormalZ = NpcNavigation::kWalkableSlopeDot;

// One standable surface node in the flattened A* graph. Multiple nodes may
// share a cell (stacked floors); a node connects only to adjacent cells.
struct PlanSurfaceNode
{
    NavigationSurface surface;
    int gx = 0;
    int gy = 0;
    float g = 1e18f;
    float f = 1e18f;
    int parent = -1;
    bool closed = false;
    bool gap = false;   // edge from parent crosses a gap (needs a dash)
    NavCapability capability = NavCapability::Walk;
    // Ladder edge: the walk from the parent reaches this node through a ladder
    // climb waypoint at the authored ladder's center/top-exit height.
    bool viaLadder = false;
    glm::vec3 ladderClimbPoint{0.0f};
    std::string ladderId;
};

struct LadderLink
{
    int to = -1;
    glm::vec3 climbPoint{0.0f};
    std::string ladderId;
    float cost = 0.0f;
};

const char* goalKindName(NpcGoalKind kind)
{
    switch (kind) {
        case NpcGoalKind::ReachPosition:     return "reach";
        case NpcGoalKind::FollowActor:       return "pursue";
        case NpcGoalKind::MaintainDistance:  return "maintain";
        case NpcGoalKind::FleeActor:         return "flee";
        case NpcGoalKind::ReachLineOfSight:  return "los";
        case NpcGoalKind::Explore:           return "explore";
        case NpcGoalKind::None:              return "none";
    }
    return "none";
}

float horizontalDistance(const glm::vec3& a, const glm::vec3& b)
{
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

bool npcArrivedAtGoal3DImpl(const glm::vec3& pos, const glm::vec3& goal,
                            float planarTolerance, float verticalTolerance)
{
    return horizontalDistance(pos, goal) <= std::max(0.0f, planarTolerance) &&
           std::fabs(goal.z - pos.z) <= std::max(0.0f, verticalTolerance);
}

// Gather every walkable surface in the vertical column at (x,y). Unlike a
// single highest-floor probe this keeps stacked floors so multi-level spaces
// path correctly. A surface is dropped when its headroom is below the actor
// height (a low ceiling, or a floor stacked too close above it).
void gatherColumnSurfaces(const World& world, const std::vector<int>& candidates,
                          float x, float y, float fromZ, float depth,
                          float walkableDot, float npcHeight,
                          int maxSurfacesPerColumn,
                          std::vector<NavigationSurface>& out)
{
    out.clear();
    const glm::vec3 origin(x, y, fromZ);
    const glm::vec3 down(0.0f, 0.0f, -1.0f);
    const auto& tris = world.collision().collisionMesh.triangles;
    for (int ti : candidates) {
        if (ti < 0 || ti >= (int)tris.size()) continue;
        const CollisionTriangle& tri = tris[ti];
        const glm::vec3 surfaceNormal = tri.normal.z < 0.0f ? -tri.normal : tri.normal;
        if (surfaceNormal.z < walkableDot) continue;
        float t = 0.0f;
        if (!NpcNavigation::rayTriangle(origin, down, tri, depth, t)) continue;
        const float z = fromZ - t;
        bool duplicate = false;
        for (const auto& s : out)
            if (std::fabs(s.height - z) <= 0.05f) { duplicate = true; break; }
        if (duplicate) continue;
        NavigationSurface s;
        s.position = glm::vec3(x, y, z);
        s.normal = surfaceNormal;
        s.height = z;
        s.kind = classifySurface(surfaceNormal, walkableDot);
        s.walkable = true;
        out.push_back(s);
    }
    std::sort(out.begin(), out.end(),
              [](const NavigationSurface& a, const NavigationSurface& b) {
                  return a.height > b.height;
              });
    if ((int)out.size() > maxSurfacesPerColumn)
        out.resize(maxSurfacesPerColumn);

    const glm::vec3 up(0.0f, 0.0f, 1.0f);
    out.erase(std::remove_if(out.begin(), out.end(), [&](const NavigationSurface& s) {
        const glm::vec3 o(s.position.x, s.position.y, s.height + 0.1f);
        for (int ti : candidates) {
            if (ti < 0 || ti >= (int)tris.size()) continue;
            float t = 0.0f;
            if (NpcNavigation::rayTriangle(o, up, tris[ti], npcHeight, t))
                return true;
        }
        return false;
    }), out.end());
}

// Horizontal clearance from A to B at height `z`. Walkable faces are terrain,
// not obstacles; only steep faces block. Three offset rays approximate the
// actor's width so a narrow slot between cells is rejected.
bool segmentClear(const World& world, const std::vector<int>& candidates,
                  const glm::vec3& a, const glm::vec3& b, float z,
                  float walkableDot, float radius)
{
    glm::vec3 dir(b.x - a.x, b.y - a.y, 0.0f);
    const float dist = glm::length(dir);
    if (dist < 0.001f) return true;
    dir /= dist;
    const glm::vec3 perp(-dir.y, dir.x, 0.0f);
    const float offsets[3] = {0.0f, radius * 0.7f, -radius * 0.7f};
    const auto& tris = world.collision().collisionMesh.triangles;
    for (float off : offsets) {
        const glm::vec3 o = glm::vec3(a.x, a.y, z) + perp * off;
        for (int ti : candidates) {
            if (ti < 0 || ti >= (int)tris.size()) continue;
            const CollisionTriangle& tri = tris[ti];
            if (tri.normal.z >= walkableDot) continue;
            float t = 0.0f;
            if (NpcNavigation::rayTriangle(o, dir, tri, dist + 0.2f, t))
                return false;
        }
    }
    return true;
}

// Per-fixed-tick planning budget. The window advances with the NPC simulation
// tick, so one expensive actor cannot consume the whole second and every tick
// gets a fair chance to plan.
thread_local uint32_t gPlanBudgetTick = std::numeric_limits<uint32_t>::max();
thread_local double gPlanBudgetUsedMs = 0.0;

bool consumePlanToken(uint32_t tick, float budgetMs, float reserveMs)
{
    if (tick != gPlanBudgetTick) {
        gPlanBudgetTick = tick;
        gPlanBudgetUsedMs = 0.0;
    }
    if (gPlanBudgetUsedMs >= budgetMs)
        return false;
    gPlanBudgetUsedMs += reserveMs;
    return true;
}

void recordPlanCost(uint32_t tick, double milliseconds, float reserveMs)
{
    if (tick != gPlanBudgetTick)
        return;
    gPlanBudgetUsedMs += std::max(0.0, milliseconds - reserveMs);
}

// Pick the nearby direction with the most usable room when the direct line is
// blocked, so a policy actor turns instead of pushing into the wall. The scorer
// measures openness at several distances and uses continuity with the requested
// direction as a tiebreak, so it no longer deterministically picks "left".
glm::vec3 bestTurnDirection(const Npc& npc, glm::vec3 dir, const World& world)
{
    glm::vec3 d(dir.x, dir.y, 0.0f);
    if (glm::length(d) < 0.001f) return glm::vec3(0.0f);
    d = glm::normalize(d);
    const glm::vec3 left(-d.y, d.x, 0.0f);
    const glm::vec3 right = -left;
    const glm::vec3 back = -d;
    // The "turn" contract for a blocked direct route must not retain a forward
    // component into the blocking face, so only lateral and backward candidates
    // are considered (no forward diagonals).
    const glm::vec3 candidates[] = {
        left, right,
        glm::normalize(left + back), glm::normalize(right + back), // back diagonals
        back
    };
    auto openness = [&](const glm::vec3& probe) -> float {
        if (glm::length(probe) < 0.001f) return -1.0f;
        float best = 0.0f;
        for (float dist : {1.5f, 3.0f, 5.0f, 8.0f}) {
            if (NpcNavigation::obstacleInDirection(npc, probe, dist, world))
                break;
            best = dist;
        }
        return best;
    };
    glm::vec3 bestDir{0.0f};
    float bestScore = -1e9f;
    const float sidePref = (npc.id % 2u == 0u) ? 1.0f : -1.0f;
    for (const glm::vec3& c : candidates) {
        if (glm::length(c) < 0.001f) continue;
        const float open = openness(c);
        if (open <= 0.0f) continue;
        const glm::vec3 cn = glm::normalize(c);
        const float continuity = glm::dot(cn, d);
        // Break the left/right symmetry per actor so squad members pick
        // different sides of a corner.
        const float sideBias = sidePref * glm::dot(cn, left) *
            NpcDifficultyConfig::instance().settings().turnSideBias;
        const float score = open * 2.0f + continuity + sideBias;
        if (score > bestScore) { bestScore = score; bestDir = cn; }
    }
    return bestDir;
}

// Surface A* over the local window. Each cell may hold several stacked
// surfaces; neighbors connect only across adjacent cells and only when the
// space between them is clear, so a wall never becomes a straight route.
// Returns false when no route exists.
// Goal-directed intermediate climb target. When the destination is higher than
// a jump plus a dash-jump can reach and no route exists, look for a nearby
// walkable surface that is both reachable (a jump or a jump-plus-dash) and
// higher than the actor, closer to the goal height. Returning a point lets the
// caller plan to it; arriving there re-plans from a higher origin, so a long
// climb becomes a chain of bounded steps with no new persistent state.
bool findClimbStep(const Npc& npc, const glm::vec3& goal, const World& world,
                   const NpcNavigationSettings& settings,
                   const MovementConfig& movement, const NpcSystem* system,
                   glm::vec3& outStep, bool& outActorBounce)
{
    outActorBounce = false;
    const auto& nav = npc.behavior.techniques.navigation;
    const float rise = goal.z - npc.body.pos.z;
    const float jumpReach = npcMaxJumpHeight(movement) + nav.maxClimbStepRiseM;
    if (rise <= jumpReach + 0.5f)
        return false;  // ordinary routing and jumps already cover this goal
    const glm::vec3 origin = npc.body.pos;
    const float radius = std::clamp(settings.searchRadius, 6.0f, 20.0f);
    const float c = nav.cellSizeM;
    const float walkableDot = settings.maxWalkableSlopeDot > 0.0f
        ? settings.maxWalkableSlopeDot : kWalkableNormalZ;
    const Capsule cap = npc.body.getCapsule();
    const float npcHeight = std::max(
        1.0f, (cap.b.z - cap.a.z) + 2.0f * cap.r);

    AABB win;
    win.min = glm::vec3(origin.x - radius, origin.y - radius, origin.z - 1.0f);
    win.max = glm::vec3(origin.x + radius, origin.y + radius,
                        std::min(goal.z, origin.z + 24.0f) + 2.0f);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, win, 0.0f, candidates, "npcClimbStep");

    const float fromZ = std::min(goal.z, origin.z + 24.0f) + 1.5f;
    const float depth = fromZ - (origin.z - 1.0f);
    std::vector<NavigationSurface> column;
    float bestScore = 1e18f;
    bool found = false;
    for (int gy = -4; gy <= 4; ++gy) {
        for (int gx = -4; gx <= 4; ++gx) {
            if (gx == 0 && gy == 0) continue;
            const float x = origin.x + gx * c * 1.5f;
            const float y = origin.y + gy * c * 1.5f;
            gatherColumnSurfaces(world, candidates, x, y, fromZ, depth,
                                 walkableDot, npcHeight,
                                 nav.maxSurfacesPerColumn, column);
            for (const NavigationSurface& s : column) {
                const float h = s.position.z;
                // Must need at least a jump to leave the current surface and
                // must be strictly closer to the goal height.
                if (h <= origin.z + npcMaxJumpHeight(movement) + 0.05f) continue;
                if (h >= goal.z - 0.5f) continue;
                const float planar = glm::length(glm::vec2(x - origin.x,
                                                           y - origin.y));
                if (planar < 1.5f || planar > radius) continue;
                const float score =
                    planar * 0.5f + std::fabs(goal.z - h) * 0.25f +
                    glm::length(glm::vec2(x - goal.x, y - goal.y)) * 0.25f;
                if (score < bestScore) {
                    bestScore = score;
                    outStep = s.position;
                    found = true;
                }
            }
        }
    }

    // Actor bounce: no world surface helped, so look for a living teammate whose
    // head is both above a standing jump and closer to the goal height. Landing
    // on a teammate uses the existing flat-top actor support, so the actor gains
    // height without a rocket and can continue the climb from there. Only
    // teammates are considered, and only when the world scan found nothing.
    if (!found && system) {
        const float singleJump = npcMaxJumpHeight(movement);
        for (const Npc& other : system->all()) {
            if (&other == &npc) continue;
            if (other.body.dead || other.body.currentHp <= 0) continue;
            if (other.body.matchTeam != npc.body.matchTeam) continue;
            const Capsule otherCapsule = other.body.getCapsule();
            const float headZ = std::max(otherCapsule.a.z, otherCapsule.b.z) +
                                otherCapsule.r;
            if (headZ <= origin.z + singleJump + 0.05f) continue;
            if (headZ >= goal.z - 0.5f) continue;
            const float planar = glm::length(
                glm::vec2(other.body.pos.x - origin.x,
                          other.body.pos.y - origin.y));
            if (planar < 0.5f || planar > radius) continue;
            const float score =
                planar * 0.5f + std::fabs(goal.z - headZ) * 0.25f;
            if (score < bestScore) {
                bestScore = score;
                outStep = glm::vec3(other.body.pos.x, other.body.pos.y, headZ);
                outActorBounce = true;
                found = true;
            }
        }
    }
    return found;
}

// Goal-directed downward step. When the goal is lower and no planned route ends
// on its level, route to the highest reachable lower surface toward the goal.
// Arriving re-plans from the lower origin, so a long descent is a chain of
// bounded drops instead of walking at the wrong height.
bool findDropStep(const Npc& npc, const glm::vec3& goal, const World& world,
                  const NpcNavigationSettings& settings,
                  glm::vec3& outStep)
{
    const auto& nav = npc.behavior.techniques.navigation;
    const auto& traversal = npc.behavior.techniques.traversal;
    const float drop = npc.body.pos.z - goal.z;
    if (drop <= traversal.dropThresholdM)
        return false;

    const glm::vec3 origin = npc.body.pos;
    const float radius = std::clamp(nav.verticalStepSearchRadiusM,
                                    6.0f, 30.0f);
    const float c = nav.cellSizeM;
    const float walkableDot = settings.maxWalkableSlopeDot > 0.0f
        ? settings.maxWalkableSlopeDot : kWalkableNormalZ;
    const Capsule cap = npc.body.getCapsule();
    const float npcHeight = std::max(
        1.0f, (cap.b.z - cap.a.z) + 2.0f * cap.r);

    const float fromZ = origin.z + 1.0f;
    const float depth = std::min(drop, nav.maxDropStepM) + 2.0f;
    AABB win;
    win.min = glm::vec3(origin.x - radius, origin.y - radius,
                        fromZ - depth);
    win.max = glm::vec3(origin.x + radius, origin.y + radius, fromZ);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, win, 0.0f, candidates, "npcDropStep");

    std::vector<NavigationSurface> column;
    float bestScore = 1e18f;
    bool found = false;
    for (int gy = -4; gy <= 4; ++gy) {
        for (int gx = -4; gx <= 4; ++gx) {
            if (gx == 0 && gy == 0) continue;
            const float x = origin.x + gx * c * 1.5f;
            const float y = origin.y + gy * c * 1.5f;
            gatherColumnSurfaces(world, candidates, x, y, fromZ, depth,
                                 walkableDot, npcHeight,
                                 nav.maxSurfacesPerColumn, column);
            for (const NavigationSurface& s : column) {
                const float h = s.position.z;
                if (h >= origin.z - 0.5f) continue;
                if (h <= goal.z + 0.5f) continue;
                if (origin.z - h > nav.maxDropStepM) continue;
                const float planar = glm::length(glm::vec2(
                    x - origin.x, y - origin.y));
                if (planar < 1.5f || planar > radius) continue;
                const float score =
                    planar * 0.5f + std::fabs(goal.z - h) * 0.25f +
                    glm::length(glm::vec2(x - goal.x, y - goal.y)) * 0.25f;
                if (score < bestScore) {
                    bestScore = score;
                    outStep = s.position;
                    found = true;
                }
            }
        }
    }
    return found;
}

bool planLocalPath(const Npc& npc, const glm::vec3& goalPos, const World& world,
                   const MovementConfig& movement, const NpcNavigationSettings& settings,
                   const NpcMovementPolicy* policy,
                   std::vector<glm::vec3>& outPoints, std::vector<uint8_t>& outGaps,
                   std::vector<uint8_t>& outCaps, std::string* outLadderId = nullptr)
{
    if (outLadderId) outLadderId->clear();
    const auto& nav = npc.behavior.techniques.navigation;
    const float c = nav.cellSizeM;
    const float halfExtent = std::clamp(settings.searchRadius, 6.0f, 20.0f);
    const int half = std::max(2, (int)std::floor(halfExtent / c));
    const int N = 2 * half + 1;
    const float ox = std::floor(npc.body.pos.x / c) * c;
    const float oy = std::floor(npc.body.pos.y / c) * c;

    // Bound the whole plan (grid build + A*), not only the A* loop. The grid
    // build was the unbounded part that produced 16-19 ms navigator spikes.
    const auto planStart = std::chrono::steady_clock::now();
    constexpr float kPlanBudgetMs = 2.0f;
    const auto planDeadline = planStart + std::chrono::milliseconds(
        static_cast<int>(kPlanBudgetMs));
    const int maxPlanExpansions = nav.maxPlanExpansions;
    int planExpansions = 0;
    bool planBudgetExceeded = false;
    auto planBudgetOk = [&]() {
        if (planBudgetExceeded)
            return false;
        if (std::chrono::steady_clock::now() > planDeadline ||
            planExpansions > maxPlanExpansions) {
            planBudgetExceeded = true;
            return false;
        }
        return true;
    };

    const float walkableDot = settings.maxWalkableSlopeDot > 0.0f
        ? settings.maxWalkableSlopeDot : kWalkableNormalZ;
    const float stepUp = settings.maxStepHeight;
    const float jump = npcMaxJumpHeight(movement);
    const bool navJumps = settings.allowNavigationJumps &&
        (policy == nullptr || npcPolicyAllowsJump(*policy, NpcJumpReason::Navigation));
    MovementCapabilities caps;
    caps.canClimb = settings.allowLadders;

    AABB win;
    win.min = glm::vec3(ox - half * c - c, oy - half * c - c,
                        npc.body.pos.z - nav.probeDepthM);
    win.max = glm::vec3(ox + half * c + c, oy + half * c + c,
                        npc.body.pos.z + nav.upProbeM);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, win, 0.0f, candidates, "npcNavPlan");

    const Capsule cap = npc.body.getCapsule();
    const float npcRadius = std::max(0.1f, cap.r);
    const float npcHeight = std::max(1.0f, (cap.b.z - cap.a.z) + 2.0f * cap.r);

    std::vector<PlanSurfaceNode> nodes;
    std::vector<std::vector<int>> cellNodes((size_t)N * N);
    std::vector<NavigationSurface> column;
    const float fromZ = npc.body.pos.z + nav.upProbeM;
    const float depth = nav.probeDepthM + nav.upProbeM;
    for (int gy = 0; gy < N && !planBudgetExceeded; ++gy) {
        for (int gx = 0; gx < N; ++gx) {
            const float x = ox + (gx - half) * c;
            const float y = oy + (gy - half) * c;
            gatherColumnSurfaces(world, candidates, x, y, fromZ, depth,
                                 walkableDot, npcHeight,
                                 nav.maxSurfacesPerColumn, column);
            const int cell = gy * N + gx;
            for (const NavigationSurface& s : column) {
                PlanSurfaceNode node;
                node.surface = s;
                node.gx = gx;
                node.gy = gy;
                cellNodes[cell].push_back((int)nodes.size());
                nodes.push_back(node);
            }
            if ((gx & 7) == 7 && !planBudgetOk()) {
                planBudgetExceeded = true;
                break;
            }
        }
        if (!planBudgetOk())
            planBudgetExceeded = true;
    }

    auto nearestSurface = [&](const glm::vec3& p) {
        int best = -1;
        float bestD = 1e18f;
        for (int i = 0; i < (int)nodes.size(); ++i) {
            const glm::vec3 d = nodes[i].surface.position - p;
            const float dd = glm::dot(d, d);
            if (dd < bestD) { bestD = dd; best = i; }
        }
        return best;
    };

    const int start = nearestSurface(npc.body.pos);
    const int goalNode = nearestSurface(goalPos);
    if (start < 0 || goalNode < 0)
        return false;

    auto hCost = [&](int i) {
        return horizontalDistance(nodes[i].surface.position, goalPos);
    };

    std::vector<int> open;
    open.push_back(start);

    const float walkTan = std::sqrt(std::max(0.0f, 1.0f - walkableDot * walkableDot)) /
                          std::max(0.05f, walkableDot);

    auto tryConnect = [&](int from, int to, bool gap, float planar, float extraCost) {
        if (!planBudgetOk()) return;
        if (from < 0 || to < 0 || from == to || nodes[to].closed) return;
        const NavigationSurface& a = nodes[from].surface;
        const NavigationSurface& b = nodes[to].surface;
        const float dz = b.height - a.height;
        if (dz > jump) return;                                   // unreachable rise
        if (dz < -0.05f && !caps.canDrop) return;                // no drop capability
        // A continuous walkable ramp must be walked even when the per-cell rise
        // exceeds the step height; only a sharp step/wall needs a jump. Without
        // this a jump_style:"never" actor could not use a ramp at all.
        const float slopeTan = planar > 0.01f ? std::fabs(dz) / planar : 1e9f;
        const bool rampWalk = (a.kind == NavSurfaceKind::Ramp || b.kind == NavSurfaceKind::Ramp) &&
                              slopeTan <= walkTan;
        const bool needJump = (dz > stepUp) && !rampWalk;
        if (needJump && (!navJumps || !caps.canJump)) return;    // policy/skill gate

        if (gap) {
            // A dash over a void is rejected only by a center-line obstacle, so
            // side geometry the capsule can legitimately pass between is kept.
            const float maxZ = std::max(a.height, b.height);
            if (!segmentClear(world, candidates, a.position, b.position,
                              maxZ + 0.6f, walkableDot, 0.0f)) return;
        } else {
            const float baseZ = std::max(a.height, b.height) + 0.15f;
            if (!segmentClear(world, candidates, a.position, b.position,
                              baseZ, walkableDot, npcRadius)) return;
            // A jump link must have open space at the landing height so the
            // actor never launches straight into a vertical wall face.
            if (needJump && !settings.allowWallJump) {
                if (!segmentClear(world, candidates, a.position, b.position,
                                  b.height + 0.25f, walkableDot, npcRadius)) return;
            }
        }

        const NavCapability capKind = needJump ? NavCapability::Jump
            : (dz < -0.05f ? NavCapability::Drop : NavCapability::Walk);
        const float ng = nodes[from].g + extraCost + (needJump ? 0.8f : 0.0f);
        if (ng < nodes[to].g) {
            nodes[to].g = ng;
            nodes[to].parent = from;
            nodes[to].f = ng + hCost(to);
            nodes[to].gap = gap;
            nodes[to].capability = capKind;
            open.push_back(to);
        }
    };

    // Authored ladder links from a floor surface near the ladder bottom to a
    // top surface at the ladder top, only when the actor's traversal profile
    // allows ladders. The climb waypoint sits on the ladder center/plane at
    // the top-exit height so steering stays inside the ladder frame while the
    // shared movement kernel owns attach/climb/detach.
    std::unordered_map<int, std::vector<LadderLink>> ladderLinks;
    if (caps.canClimb) {
        const auto& blocks = MapConfigRegistry::instance().blocks();
        for (const AuthoredBlock& block : blocks) {
            if (block.shape != "ladder" || !block.enabled) continue;
            const float width = std::max(0.1f, block.size.x);
            const float thickness = std::max(0.05f, block.size.y);
            const float bottomZ = block.position.z -
                std::max(0.1f, block.size.z) * 0.5f;
            const float topZ = block.position.z +
                std::max(0.1f, block.size.z) * 0.5f;
            const float yaw = glm::radians(block.rotationEuler.z);
            const float cy = std::cos(yaw), sy = std::sin(yaw);
            std::vector<int> bottoms, tops;
            for (int i = 0; i < (int)nodes.size(); ++i) {
                const glm::vec3& p = nodes[i].surface.position;
                const float dx = p.x - block.position.x;
                const float dy = p.y - block.position.y;
                const float localX = dx * cy + dy * sy;
                const float localY = -dx * sy + dy * cy;
                if (std::fabs(localX) > width * 0.5f + 1.5f) continue;
                if (std::fabs(localY) > thickness * 0.5f + 3.2f) continue;
                if (std::fabs(p.z - bottomZ) <= 0.6f &&
                    std::fabs(localY) >= 0.25f)
                    bottoms.push_back(i);
                if (std::fabs(p.z - topZ) <= 0.6f)
                    tops.push_back(i);
            }
            if (bottoms.empty() || tops.empty()) continue;
            const glm::vec3 climbPoint(block.position.x, block.position.y,
                                       topZ + 1.75f + 0.12f);
            const float cost = std::max(1.0f, topZ - bottomZ) + 2.0f;
            for (int bi : bottoms) {
                const glm::vec3& pb = nodes[bi].surface.position;
                const float bdx = pb.x - block.position.x;
                const float bdy = pb.y - block.position.y;
                const float bLocalY = -bdx * sy + bdy * cy;
                const float bSide = bLocalY >= 0.0f ? 1.0f : -1.0f;
                for (int ti : tops) {
                    if (ti == bi) continue;
                    const glm::vec3& pt = nodes[ti].surface.position;
                    const float tdx = pt.x - block.position.x;
                    const float tdy = pt.y - block.position.y;
                    const float tLocalY = -tdx * sy + tdy * cy;
                    // Top landing is normally on the inward side across the
                    // ladder plane (the platform behind the ladder); reject
                    // same-side overhang nodes that would cross back through
                    // the wall.
                    if (tLocalY * bSide > thickness * 0.5f + 0.2f) continue;
                    ladderLinks[bi].push_back({ti, climbPoint, block.id, cost});
                }
            }
        }
    }

    nodes[start].g = 0.0f;
    nodes[start].f = hCost(start);

    static const int DX[8] = {1,-1,0,0, 1,1,-1,-1};
    static const int DY[8] = {0,0,1,-1, 1,-1,1,-1};

    while (!open.empty()) {
        ++planExpansions;
        if (!planBudgetOk())
            break;
        int bi = 0;
        for (int i = 1; i < (int)open.size(); ++i)
            if (nodes[open[i]].f < nodes[open[bi]].f) bi = i;
        const int cur = open[bi];
        open.erase(open.begin() + bi);
        if (nodes[cur].closed) continue;
        nodes[cur].closed = true;
        if (cur == goalNode) break;

        const int cx = nodes[cur].gx, cy = nodes[cur].gy;
        for (int d = 0; d < 8; ++d) {
            const int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            const int ncell = ny * N + nx;
            if (cellNodes[ncell].empty()) continue;
            // Do not cut diagonal corners through empty cells.
            if (DX[d] != 0 && DY[d] != 0) {
                if (cellNodes[cy * N + nx].empty() || cellNodes[ny * N + cx].empty())
                    continue;
            }
            const float planar = (DX[d] != 0 && DY[d] != 0) ? c * 1.4142f : c;
            for (int nb : cellNodes[ncell])
                tryConnect(cur, nb, false, planar, planar);
        }

        // Gap edges: a dash crosses one empty cell to a surface two cells away.
        if (movement.dashEnabled && jump > 0.0f) {
            static const int GX[4] = {1, -1, 0, 0};
            static const int GY[4] = {0, 0, 1, -1};
            for (int gd = 0; gd < 4; ++gd) {
                const int mx = cx + GX[gd], my = cy + GY[gd];
                const int fx = cx + 2 * GX[gd], fy = cy + 2 * GY[gd];
                if (fx < 0 || fy < 0 || fx >= N || fy >= N) continue;
                if (!cellNodes[my * N + mx].empty() || cellNodes[fy * N + fx].empty())
                    continue;
                for (int nb : cellNodes[fy * N + fx])
                    tryConnect(cur, nb, true, 2.0f * c, 2.0f * c + 2.5f);
            }
        }

        // Ladder links from a bottom surface node to a top surface node.
        auto ladderIt = ladderLinks.find(cur);
        if (ladderIt != ladderLinks.end()) {
            for (const LadderLink& link : ladderIt->second) {
                if (!planBudgetOk()) break;
                const int to = link.to;
                if (to < 0 || to >= (int)nodes.size() || nodes[to].closed)
                    continue;
                const float ng = nodes[cur].g + link.cost;
                if (ng < nodes[to].g) {
                    nodes[to].g = ng;
                    nodes[to].parent = cur;
                    nodes[to].f = ng + hCost(to);
                    nodes[to].gap = false;
                    nodes[to].capability = NavCapability::Ladder;
                    nodes[to].viaLadder = true;
                    nodes[to].ladderClimbPoint = link.climbPoint;
                    nodes[to].ladderId = link.ladderId;
                    open.push_back(to);
                }
            }
        }
    }

    if (planBudgetExceeded) {
        const auto elapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - planStart).count();
        static thread_local uint64_t lastBudgetLogMs = 0;
        const uint64_t nowMs = (uint64_t)std::chrono::duration_cast<
            std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (nowMs - lastBudgetLogMs >= 1000) {
            lastBudgetLogMs = nowMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.budget-exhausted", std::to_string(npc.id),
                "npc path planning exceeded its bounded budget",
                (uint32_t)(npc.sensors.time * 60.0f),
                nlohmann::json{{"actor", npc.id},
                               {"expansions", planExpansions},
                               {"nodes", nodes.size()},
                               {"candidates", candidates.size()},
                               {"elapsed_ms", elapsedMs},
                               {"deadline_ms", kPlanBudgetMs},
                               {"max_expansions", maxPlanExpansions},
                               {"grid", N}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return false;
    }

    if (nodes[goalNode].g >= 1e17f)
        return false;

    outPoints.clear();
    outGaps.clear();
    outCaps.clear();
    if (start == goalNode) {
        outPoints.push_back(goalPos);
        outGaps.push_back(0);
        outCaps.push_back((uint8_t)NavCapability::Walk);
        return true;
    }
    std::vector<int> idx;
    for (int cur = goalNode; cur != -1; cur = nodes[cur].parent)
        idx.push_back(cur);
    std::reverse(idx.begin(), idx.end());
    for (size_t i = 1; i < idx.size(); ++i) {
        const PlanSurfaceNode& n = nodes[idx[i]];
        if (n.viaLadder && n.capability == NavCapability::Ladder) {
            outPoints.push_back(n.ladderClimbPoint);
            outGaps.push_back(0);
            outCaps.push_back((uint8_t)NavCapability::Ladder);
            if (outLadderId && outLadderId->empty())
                *outLadderId = n.ladderId;
            outPoints.push_back(n.surface.position);
            outGaps.push_back(0);
            outCaps.push_back((uint8_t)NavCapability::Walk);
        } else {
            outPoints.push_back(n.surface.position);
            outGaps.push_back(n.gap ? 1 : 0);
            outCaps.push_back((uint8_t)n.capability);
        }
    }
    if (outPoints.empty()) {
        outPoints.push_back(goalPos);
        outGaps.push_back(0);
        outCaps.push_back((uint8_t)NavCapability::Walk);
    }
    return true;
}

} // anonymous namespace

float npcMaxJumpHeight(const MovementConfig& m)
{
    const float g = std::fabs(m.gravityZ);
    if (m.jumpVerticalSpeed <= 0.0f || g <= 0.01f)
        return 0.0f;
    return (m.jumpVerticalSpeed * m.jumpVerticalSpeed) / (2.0f * g);
}

void NpcNavigator::pushVisited(const glm::vec3& pos, float now)
{
    recentVisited[recentVisitedHead] = {pos, now};
    recentVisitedHead = (recentVisitedHead + 1) % kRecentMax;
    if (recentVisitedCount < kRecentMax)
        ++recentVisitedCount;
}

void NpcNavigator::pushBlocked(const glm::vec3& pos, float now)
{
    recentBlocked[recentBlockedHead] = {pos, now};
    recentBlockedHead = (recentBlockedHead + 1) % kRecentMax;
    if (recentBlockedCount < kRecentMax)
        ++recentBlockedCount;
}

// Choose a reachable far travel target for an Explore goal. The candidate must
// land on a real floor inside the map bounds with a clear ray from the actor.
// The heading fans out in 30-degree steps and falls back to shorter distances.
// This replaces the old unvalidated body.pos + dir*travel point that often lay
// inside a wall or off the map, which made routes end short (dest_projection_m
// ~10 m) and actors stall.
static bool findReachableTravelPoint(const Npc& npc, const World& world,
                                     const glm::vec3& wantDir, float travel,
                                     glm::vec3& out)
{
    const glm::vec3 bmin = world.collision().collisionMesh.boundsMin;
    const glm::vec3 bmax = world.collision().collisionMesh.boundsMax;
    const bool haveBounds = bmin.x < bmax.x && bmin.y < bmax.y;
    const float margin = 2.0f;
    const float distances[3] = {travel, travel * 0.5f, travel * 0.25f};
    for (float dist : distances) {
        if (dist < 4.0f) continue;
        for (int i = 0; i < 12; ++i) {
            float angleDeg = 0.0f;
            if (i > 0) {
                const int mag = 30 * ((i + 1) / 2);
                angleDeg = (i % 2 == 1 ? 1.0f : -1.0f) * static_cast<float>(mag);
            }
            const float rad = glm::radians(angleDeg);
            const float c = std::cos(rad), s = std::sin(rad);
            glm::vec3 dir(c * wantDir.x - s * wantDir.y,
                          s * wantDir.x + c * wantDir.y, 0.0f);
            if (glm::length(dir) < 0.001f) continue;
            dir = glm::normalize(dir);
            glm::vec3 p = npc.body.pos + dir * dist;
            if (haveBounds) {
                p.x = std::clamp(p.x, bmin.x + margin, bmax.x - margin);
                p.y = std::clamp(p.y, bmin.y + margin, bmax.y - margin);
            }
            const float floorZ =
                NpcNavigation::groundHeightAt(world, p, 12.0f, 1.5f);
            if (floorZ < -1.0e5f) continue;
            if (std::fabs(floorZ - npc.body.pos.z) > 30.0f) continue;
            if (NpcNavigation::obstacleInDirection(npc, dir, dist, world))
                continue;
            p.z = floorZ;
            out = p;
            return true;
        }
    }
    return false;
}

glm::vec3 NpcNavigator::resolveExploreTarget(const Npc& npc, const World& world,
                                             const glm::vec3& hintPoint,
                                             const MovementCommitmentSettings& settings,
                                             float dt)
{
    const glm::vec3 toHint(hintPoint.x - npc.body.pos.x, hintPoint.y - npc.body.pos.y, 0.0f);
    const float hintLen = glm::length(toHint);
    glm::vec3 wantDir = hintLen > 0.001f ? toHint / hintLen : glm::vec3(0.0f);
    if (glm::length(wantDir) < 0.001f) {
        wantDir = glm::length(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f)) > 0.001f
            ? glm::normalize(glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f))
            : glm::vec3(1.0f, 0.0f, 0.0f);
    }
    const float travel = std::max(15.0f, settings.travelTargetDistanceMeters);
    const float reached = std::max(2.0f, settings.travelTargetReachedMeters);
    const float hold = std::max(2.0f, settings.travelTargetHoldSeconds);
    const float minProgress = std::max(0.5f, settings.travelTargetMinProgressMeters);

    bool valid = hasTravelTarget;
    if (valid) {
        const float remaining = horizontalDistance(npc.body.pos, travelTarget);
        travelTargetTimer += dt;
        const float progress = travelTargetStartDistance - remaining;
        const bool reachedNow = remaining <= reached;
        // Retarget only when reached or genuinely stalled. A heading reversal is
        // deliberately ignored: reacting to it flipped the target 180 degrees and
        // made the actor oscillate.
        const bool stalled = travelTargetTimer >= hold && progress < minProgress;
        if (reachedNow || stalled)
            valid = false;
    }
    if (!valid) {
        glm::vec3 chosen(0.0f);
        if (findReachableTravelPoint(npc, world, wantDir, travel, chosen)) {
            travelTarget = chosen;
        } else {
            // No valid surface found; keep a short, same-height hop so the local
            // planner can refuse cleanly instead of chasing a mid-air point.
            travelTarget = npc.body.pos + wantDir * std::min(travel, 6.0f);
        }
        hasTravelTarget = true;
        travelTargetTimer = 0.0f;
        travelTargetStartDistance = horizontalDistance(npc.body.pos, travelTarget);
        travelTargetChangedThisUpdate = true;
    }
    return travelTarget;
}

glm::vec3 NpcNavigator::updateAreaEscape(const Npc& npc, const World& world,
                                         const std::vector<int>& candidates,
                                         const MovementCommitmentSettings& settings,
                                         float dt, float now, float memorySeconds,
                                         bool targetVisible)
{
    areaEscapeStartedThisUpdate = false;

    // A visible enemy owns movement; never fight combat steering.
    if (targetVisible) {
        areaEscapeActive = false;
        areaEscapeTimeRemaining = 0.0f;
        return glm::vec3(0.0f);
    }

    const float radius = std::max(1.0f, settings.areaEscapeRadiusMeters);
    glm::vec3 contactEscape(0.0f);
    int staticContactNormals = 0;
    for (const auto& contact : npc.body.movementState().movementContacts) {
        if (contact.source != MovementContactSource::StaticWorld ||
            std::fabs(contact.normal.z) > 0.5f)
            continue;
        glm::vec3 normal(contact.normal.x, contact.normal.y, 0.0f);
        if (glm::length(normal) <= 0.001f) continue;
        contactEscape += glm::normalize(normal);
        ++staticContactNormals;
    }
    const float escapeDelay = staticContactNormals >= 1 &&
                              glm::length(contactEscape) > 0.1f
        ? std::min(1.0f, std::max(0.25f, settings.areaEscapeSeconds))
        : std::max(1.0f, settings.areaEscapeSeconds);
    const bool tryingToMove = glm::length(npc.lastMoveInput) > 0.1f;
    if (areaEscapeActive) {
        // Contacts can alternate across adjacent faces while an NPC is still
        // passing a corner. Keep the chosen breakout stable for its bounded
        // hold instead of turning every new contact into a heading reversal.
        areaEscapeTimeRemaining -= dt;
        if (areaEscapeTimeRemaining > 0.0f)
            return areaEscapeDirection;
        areaEscapeActive = false;
        areaAnchor = npc.body.pos;  // re-anchor so it does not retrigger at once
        areaTimer = 0.0f;
        return glm::vec3(0.0f);
    }

    // Accumulate time spent inside the anchor radius ONLY while the actor is
    // actively trying to move. An actor that has deliberately stopped (arrived
    // at its objective, holding, waiting) is not trapped and must not be pushed
    // away. A passing actor leaves the radius and resets; an oscillating actor
    // keeps trying to move and stays inside, so the timer grows.
    const bool driftedFromAnchor =
        horizontalDistance(npc.body.pos, areaAnchor) > radius;
    if (!tryingToMove) {
        areaAnchor = npc.body.pos;
        areaTimer = 0.0f;
    } else if (driftedFromAnchor) {
        // A wide local loop can leave the small anchor radius while still
        // failing to advance its committed direction. Preserve the trap timer
        // during failed-progress ticks so drift cannot hide a corner.
        areaAnchor = npc.body.pos;
        if (commitmentProgressFailed)
            areaTimer += dt;
        else
            areaTimer = 0.0f;
    } else {
        areaTimer += dt;
    }
    if (areaTimer < escapeDelay)
        return glm::vec3(0.0f);

    // Breakout. Pick the open direction that maximizes distance from the trap
    // (away from the anchor) and, secondarily, heads toward the goal, so net
    // movement is maximized instead of pacing.
    glm::vec3 away = npc.body.pos - areaAnchor;
    away.z = 0.0f;
    const bool useContactEscape = glm::length(contactEscape) > 0.1f;
    if (useContactEscape) {
        away = glm::normalize(contactEscape);
    } else if (glm::length(away) < 0.5f) {
        const glm::vec3 facing(npc.currentFacing.x, npc.currentFacing.y, 0.0f);
        away = glm::length(facing) > 0.001f ? glm::normalize(facing)
                                            : glm::vec3(1.0f, 0.0f, 0.0f);
    } else {
        away = glm::normalize(away);
    }
    glm::vec3 toGoal(0.0f);
    if (hasLastGoal) {
        toGoal = lastGoal - npc.body.pos;
        toGoal.z = 0.0f;
        if (glm::length(toGoal) > 0.001f) toGoal = glm::normalize(toGoal);
    }

    const float probeBlock = std::max(
        2.0f, NpcDifficultyConfig::instance().settings().wallCastDistance);
    const float maxDist = std::max(6.0f, settings.candidateDistanceMeters);
    // Trap escape is rare, but it must also be bounded: 8 samples and three
    // probes instead of 16 samples with a 2 m stepping loop.
    constexpr int SAMPLES = 8;
    const float probeDistances[3] = {
        probeBlock,
        std::max(probeBlock, maxDist * 0.5f),
        maxDist};
    glm::vec3 best = away;
    float bestScore = -1e9f;
    const float escapeBias = std::max(0.5f, settings.forwardBias);
    const float goalBias = std::max(4.0f, settings.targetProgressBias);
    for (int i = 0; i < SAMPLES; ++i) {
        const float ang = (float)i * (6.2831853f / (float)SAMPLES);
        const glm::vec3 dir(std::cos(ang), std::sin(ang), 0.0f);
        bool blocked = false;
        float open = 0.0f;
        for (int p = 0; p < 3; ++p) {
            const float d = probeDistances[p];
            if (NpcNavigation::obstacleInDirection(npc, dir, d, world, candidates)) {
                if (p == 0)
                    blocked = true;
                break;
            }
            open = d;
        }
        if (blocked)
            continue;
        const float score = open
                          + glm::dot(dir, away) * escapeBias
                          + (glm::length(toGoal) > 0.001f
                                 ? glm::dot(dir, toGoal) * goalBias : 0.0f);
        if (score > bestScore) {
            bestScore = score;
            best = dir;
        }
    }

    areaEscapeDirection = best;
    areaEscapeActive = true;
    areaEscapeTimeRemaining = std::max(0.5f, settings.areaEscapeHoldSeconds);
    areaEscapeStartedThisUpdate = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.area-escape", std::to_string(npc.id),
        useContactEscape ? "static_contact_escape" : "trap_anchor_escape",
        static_cast<uint32_t>(now * 60.0f),
        nlohmann::json{{"actor_id", npc.id},
                       {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                       {"area_anchor", {areaAnchor.x, areaAnchor.y, areaAnchor.z}},
                       {"direction", {best.x, best.y}},
                       {"contact_escape_dir", {away.x, away.y}},
                       {"static_contact_normal_count", staticContactNormals},
                       {"replanned_from_blocked_area_escape", false},
                       {"direction_source", useContactEscape ? "static_contact_normals" : "trap_anchor"}},
        __FILE__, __LINE__, __FUNCTION__);
    // Cancel the short-term flip-flop so the breakout is not immediately undone.
    clearLocalCorrection();
    backtrackActive = false;
    (void)now;
    (void)memorySeconds;
    return areaEscapeDirection;
}

float NpcNavigator::nearestRecentDistance(const glm::vec3& point, float now,
                                          float memorySeconds) const
{
    float best = 1e9f;
    for (int i = 0; i < recentVisitedCount; ++i) {
        const SearchPoint& s = recentVisited[i];
        if (now - s.time > memorySeconds) continue;
        best = std::min(best, horizontalDistance(point, s.pos));
    }
    for (int i = 0; i < recentBlockedCount; ++i) {
        const SearchPoint& s = recentBlocked[i];
        if (now - s.time > memorySeconds) continue;
        best = std::min(best, horizontalDistance(point, s.pos));
    }
    return best;
}

namespace {

void emitNavBudget(const Npc& npc, const NpcNavigator::OpenDirectionSearch& search,
                   std::size_t candidateCount, uint32_t deferredThisTick,
                   double maxMs, float budgetMs, bool complete)
{
    const uint32_t tick = static_cast<uint32_t>(npc.sensors.time * 60.0f);
    static std::unordered_map<uint32_t, uint32_t> lastTick;
    if (lastTick.size() > 256)
        lastTick.clear();
    auto it = lastTick.find(npc.id);
    if (it != lastTick.end() && tick < it->second + 60u)
        return;
    lastTick[npc.id] = tick;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.nav-budget", std::to_string(npc.id),
        complete ? "bounded_search_complete" : "bounded_search_deferred", tick,
        nlohmann::json{{"actor", npc.id},
                       {"samples_run", search.samplesRun},
                       {"probes_run", search.probesRun},
                       {"candidates", candidateCount},
                       {"slices", search.slices},
                       {"deferred_this_tick", deferredThisTick},
                       {"max_ms", maxMs},
                       {"budget_ms", budgetMs},
                       {"complete", complete}});
}

} // namespace

// Public arrival test (declared in npc-navigator.h): one owner for planar plus
// vertical arrival, shared by navigation and script-goal outcome reporting.
bool npcArrivedAtGoal3D(const glm::vec3& pos, const glm::vec3& goal,
                        float planarTolerance, float verticalTolerance)
{
    return npcArrivedAtGoal3DImpl(pos, goal, planarTolerance, verticalTolerance);
}

glm::vec3 NpcNavigator::chooseBestOpenDirection(
    const Npc& npc, const glm::vec3& forwardDir, const glm::vec3& targetDir,
    const World& world, const std::vector<int>& candidates,
    const MovementCommitmentSettings& settings, float now, float memorySeconds,
    float budgetMs)
{
    glm::vec3 fwd(forwardDir.x, forwardDir.y, 0.0f);
    if (glm::length(fwd) > 0.001f) fwd = glm::normalize(fwd);
    glm::vec3 tgt(targetDir.x, targetDir.y, 0.0f);
    const bool haveTarget = glm::length(tgt) > 0.001f;
    if (haveTarget) tgt = glm::normalize(tgt);

    const float probeBlock = std::max(
        2.0f, NpcDifficultyConfig::instance().settings().wallCastDistance);
    const float maxDist = std::max(2.0f, settings.candidateDistanceMeters);

    // Per-actor, per-tick budget. Every caller of this fan shares the budget so
    // several fallback queries cannot add up to one long stall.
    const uint32_t tick = static_cast<uint32_t>(npc.sensors.time * 60.0f);
    if (navBudgetTick != tick)
    {
        navBudgetTick = tick;
        navBudgetSpentMs = 0.0;
        navBudgetSlices = 0;
        navBudgetDeferred = 0;
        navBudgetMaxMs = 0.0;
    }

    const bool hasHeld =
        glm::length(heldOpenDirection) > 0.001f && now < heldOpenDirectionUntil;
    const bool neverRun =
        glm::length(openDirectionSearch.forwardDir) < 0.001f &&
        glm::length(openDirectionSearch.targetDir) < 0.001f;
    // Forward can turn while a sliced search is in progress; do not restart on
    // it. A materially different target or probe distance starts a new query.
    const bool targetChanged =
        haveTarget && glm::dot(openDirectionSearch.targetDir, tgt) < 0.9f;
    const bool maxDistChanged =
        std::fabs(openDirectionSearch.maxDist - maxDist) > 0.01f;
    const bool needNewSearch = neverRun || targetChanged || maxDistChanged ||
        (!openDirectionSearch.active && !hasHeld);
    if (needNewSearch)
    {
        openDirectionSearch = OpenDirectionSearch{};
        openDirectionSearch.active = true;
        openDirectionSearch.forwardDir = fwd;
        openDirectionSearch.targetDir = tgt;
        openDirectionSearch.maxDist = maxDist;
        heldOpenDirection = glm::vec3(0.0f);
    }
    else if (!openDirectionSearch.active && hasHeld)
    {
        return heldOpenDirection;
    }

    const double remainingMs = budgetMs - navBudgetSpentMs;
    if (remainingMs <= 0.05)
    {
        ++navBudgetDeferred;
        emitNavBudget(npc, openDirectionSearch, candidates.size(),
                      navBudgetDeferred, navBudgetMaxMs, budgetMs, false);
        return glm::length(openDirectionSearch.best) > 0.001f
            ? openDirectionSearch.best
            : (hasHeld ? heldOpenDirection : glm::vec3(0.0f));
    }

    const auto started = std::chrono::steady_clock::now();
    constexpr int kSamples = 8;
    // Two to three probes per sample instead of stepping every 2 m. The score
    // only needs a usable open distance, not an exact contact point.
    const float probeDistances[3] = {
        probeBlock,
        std::max(probeBlock, maxDist * 0.5f),
        maxDist};
    constexpr int kProbeCount = 3;
    const int tiebreakPhase = (int)(npc.id % (uint32_t)kSamples);

    while (openDirectionSearch.active &&
           openDirectionSearch.nextSample < kSamples)
    {
        const int i = openDirectionSearch.nextSample;
        const float ang = (float)i * (6.2831853f / (float)kSamples);
        const glm::vec3 dir(std::cos(ang), std::sin(ang), 0.0f);
        ++openDirectionSearch.nextSample;
        ++openDirectionSearch.samplesRun;

        bool blocked = false;
        float openDist = 0.0f;
        for (int p = 0; p < kProbeCount; ++p)
        {
            const float d = probeDistances[p];
            ++openDirectionSearch.probesRun;
            if (NpcNavigation::obstacleInDirection(npc, dir, d, world, candidates))
            {
                if (p == 0)
                    blocked = true;
                break;
            }
            openDist = d;
        }
        if (blocked)
            continue;

        const float forwardDot = glm::dot(dir, fwd);
        const float targetDot = haveTarget ? glm::dot(dir, tgt) : 0.0f;
        float score = openDist * settings.openDistanceBias
                    + forwardDot * settings.forwardBias
                    + targetDot * settings.targetProgressBias;
        if (!settings.allowReverse && forwardDot < -0.25f)
            score -= settings.reversePenalty;
        if (settings.avoidRecentPath)
        {
            const glm::vec3 look = npc.body.pos + dir * std::min(maxDist, 5.0f);
            const float memDist = nearestRecentDistance(look, now, memorySeconds);
            if (memDist < settings.recentPathAvoidRadius)
                score -= (settings.recentPathAvoidRadius - memDist) * 4.0f;
        }
        score += (float)((i + tiebreakPhase) % kSamples) * 1e-3f;
        if (score > openDirectionSearch.bestScore)
        {
            openDirectionSearch.bestScore = score;
            openDirectionSearch.best = dir;
        }

        const double elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        navBudgetMaxMs = std::max(navBudgetMaxMs, elapsed);
        if (navBudgetSpentMs + elapsed >= (double)budgetMs)
        {
            navBudgetSpentMs += elapsed;
            ++openDirectionSearch.slices;
            ++navBudgetDeferred;
            emitNavBudget(npc, openDirectionSearch, candidates.size(),
                          navBudgetDeferred, navBudgetMaxMs, budgetMs, false);
            return openDirectionSearch.best;
        }
    }

    const double elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    navBudgetSpentMs += elapsed;
    navBudgetMaxMs = std::max(navBudgetMaxMs, elapsed);
    const bool complete = openDirectionSearch.nextSample >= kSamples;
    if (complete)
    {
        heldOpenDirection = openDirectionSearch.best;
        heldOpenDirectionUntil = now + 0.5f;
        emitNavBudget(npc, openDirectionSearch, candidates.size(),
                      navBudgetDeferred, navBudgetMaxMs, budgetMs, true);
        openDirectionSearch.active = false;
        return heldOpenDirection;
    }
    ++openDirectionSearch.slices;
    return openDirectionSearch.best;
}

NpcCommitmentUpdate NpcNavigator::updateCommitment(
    Npc& npc, const glm::vec3& forwardDir, const glm::vec3& targetDir,
    bool targetVisible, const World& world, const std::vector<int>& candidates,
    const MovementCommitmentSettings& settings, float dt, float now,
    float memorySeconds)
{
    NpcCommitmentUpdate out;
    commitmentProgressFailed = false;
    commitmentBlocked = false;
    if (!settings.enabled) {
        commitmentActive = false;
        return out;
    }

    // A genuinely visible enemy (and a profile that allows it) owns steering
    // with combat movement. The committed direction is preserved so pursuit
    // can resume when the enemy is lost; it is never replaced while visible.
    if (targetVisible && settings.visibleEnemyAllowsCombatMovement)
    {
        clearLocalCorrection();
        return out;
    }

    // Local wall/stuck steering is an interrupt, not a new destination. Keep
    // the existing commitment intact while the temporary correction runs.
    if (localCorrectionActive)
    {
        localCorrectionTimeRemaining -= dt;
        if (localCorrectionTimeRemaining > 0.0f)
            return out;
        clearLocalCorrection();
    }

    const float probe = std::max(
        2.0f, NpcDifficultyConfig::instance().settings().wallCastDistance);
    if (commitmentActive) {
        commitmentTimeRemaining -= dt;
        progressTimer += dt;
    }

    const bool blocked = commitmentActive &&
        NpcNavigation::obstacleInDirection(npc, committedDirection, probe, world, candidates);
    commitmentBlocked = blocked;
    lastProgressDistance = commitmentActive
        ? horizontalDistance(npc.body.pos, commitmentStartPosition) : 0.0f;
    const bool progressed = lastProgressDistance >= settings.minimumProgressMeters;
    const bool progressFailed = commitmentActive &&
        progressTimer >= settings.progressCheckSeconds && !progressed;
    commitmentProgressFailed = progressFailed;
    out.progressDistance = lastProgressDistance;

    // Keep the committed direction while the actor is still making progress and
    // its hold has not expired, EVEN IF a wall is sensed ahead: the local wall
    // avoidance/local-correction layer steers around it. Replacing the direction
    // the instant a wall came within the probe distance made the actor change
    // heading every tick and oscillate.
    if (commitmentActive && !progressFailed && commitmentTimeRemaining > 0.0f) {
        out.direction = committedDirection;
        return out;
    }

    const bool wasActive = commitmentActive;
    out.previousDirection = committedDirection;
    const glm::vec3 best = chooseBestOpenDirection(
        npc, forwardDir, targetDir, world, candidates, settings, now, memorySeconds);
    // Emit the block edge only when we actually replace/abandon a blocked
    // direction, not on every tick it stays blocked.
    out.blocked = blocked;
    out.progressFailed = progressFailed;
    if (glm::length(best) > 0.001f) {
        committedDirection = best;
        commitmentActive = true;
        commitmentTimeRemaining = settings.directionCommitSeconds;
        commitmentStartPosition = npc.body.pos;
        progressTimer = 0.0f;
        out.direction = best;
        if (wasActive) out.replaced = true;
        else out.created = true;
    } else {
        commitmentActive = false;
        out.blocked = true;  // boxed in: no open direction at all
    }
    return out;
}

void NpcNavigator::reset()
{
    path.clear();
    pathGap.clear();
    pathCapability.clear();
    pathIndex = 0;
    repathTimer = 0.0f;
    hasLastGoal = false;
    goal = NpcGoal{};
    backtrackActive = false;
    backtrackDirection = glm::vec3(0.0f);
    backtrackRemaining = 0.0f;
    backtrackTimeRemaining = 0.0f;
    clearLocalCorrection();
    travelTarget = glm::vec3(0.0f);
    hasTravelTarget = false;
    areaAnchor = glm::vec3(0.0f);
    areaTimer = 0.0f;
    areaEscapeActive = false;
    areaEscapeTimeRemaining = 0.0f;
    areaEscapeDirection = glm::vec3(0.0f);
    areaEscapeStartedThisUpdate = false;
    commitmentActive = false;
    committedDirection = glm::vec3(0.0f);
    commitmentTimeRemaining = 0.0f;
    progressTimer = 0.0f;
    lastProgressDistance = 0.0f;
    commitmentStartPosition = glm::vec3(0.0f);
    commitmentProgressFailed = false;
    commitmentBlocked = false;
    recentVisitedCount = 0;
    recentVisitedHead = 0;
    recentBlockedCount = 0;
    recentBlockedHead = 0;
}

void NpcNavigator::startBacktrack(const glm::vec3& blockedDirection,
                                  float distance, float duration)
{
    glm::vec3 planar = glm::vec3(blockedDirection.x, blockedDirection.y, 0.0f);
    const float len = glm::length(planar);
    if (len < 0.001f || distance <= 0.0f || duration <= 0.0f)
        return;

    backtrackDirection = -planar / len;
    backtrackRemaining = distance;
    backtrackTimeRemaining = duration;
    backtrackActive = true;
    path.clear();
    pathGap.clear();
    pathCapability.clear();
    pathIndex = 0;
    requestRepath();
}

void NpcNavigator::startLocalCorrection(const glm::vec3& direction,
                                         float duration)
{
    glm::vec3 planar(direction.x, direction.y, 0.0f);
    const float len = glm::length(planar);
    if (len < 0.001f || duration <= 0.0f)
        return;

    const glm::vec3 newDir = planar / len;
    // Hysteresis: while a correction is fresh, do not flip it to a very
    // different direction. In a 90-degree corner the wall-avoid layer can
    // recompute an opposite side every tick; holding the current correction for
    // ~half its duration stops the rapid back-and-forth.
    if (localCorrectionActive && localCorrectionTimeRemaining > duration * 0.5f &&
        glm::dot(localCorrectionDirection, newDir) < 0.5f) {
        return;
    }

    localCorrectionDirection = newDir;
    localCorrectionTimeRemaining = duration;
    localCorrectionActive = true;
    // The original commitment is deliberately not invalidated. The correction
    // is only allowed to steer around the obstacle temporarily.
    commitmentBlocked = false;
    commitmentProgressFailed = false;
}

void NpcNavigator::clearLocalCorrection()
{
    localCorrectionActive = false;
    localCorrectionDirection = glm::vec3(0.0f);
    localCorrectionTimeRemaining = 0.0f;
}

NpcNavResult NpcNavigator::update(Npc& npc, const NpcGoal& newGoal, const World& world,
                                  const MovementConfig* movement, float dt,
                                  const NpcNavigationSettings* settings,
                                  const NpcMovementPolicy* policy,
                                  const MovementCommitmentSettings* commitment,
                                  const NpcSystem* system)
{
    Perf::ScopedTimer navigationTimer("Npc::Navigation");
    NpcNavResult result;
    const auto& navTuning = npc.behavior.techniques.navigation;
    const auto& traversalTuning = npc.behavior.techniques.traversal;
    // Plan-stage costs live at function scope so the update-cost probe below
    // can report them from any return path.
    double globalGraphMs = 0.0;
    double localPlanMs = 0.0;
    double recastMs = 0.0;
    const auto updateCostStart = std::chrono::steady_clock::now();
    // Names the stage when one navigator update is expensive. npc.nav.plan-cost
    // only exists when a plan ran; this record also covers the follow and
    // traversal tail so a slow navigator is never unattributed.
    struct UpdateCostProbe {
        const NpcNavigator& self;
        uint32_t actor;
        uint32_t tick;
        std::chrono::steady_clock::time_point start;
        double& graphMs;
        double& localMs;
        double& recastMs;
        ~UpdateCostProbe() {
            const double totalMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
            if (totalMs < 20.0) return;
            static thread_local std::unordered_map<uint32_t, uint32_t>
                lastLogTick;
            auto it = lastLogTick.find(actor);
            if (it != lastLogTick.end() && tick < it->second + 60u) return;
            if (lastLogTick.size() > 256) lastLogTick.clear();
            lastLogTick[actor] = tick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.update-cost", std::to_string(actor),
                "navigator update exceeded 20 ms", tick,
                nlohmann::json{{"actor", actor},
                               {"total_ms", totalMs},
                               {"graph_ms", graphMs},
                               {"local_ms", localMs},
                               {"recast_ms", recastMs},
                               {"other_ms", std::max(0.0, totalMs - graphMs -
                                                           localMs - recastMs)},
                               {"has_path", !self.path.empty()},
                               {"path_nodes", self.path.size()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    } updateCostProbe{*this, npc.id,
                      static_cast<uint32_t>(npc.sensors.time * 60.0f),
                      updateCostStart, globalGraphMs, localPlanMs, recastMs};
    goal = newGoal;
    if (!goal.valid()) {
        path.clear();
        pathGap.clear();
        pathCapability.clear();
        pathIndex = 0;
        return result;
    }

    // Effective settings: a preset block overrides the shared defaults; without
    // one, the navigator's legacy window is used. The caller decides whether
    // the actor's optional preset block is supplied, but all executors still
    // arrive here through this one navigator.
    NpcNavigationSettings eff;
    if (settings) {
        eff = *settings;
    } else {
        eff.configured = false;
        eff.searchRadius = navTuning.planRadiusM;
    }
    const bool wantPlanning =
        eff.mode == "automatic_surface_path" && eff.automaticFromCollision;

    // ── Resolve the abstract goal to a destination point ────────────
    glm::vec3 dest{0.0f};
    bool haveDest = false;
    if (goal.kind == NpcGoalKind::Explore) {
        // A persistent far target, held until reached or the heading reverses.
        // This replaces the old body-relative patrol waypoint that changed every
        // tick and forced a target_moved replan storm.
        const MovementCommitmentSettings s = commitment
            ? *commitment : MovementCommitmentSettings{};
        travelTargetChangedThisUpdate = false;
        dest = resolveExploreTarget(npc, world, goal.targetPos, s, dt);
        result.travelTargetChanged = travelTargetChangedThisUpdate;
        result.travelTargetOut = travelTarget;
        haveDest = true;
    } else if (goal.kind == NpcGoalKind::ReachPosition) {
        dest = goal.targetPos;
        haveDest = true;
    } else if (npc.sensors.hasTarget) {
        glm::vec3 toT(npc.sensors.targetPos.x - npc.body.pos.x,
                      npc.sensors.targetPos.y - npc.body.pos.y, 0.0f);
        const float d = glm::length(toT);
        const glm::vec3 dir = d > 0.001f ? toT / d : glm::vec3(1.0f, 0.0f, 0.0f);
        switch (goal.kind) {
            case NpcGoalKind::FollowActor:
            case NpcGoalKind::ReachLineOfSight:
                dest = npc.sensors.targetPos;
                haveDest = true;
                break;
            case NpcGoalKind::MaintainDistance:
                dest = npc.sensors.targetPos - dir * std::max(0.5f, goal.desiredDistance);
                haveDest = true;
                break;
            case NpcGoalKind::FleeActor:
                dest = npc.body.pos - dir * std::max(2.0f, goal.desiredDistance);
                haveDest = true;
                break;
            default:
                break;
        }
    }
    if (!haveDest) {
        path.clear();
        pathGap.clear();
        pathCapability.clear();
        pathIndex = 0;
        return result;
    }

    if (backtrackActive)
    {
        const glm::vec3 moved = npc.body.pos - npc.previousPosition;
        backtrackRemaining -= glm::length(glm::vec2(moved.x, moved.y));
        backtrackTimeRemaining -= dt;
        if (backtrackRemaining <= 0.0f || backtrackTimeRemaining <= 0.0f)
        {
            backtrackActive = false;
            requestRepath();
        }
        else
        {
            result.valid = true;
            result.detour = true;
            result.destination = dest;
            result.waypoint = npc.body.pos + backtrackDirection;
            result.dir = backtrackDirection;
            return result;
        }
    }

    // ── Decide whether to (re)plan ──────────────────────────────────
    // The repath timer is a minimum interval, not a command to rebuild: a
    // valid route is followed until it empties/finishes or a real reason
    // appears (goal moved, physically blocked, or no progress). This stops the
    // actor from throwing away a good route just because a little time passed.
    if (repathTimer > 0.0f) repathTimer -= dt;
    const float goalThreshold = commitment ? commitment->goalMoveThresholdMeters
                                           : navTuning.goalMoveThresholdM;
    const float repathInterval = commitment ? commitment->repathIntervalSeconds
                                            : navTuning.repathIntervalSeconds;
    const bool justRetryDelay = repathTimer > 0.0f;
    const bool routeFinished = !path.empty() && pathIndex >= (int)path.size();
    const bool targetMoved = hasLastGoal &&
        glm::length(glm::vec3(dest - lastGoal)) > goalThreshold;
    // A materially new destination invalidates the old forward commitment.
    // Otherwise a newly selected objective/focus can be ignored for the whole
    // commit window and the actor keeps running the previous way.
    if (targetMoved && !justRetryDelay)
        forceRecommit();
    // Replan on real lack of progress, not on the instantaneous "wall within
    // probe" flag (which would rebuild the route almost every tick).
    const bool blockedNow = NpcNavigation::isStuck(npc);
    const bool progressFailed = commitment && commitment->enabled && commitmentProgressFailed;
    const bool preservingLocalCorrection = localCorrectionActive;
    // Recast corridor retention: a cached Recast route is only valid for the
    // navmesh version it was planned against. A published new version (dynamic
    // geometry, rebuild) invalidates it so the actor does not follow stale data.
    const RecastBackend navBackend =
        recastBackendMode(npc.behavior.active ? npc.behavior.navigationBackend
                                              : std::string());
    const bool recastNavmeshStale =
        navBackend == RecastBackend::Recast && !path.empty() &&
        recastRouteVersion != 0 &&
        recastRouteVersion != RecastNavigationBackend::instance().navmeshVersion();
    bool needPlan = false;
    const char* reason = "initial";
    if (path.empty() && !preservingLocalCorrection) {
        // A failed attempt already set a short retry delay; honor it. The very
        // first evaluation (no prior goal) plans immediately.
        if (!hasLastGoal || !justRetryDelay) {
            needPlan = true;
            reason = hasLastGoal ? "empty" : "initial";
        }
    } else if (routeFinished) {
        needPlan = true;
        reason = "finished";
    } else if (!justRetryDelay && targetMoved && !preservingLocalCorrection) {
        needPlan = true;
        reason = "target_moved";
    } else if (!justRetryDelay && blockedNow && !preservingLocalCorrection) {
        needPlan = true;
        reason = "blocked";
    } else if (!justRetryDelay && progressFailed && !preservingLocalCorrection) {
        needPlan = true;
        reason = "progress";
    } else if (!justRetryDelay && recastNavmeshStale && !preservingLocalCorrection) {
        needPlan = true;
        reason = "navmesh_stale";
    }

    // An actor already inside the goal tolerance has no route to plan. In
    // particular, avoid asking Recast to query a zero-distance path, which
    // has caused multi-second fixed-tick stalls in FCS. Arrival is 3D: a
    // horizontal match with a remaining vertical error must still plan.
    const uint32_t reachedTick =
        static_cast<uint32_t>(npc.sensors.time * 60.0f);
    const float planarToGoal = horizontalDistance(npc.body.pos, dest);
    const float verticalToGoal = std::fabs(dest.z - npc.body.pos.z);
    const bool insidePlanar = planarToGoal <= std::max(0.0f, goal.tolerance);
    const bool insideVertical =
        verticalToGoal <= navTuning.goalArrivalVerticalM;
    if (needPlan && insidePlanar && insideVertical) {
        path.clear();
        pathGap.clear();
        pathCapability.clear();
        pathIndex = 0;
        lastGoal = dest;
        hasLastGoal = true;

        static std::unordered_map<uint32_t, uint32_t> lastReachedLogTick;
        auto lastLog = lastReachedLogTick.find(npc.id);
        if (lastLog == lastReachedLogTick.end() ||
            reachedTick >= lastLog->second + 60u) {
            if (lastReachedLogTick.size() > 128)
                lastReachedLogTick.clear();
            lastReachedLogTick[npc.id] = reachedTick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.goal-reached", std::to_string(npc.id),
                "replan skipped because destination is already reached",
                reachedTick,
                nlohmann::json{{"actor", npc.id},
                               {"goal_kind", static_cast<int>(goal.kind)},
                               {"destination_distance_m", planarToGoal},
                               {"goal_tolerance_m", goal.tolerance},
                               {"vertical_delta_m", verticalToGoal},
                               {"vertical_tolerance_m",
                                navTuning.goalArrivalVerticalM},
                               {"replan_reason", reason},
                               {"recast_query_skipped", true}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        result.valid = true;
        result.destination = dest;
        result.waypoint = dest;
        return result;
    }
    if (needPlan && insidePlanar && !insideVertical) {
        // Do not report a planar match as arrival. Keep planning so the
        // climb/drop step below can change level.
        path.clear();
        pathGap.clear();
        pathCapability.clear();
        pathIndex = 0;
        reason = "level";
        static std::unordered_map<uint32_t, uint32_t> lastLevelLogTick;
        auto lastLog = lastLevelLogTick.find(npc.id);
        if (lastLog == lastLevelLogTick.end() ||
            reachedTick >= lastLog->second + 60u) {
            if (lastLevelLogTick.size() > 128)
                lastLevelLogTick.clear();
            lastLevelLogTick[npc.id] = reachedTick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.nav.level-mismatch", std::to_string(npc.id),
                "planar arrival with remaining vertical error",
                reachedTick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"goal_kind", static_cast<int>(goal.kind)},
                    {"position", {npc.body.pos.x, npc.body.pos.y,
                                  npc.body.pos.z}},
                    {"goal", {dest.x, dest.y, dest.z}},
                    {"planar_distance_m", planarToGoal},
                    {"vertical_delta_m", verticalToGoal},
                    {"vertical_tolerance_m", navTuning.goalArrivalVerticalM},
                    {"direction", verticalToGoal > 0.0f
                        ? (dest.z > npc.body.pos.z ? "up" : "down")
                        : "none"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    bool graphDeferred = false;   // graph chunks still building in later ticks
    const uint32_t planTick =
        static_cast<uint32_t>(npc.sensors.time * 60.0f);
    if (needPlan && wantPlanning &&
        consumePlanToken(planTick, navTuning.planBudgetMsPerTick,
                         navTuning.planTokenReserveMs)) {
        const MovementConfig& cfg = movement ? *movement
                                             : MovementJsonConfig::instance().config();
        std::vector<glm::vec3> plan;
        std::vector<uint8_t> planGaps;
        std::vector<uint8_t> planCaps;
        std::string planLadderId;

        const float toGoal = horizontalDistance(npc.body.pos, dest);
        const float localReach = std::max(8.0f, eff.searchRadius);
        bool planned = false;

        // Long-range goals: route over the lazy global walkable graph first.
        // The graph sees the whole map (no authored points) and returns a
        // corridor; the local planner below is the fallback and fine-steering
        // owner. Chunks are built lazily, so this costs nothing until used.
        // When Recast owns the route, do not also build the custom global graph:
        // a successful Recast corridor replaces the custom plan below. Compare
        // mode still keeps the custom plan authoritative, and Custom mode uses
        // it directly. This removes the dominant fixed-tick planning cost.
        const bool graphAllowed = (!commitment || commitment->useNavGraph) &&
            navBackend != RecastBackend::Recast;
        const auto globalGraphStart = std::chrono::steady_clock::now();
        if (graphAllowed && toGoal > localReach) {
            // Rebuild the cached graph if the live tuning file changed, so
            // editing chunk/cell size while the game runs takes effect.
            static uint64_t sNavTuningRevision = ~0ull;
            if (sNavTuningRevision != NpcDifficultyConfig::instance().revision()) {
                sNavTuningRevision = NpcDifficultyConfig::instance().revision();
                NpcNavGraph::instance().invalidate();
            }
            const NpcDifficultySettings& diff = NpcDifficultyConfig::instance().settings();
            NpcNavGraphSettings gs;
            gs.chunkSize = diff.navGraphChunkSize;
            gs.cellSize = diff.navGraphCellSize;
            // This caller only consumes routes.front(). Asking the graph for
            // extra equal-cost candidates tripled A* work per replan for no
            // gameplay benefit and was the dominant source of fixed-tick stalls.
            gs.maxRoutes = 1;
            gs.maxDropHeight = diff.navGraphMaxDropHeight;
            gs.jumpHeight = npcMaxJumpHeight(cfg);
            gs.actorRadius = std::max(0.1f, npc.body.getCapsule().r);
            gs.actorHeight = std::max(1.0f, npc.body.getCapsule().b.z -
                                             npc.body.getCapsule().a.z +
                                             2.0f * npc.body.getCapsule().r);
            gs.maxWalkableSlopeDot = eff.maxWalkableSlopeDot > 0.0f
                ? eff.maxWalkableSlopeDot : NpcNavigation::kWalkableSlopeDot;
            gs.maxStepHeight = eff.maxStepHeight;
            gs.allowJumps = eff.allowNavigationJumps &&
                (policy == nullptr ||
                 npcPolicyAllowsJump(*policy, NpcJumpReason::Navigation));
            const std::vector<NpcNavRoute> routes =
                NpcNavGraph::instance().findRoutes(
                    world, npc.body.pos, dest, gs, npc.id,
                    static_cast<uint32_t>(npc.body.movementSimulationTick));
            graphDeferred = routes.empty() &&
                NpcNavGraph::instance().lastQueryDeferred();
            if (!routes.empty() && routes.front().valid()) {
                const std::vector<glm::vec3>& pts = routes.front().points;
                glm::vec3 last = npc.body.pos;
                for (std::size_t i = 1; i < pts.size(); ++i) {
                    const bool finalPoint = (i + 1 == pts.size());
                    if (finalPoint || glm::length(pts[i] - last) >= 5.0f) {
                        plan.push_back(pts[i]);
                        planGaps.push_back(0);
                        planCaps.push_back((uint8_t)NavCapability::Walk);
                        last = pts[i];
                    }
                }
                planned = !plan.empty();
            }
        }
        globalGraphMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - globalGraphStart).count();

        const auto tryLocalFallback = [&]() {
            if (planned)
                return;
            const auto localPlanStart = std::chrono::steady_clock::now();
            planned = planLocalPath(npc, dest, world, cfg, eff, policy,
                                    plan, planGaps, planCaps,
                                    &planLadderId) && !plan.empty();
            localPlanMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - localPlanStart).count();
        };
        // Recast is authoritative in this mode. Query it before doing the
        // expensive custom fallback; the fallback is only needed when Recast
        // cannot return a route. Compare/custom modes still build their custom
        // route first so Recast remains observational in compare mode.
        if (navBackend != RecastBackend::Recast)
            tryLocalFallback();

        // Recast/Detour request. In compare mode the custom plan above stays
        // authoritative and Recast is observational evidence. In recast mode a
        // successful corridor replaces the custom path (same format), so the
        // shared follow/traversal/movement execution is reused unchanged. If
        // Recast cannot route, the custom plan remains the bounded fallback.
        const auto recastStart = std::chrono::steady_clock::now();
        if (navBackend != RecastBackend::Custom) {
            const Capsule& capsule = npc.body.getCapsule();
            NavigationAgentProfile profile;
            profile.radius = std::max(0.05f, capsule.r);
            profile.height = std::max(0.2f, glm::length(capsule.b - capsule.a) +
                                               2.0f * capsule.r);
            profile.stepHeight = std::max(0.01f, eff.maxStepHeight);
            const float slopeDot = eff.maxWalkableSlopeDot > 0.0f
                ? eff.maxWalkableSlopeDot : NpcNavigation::kWalkableSlopeDot;
            profile.maxSlopeDegrees = glm::degrees(std::acos(
                std::clamp(slopeDot, -1.0f, 1.0f)));
            const RecastNavigationResult recast =
                RecastNavigationBackend::instance().query(world, npc.body.pos,
                                                           dest, profile);
            result.recastCompareAttempted = true;
            result.recastCompareAvailable = recast.available;
            result.recastCompareSuccess = recast.success;
            result.recastNavmeshVersion = recast.navmeshVersion;
            result.recastPolygonCount = recast.polygonCount;
            result.recastPathLength = recast.pathLength;
            result.recastQueryMilliseconds = recast.queryMilliseconds;
            result.recastStartPolyFound = recast.startPolyFound;
            result.recastDestPolyFound = recast.destPolyFound;
            result.recastStartPolyRef = recast.startPolyRef;
            result.recastDestPolyRef = recast.destPolyRef;
            result.recastNearestStart = recast.nearestStart;
            result.recastNearestDest = recast.nearestDest;
            result.recastStartProjectionDistance = recast.startProjectionDistance;
            result.recastDestProjectionDistance = recast.destProjectionDistance;
            result.recastFailure = recast.failure;

            if (navBackend == RecastBackend::Recast && recast.success &&
                !recast.partial && !recast.points.empty()) {
                std::vector<glm::vec3> recastPlan = recast.points;
                // The straight path starts at the projected actor position;
                // drop it when it is already within arrival range.
                if (!recastPlan.empty()) {
                    const glm::vec3 first = recastPlan.front();
                    const float fdx = first.x - npc.body.pos.x;
                    const float fdy = first.y - npc.body.pos.y;
                    if (std::sqrt(fdx * fdx + fdy * fdy) <= navTuning.reachXzM)
                        recastPlan.erase(recastPlan.begin());
                }
                if (!recastPlan.empty()) {
                    plan = std::move(recastPlan);
                    planGaps.assign(plan.size(), 0);
                    planCaps.assign(plan.size(), (uint8_t)NavCapability::Walk);
                    planned = true;
                    result.recastAuthoritative = true;
                    recastRouteVersion =
                        RecastNavigationBackend::instance().navmeshVersion();
                }
            }
        }
        recastMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - recastStart).count();

        if (navBackend == RecastBackend::Recast)
            tryLocalFallback();

        // A long walk around a rise is the "long way". When the goal is clearly
        // above jump reach and the planned walk is a large detour, prefer a
        // bounded climb/rocket step instead. Arriving re-plans from the higher
        // origin, so the shortcut is a chain of short steps.
        const float directDist = glm::length(glm::vec2(
            dest.x - npc.body.pos.x, dest.y - npc.body.pos.y));
        float plannedDist = 0.0f;
        if (planned && !plan.empty()) {
            glm::vec3 prev = npc.body.pos;
            for (const glm::vec3& p : plan) {
                plannedDist += glm::length(p - prev);
                prev = p;
            }
        }
        const bool goalAboveReach = dest.z - npc.body.pos.z >
            npcMaxJumpHeight(cfg) + navTuning.maxClimbStepRiseM;
        const bool goalBelowReach = npc.body.pos.z - dest.z >
            traversalTuning.dropThresholdM;
        const bool verticalMismatch =
            std::fabs(dest.z - npc.body.pos.z) > navTuning.levelMismatchM;
        const bool routeEndsAtGoalLevel = planned && !plan.empty() &&
            std::fabs(plan.back().z - dest.z) <= navTuning.levelMismatchM;
        const bool planIsLong = planned && (goalAboveReach || goalBelowReach) &&
            directDist > 0.5f && plannedDist > directDist * 1.6f;
        const bool planUsesLadder = planned && !planLadderId.empty();

        // Goal-directed intermediate climb/drop target. The step changes level;
        // arriving re-plans from the new origin, so a long climb or descent is a
        // chain of bounded steps instead of a walk at the wrong height.
        if (!planUsesLadder && (!planned || planIsLong ||
            (verticalMismatch && !routeEndsAtGoalLevel))) {
            glm::vec3 stepPoint(0.0f);
            bool actorBounce = false;
            bool haveStep = false;
            const char* stepEvent = "npc.climb-step";
            if (goalAboveReach) {
                haveStep = findClimbStep(npc, dest, world, eff, cfg, system,
                                         stepPoint, actorBounce);
            } else if (goalBelowReach) {
                haveStep = findDropStep(npc, dest, world, eff, stepPoint);
                stepEvent = "npc.drop-step";
            }
            if (haveStep) {
                plan.clear();
                planGaps.clear();
                planCaps.clear();
                bool stepPlanned = planLocalPath(npc, stepPoint, world, cfg, eff,
                                                 policy, plan, planGaps,
                                                 planCaps);
                if (!stepPlanned && actorBounce) {
                    // A teammate head is not world geometry, so the surface
                    // planner cannot route to it. Steer straight at it; the
                    // flat-top actor support does the rest on contact.
                    plan.clear();
                    planGaps.clear();
                    planCaps.clear();
                    plan.push_back(stepPoint);
                    planGaps.push_back(0);
                    planCaps.push_back(static_cast<uint8_t>(NavCapability::Walk));
                    stepPlanned = true;
                }
                if (stepPlanned) {
                    planned = true;
                    static thread_local uint64_t lastStepLogMs = 0;
                    const uint64_t stepNowMs = (uint64_t)
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now()
                                .time_since_epoch()).count();
                    if (stepNowMs - lastStepLogMs >= 1000) {
                        lastStepLogMs = stepNowMs;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement,
                            StructuredLevel::Important, stepEvent,
                            std::to_string(npc.id),
                            goalAboveReach
                                ? "goal above reach: routing to an intermediate climb target"
                                : "goal below reach: routing to an intermediate drop target",
                            (uint32_t)(npc.sensors.time * 60.0f),
                            nlohmann::json{
                                {"actor", npc.id},
                                {"step", {stepPoint.x, stepPoint.y, stepPoint.z}},
                                {"from", {npc.body.pos.x, npc.body.pos.y,
                                          npc.body.pos.z}},
                                {"goal", {dest.x, dest.y, dest.z}},
                                {"rise", dest.z - npc.body.pos.z},
                                {"level_delta", dest.z - npc.body.pos.z},
                                {"jump_reach", npcMaxJumpHeight(cfg) +
                                                   navTuning.maxClimbStepRiseM},
                                {"legal_rise_m", npcMaxJumpHeight(cfg) +
                                    navTuning.maxClimbStepRiseM +
                                    (npc.behavior.techniques.rocketJump.enabled
                                        ? npc.behavior.techniques.rocketJump
                                              .requiredRiseM : 0.0f)},
                                {"actor_bounce", actorBounce},
                                {"path_nodes", plan.size()}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            } else if (goalAboveReach) {
                // No legal climb step inside the actor reach. Keep the route
                // target but make the gap explicit instead of silently walking
                // at the wrong height. R-PAYLOAD-NPC-05 / R-NPC-NAV-01.
                static std::unordered_map<uint32_t, uint32_t> lastGapTick;
                if (lastGapTick.size() > 256) lastGapTick.clear();
                uint32_t& lastGap = lastGapTick[npc.id];
                if (lastGap == 0 || planTick >= lastGap + 60u) {
                    lastGap = planTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "npc.nav-gap", std::to_string(npc.id),
                        "goal above reach with no legal climb step", planTick,
                        nlohmann::json{
                            {"actor", npc.id},
                            {"goal", {dest.x, dest.y, dest.z}},
                            {"rise_m", dest.z - npc.body.pos.z},
                            {"jump_reach_m", npcMaxJumpHeight(cfg) +
                                 navTuning.maxClimbStepRiseM},
                            {"legal_rise_m", npcMaxJumpHeight(cfg) +
                                 navTuning.maxClimbStepRiseM +
                                 (npc.behavior.techniques.rocketJump.enabled
                                     ? npc.behavior.techniques.rocketJump
                                           .requiredRiseM : 0.0f)},
                            {"search_radius_m", eff.searchRadius},
                            {"position", {npc.body.pos.x, npc.body.pos.y,
                                          npc.body.pos.z}},
                            {"planned", planned}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
        }

        if (planned) {
            path = std::move(plan);
            pathGap = std::move(planGaps);
            pathCapability = std::move(planCaps);
            pathIndex = 0;
            lastGoal = dest;
            hasLastGoal = true;
            repathTimer = repathInterval;
            result.planCreated = true;
            result.replan = planCount > 0;
            result.replanReason = reason;
            result.pathNodeCount = (int)path.size();
            ++planCount;
            if (reason != std::string("initial")) ++repathCount;
            if (!planLadderId.empty()) {
                static std::unordered_map<std::string, uint32_t> lastRouteTick;
                const std::string key = std::to_string(npc.id) + "|" + planLadderId;
                auto it = lastRouteTick.find(key);
                const uint32_t tick = static_cast<uint32_t>(npc.sensors.time * 60.0f);
                if (it == lastRouteTick.end() || tick >= it->second + 60u) {
                    if (lastRouteTick.size() > 256) lastRouteTick.clear();
                    lastRouteTick[key] = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "ladder.npc.route", std::to_string(npc.id),
                        "npc route uses an authored ladder", tick,
                        nlohmann::json{
                            {"npc", npc.id}, {"actor", npc.id},
                            {"ladder", planLadderId},
                            {"route_nodes", (int)path.size()},
                            {"goal", {dest.x, dest.y, dest.z}},
                            {"position", {npc.body.pos.x, npc.body.pos.y,
                                          npc.body.pos.z}},
                            {"preset", npc.actorPresetId}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            const float netDz = path.back().z - npc.body.pos.z;
            Debug::log(Debug::Category::NpcMovement,
                "[NPC NAV] actor=%u goal=%s target=%u pathNodes=%d jumpCap=%.2f netDz=%.1f reason=%s\n",
                npc.id, goalKindName(goal.kind), goal.targetActorId,
                (int)path.size(), npcMaxJumpHeight(cfg), netDz, reason);
        } else if (graphDeferred) {
            // The global graph needed an area it has not built yet and the
            // per-tick build budget ran out. That is not a no-route result:
            // keep the cached route and retry soon so a cold area does not
            // drop every actor onto the blocked-retry path for two seconds.
            repathTimer = std::min(repathTimer > 0.0f ? repathTimer : 0.15f,
                                   0.15f);
            result.planFailed = false;
            result.replanReason = "graph_deferred";
        } else {
            // No route in the local window. Keep the target memory and retry
            // after a short delay; the tail below turns or stops instead of
            // falling back to direct wall-pushing.
            path.clear();
            pathGap.clear();
            pathCapability.clear();
            pathIndex = 0;
            lastGoal = dest;
            hasLastGoal = true;
            repathTimer = navTuning.blockedRetryIntervalSeconds;
            result.planFailed = true;
            result.replanReason = reason;
            if (!eff.allowLadders) {
                const float actorFeetZ = npc.body.pos.z - 1.75f;
                for (const AuthoredBlock& block : MapConfigRegistry::instance().blocks()) {
                    if (block.shape != "ladder" || !block.enabled) continue;
                    const float bottomZ = block.position.z -
                        std::max(0.1f, block.size.z) * 0.5f;
                    const float topZ = block.position.z +
                        std::max(0.1f, block.size.z) * 0.5f;
                    if (bottomZ > actorFeetZ + 1.2f || topZ < actorFeetZ + 1.5f)
                        continue;
                    if (topZ < dest.z - 2.5f)
                        continue;
                    const float planar = horizontalDistance(npc.body.pos,
                                                            block.position);
                    if (planar > eff.searchRadius + 4.0f) continue;
                    static std::unordered_map<std::string, uint32_t> lastUnsupportedTick;
                    const std::string key = std::to_string(npc.id) + "|" + block.id;
                    auto it = lastUnsupportedTick.find(key);
                    if (it != lastUnsupportedTick.end() &&
                        planTick < it->second + 120u)
                        continue;
                    if (lastUnsupportedTick.size() > 256) lastUnsupportedTick.clear();
                    lastUnsupportedTick[key] = planTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::NpcMovement, StructuredLevel::Important,
                        "ladder.npc.unsupported", std::to_string(npc.id),
                        "npc route requires a ladder its traversal profile cannot use",
                        planTick,
                        nlohmann::json{
                            {"npc", npc.id}, {"actor", npc.id},
                            {"ladder", block.id},
                            {"reason", "capability_disabled"},
                            {"preset", npc.actorPresetId},
                            {"allow_ladders", eff.allowLadders},
                            {"position", {npc.body.pos.x, npc.body.pos.y,
                                          npc.body.pos.z}},
                            {"ladder_bottom_z", bottomZ},
                            {"ladder_top_z", topZ},
                            {"goal", {dest.x, dest.y, dest.z}}},
                        __FILE__, __LINE__, __FUNCTION__);
                    break;
                }
            }
        }

        const double planTotalMs =
            globalGraphMs + localPlanMs + recastMs;
        recordPlanCost(planTick, planTotalMs, navTuning.planTokenReserveMs);
        if (planTotalMs > 5.0)
        {
            static thread_local uint64_t lastPlanLogMs = 0;
            const uint64_t nowMs = (uint64_t)std::chrono::duration_cast<
                std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            if (nowMs - lastPlanLogMs >= 1000)
            {
                lastPlanLogMs = nowMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.nav.plan-cost", std::to_string(npc.id),
                    "npc planning stage cost", (uint32_t)(npc.sensors.time * 60.0f),
                    nlohmann::json{{"actor", npc.id},
                                   {"to_goal_m", toGoal},
                                   {"global_graph_ms", globalGraphMs},
                                   {"local_plan_ms", localPlanMs},
                                   {"recast_ms", recastMs},
                                   {"total_ms", planTotalMs},
                                   {"planned", planned},
                                   {"path_nodes", path.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    // ── Follow the cached route ─────────────────────────────────────
    const MovementConfig& followCfg = movement
        ? *movement : MovementJsonConfig::instance().config();
    const float reachableRise = npcMaxJumpHeight(followCfg) +
                                navTuning.maxClimbStepRiseM;
    while (!path.empty() && pathIndex < (int)path.size()) {
        const glm::vec3& wp = path[pathIndex];
        const float dx = wp.x - npc.body.pos.x;
        const float dy = wp.y - npc.body.pos.y;
        const float horizSq = dx * dx + dy * dy;
        const bool horizReached = std::sqrt(horizSq) <= navTuning.reachXzM;
        const float rise = wp.z - npc.body.pos.z;
        const bool ladderSegment = pathIndex < (int)pathCapability.size() &&
            (NavCapability)pathCapability[pathIndex] == NavCapability::Ladder;
        // A ladder waypoint is held until the actor reaches the ladder top
        // exit height (the shared kernel detaches at the top and moves the
        // body to that height). Horizontal arrival must not advance early.
        if (ladderSegment) {
            if (npc.body.pos.z >= wp.z - 0.08f) {
                ++pathIndex;
                continue;
            }
            break;
        }
        // A stacked-floor node can sit directly above the actor. It gives no
        // walkable heading, and holding zero input under it froze whole
        // rosters. Advance past a horizontally reached waypoint when it is a
        // walk node or a rise this actor cannot traverse at all. Reachable
        // jump/climb nodes are kept so the traversal owner still launches.
        const bool unreachableRise = rise > reachableRise;
        const bool isFinalNode = (pathIndex + 1 == (int)path.size());
        // Keep the final vertical node even when it is above normal reach: it
        // is the only level link, and the traversal owner can request a
        // climb/rocket step for it.
        if (horizReached &&
            (rise <= navTuning.reachAboveM ||
             (unreachableRise && !isFinalNode))) {
            ++pathIndex;
            continue;
        }
        if (horizSq <= 1e-6f && unreachableRise && !isFinalNode) {
            ++pathIndex;
            continue;
        }
        break;
    }
    const bool pathActive = !path.empty() && pathIndex < (int)path.size();

    glm::vec3 target = pathActive ? path[pathIndex] : dest;
    result.waypoint = target;
    result.destination = dest;
    result.hasPath = pathActive;
    result.pathNodes = pathActive ? (int)path.size() - pathIndex : 0;
    result.valid = true;

    glm::vec3 to(target.x - npc.body.pos.x, target.y - npc.body.pos.y, 0.0f);
    const float len = glm::length(to);
    const float dz = target.z - npc.body.pos.z;
    result.heightDelta = dz;
    result.distance = len;

    if (pathActive) {
        if (len > 0.001f) result.dir = to / len;
        result.hasGap = pathIndex < (int)pathGap.size() && pathGap[pathIndex] != 0;
        if (pathIndex < (int)pathCapability.size())
            result.capability = (NavCapability)pathCapability[pathIndex];
        // Only treat the route as a detour when it is long or pulls away from
        // the direct line to the destination, so tactical strafing is kept in
        // open space.
        glm::vec3 toDest(dest.x - npc.body.pos.x, dest.y - npc.body.pos.y, 0.0f);
        const float dl = glm::length(toDest);
        if (dl > 0.001f) {
            result.detour = result.pathNodes > 2 ||
                            glm::dot(result.dir, toDest / dl) < 0.8f;
        }
        return result;
    }

    // ── No cached route: direct steer only when the line is open ────
    // The actor must never continuously apply movement into a confirmed
    // blocking wall; it turns, holds, and waits for the next replan instead.
    glm::vec3 toDest(dest.x - npc.body.pos.x, dest.y - npc.body.pos.y, 0.0f);
    const float goalDist = glm::length(toDest);
    if (npcArrivedAtGoal3DImpl(npc.body.pos, dest, goal.tolerance,
                               navTuning.goalArrivalVerticalM)) {
        result.dir = glm::vec3(0.0f);
        return result;
    }
    glm::vec3 directDir = goalDist > 0.001f ? toDest / goalDist : glm::vec3(0.0f);

    // No cached route: the committed direction owns forward steering while it
    // is valid and still broadly toward the goal. This is what lets an actor
    // that spawned facing a wall keep a real forward direction instead of
    // re-deciding every tick.
    if (commitment && commitment->enabled && commitmentActive &&
        !commitmentBlocked && glm::length(committedDirection) > 0.001f &&
        glm::dot(committedDirection, directDir) > -0.2f) {
        result.valid = true;
        result.dir = committedDirection;
        return result;
    }

    const bool directMode = eff.mode == "direct";
    const bool blocked = !directMode && glm::length(directDir) > 0.001f &&
        NpcNavigation::obstacleInDirection(npc, directDir, eff.wallProbeDistance, world);
    if (!blocked) {
        result.dir = directDir;
        return result;
    }

    result.blocked = true;
    result.detour = true;
    if (eff.blockedBehavior == "turn" || eff.blockedBehavior == "turn_then_repath") {
        result.dir = bestTurnDirection(npc, directDir, world);  // zero if boxed in
    }
    // A live actor with a goal must never be held at zero input only because
    // the route is unknown. Reuse the existing open-direction scorer, then the
    // shared unstuck chooser, so locomotion keeps advancing while the plan
    // retries. This is bounded recovery through the existing owners, not a
    // second movement system.
    if (glm::length(result.dir) < 0.001f)
    {
        const MovementCommitmentSettings fallbackSettings =
            commitment ? *commitment : MovementCommitmentSettings{};
        const std::vector<int> noCandidates;
        result.dir = chooseBestOpenDirection(
            npc, directDir, directDir, world, noCandidates, fallbackSettings,
            npc.sensors.time,
            NpcDifficultyConfig::instance().settings().searchMemorySeconds);
        if (glm::length(result.dir) < 0.001f)
            result.dir = NpcNavigation::unstuckDirection(npc, npc.rngState, world);
        if (glm::length(result.dir) > 0.001f)
        {
            // One process-wide record per second, matching the other recovery
            // diagnostics, so a blocked roster cannot flood the journal.
            static thread_local uint64_t lastNoRouteLogMs = 0;
            const uint64_t nowMs = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch())
                    .count());
            if (nowMs - lastNoRouteLogMs >= 1000)
            {
                lastNoRouteLogMs = nowMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.nav.no-route-progress", std::to_string(npc.id),
                    "advancing without a route",
                    static_cast<uint32_t>(npc.sensors.time * 60.0f),
                    nlohmann::json{
                        {"actor", npc.id},
                        {"team", npc.body.matchTeam},
                        {"profile", npc.behaviorProfileId},
                        {"pos", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                        {"goal", {dest.x, dest.y, dest.z}},
                        {"dir", {result.dir.x, result.dir.y}},
                        {"goal_kind", static_cast<int>(goal.kind)},
                        {"blocked_behavior", eff.blockedBehavior}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    return result;
}
