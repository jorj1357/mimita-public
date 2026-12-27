// 2026-11-01
// build-cache recovery 2026-11-27: force this TU back into the object cache.
/* purpose
* Client actor controller for unattended visible runs. It selects a hostile
* replicated actor through the mode's targeting policy, keeps the group
* objective as the movement goal, aims only at a valid visible enemy, and
* performs capability-aware jumps/dashes through the normal InputFrame/ActorIntent
* boundary. With no hostile it follows the objective or explores the map.
* Rules: R-NPC-BRAIN-01, R-PAYLOAD-NPC-01/02, R-NPC-OBJECTIVE-01,
* R-PERF-CLIENT-240-01, actor-presets Decision log 2026-12-06.
* Does NOT own collision, damage, weapon formulas, or server authority.
*/
#include "combat/player-weapon-runtime.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "actor/player-ai.h"
#include "npc/npc.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "camera.h"
#include "entities/player.h"
#include "combat/weapon-registry.h"
#include "config/movement-config.h"
#include "devtools/terminal.h"
#include "gamemode/gamemode.h"
#include "input/input-frame.h"
#include "network/community-match-client.h"
#include "network/community-server-config.h"
#include "network/multiplayer-context.h"
#include "npc/npc-difficulty-config.h"
#include "npc/npc-nav-graph.h"
#include "npc/npc-navigation.h"
#include "npc/npc-navigator.h"
#include "npc/npc-targeting.h"
#include "physics/movement/movement-conversion.h"
#include "physics/movement/movement-step.h"
#include "physics/movement/physics-collision.h"
#include "physics/config.h"
#include "terminal/terminal-state.h"
#include "debug/structured-log.h"

namespace {

bool gActive = false;
std::string gMeleeWeapon;
std::vector<glm::vec3> gRoute;
size_t gRouteIndex = 0;
uint32_t gRouteTargetId = 0;
glm::vec3 gRouteGoal{0.0f};
uint32_t gRoutePlanTick = 0;
uint32_t gLastSpawnGeneration = 0;
uint32_t gLatchedTargetId = 0;
uint64_t gLastFallLogMs = 0;
glm::vec3 gExploreGoal{0.0f};
uint32_t gExplorePlanTick = 0;
std::string gWeaponVisit;
uint32_t gWeaponVisitEndsTick = 0;
uint32_t gNextProgressCheckTick = 0;
glm::vec3 gProgressCheckPosition{0.0f};
int gNoProgressSamples = 0;
uint32_t gRecoveryUntilTick = 0;
glm::vec2 gRecoveryDirection{0.0f};
uint32_t gFreezeReleaseTick = 0;

// The controller is sampled from the render-thread networking phase every
// frame, while its decisions and reported tick only change at 60 Hz. Cache the
// built frame for the current simulation tick so retries within one tick do not
// repeat world probes, route queries, or logging.
bool gHasCachedFrame = false;
bool gCachedFrameConsumed = false;
uint32_t gCachedFrameTick = 0;
uint32_t gCachedFramePlayerId = 0;
uint32_t gCachedFrameSpawnGeneration = 0;
InputFrame gCachedFrame;

// Client-controller action state. The jump press is a short held pulse because
// the network transports only the held jump bit and the shared movement kernel
// derives the press edge from its transition. Hold-scaled charging is a
// movement-profile policy (only config/movement/movement-smash.json enables it),
// so this controller never holds for the charge window.
int gJumpHoldRemaining = 0;
int gJumpHoldTotal = 0;
uint32_t gLastJumpPulseTick = 0;
uint32_t gJumpCommitUntilTick = 0;
uint32_t gLastDashTick = 0;
uint32_t gRocketJumpUntilTick = 0;
uint32_t gRocketJumpCooldownUntilTick = 0;
glm::vec2 gRocketJumpDirection{0.0f};
std::string gForcedWeapon;
uint32_t gForcedWeaponUntilTick = 0;
uint32_t gLastForcedEquipTick = 0;

enum class AimMode : uint8_t {
    Movement = 0,
    Enemy,
    Objective,
    RocketJump,
};

const char* aimModeName(AimMode mode)
{
    switch (mode) {
        case AimMode::Movement: return "movement";
        case AimMode::Enemy: return "enemy";
        case AimMode::Objective: return "objective";
        case AimMode::RocketJump: return "rocket_jump";
    }
    return "movement";
}

const char* jumpInputModeName(MovementJumpInputMode mode)
{
    return mode == MovementJumpInputMode::HoldScaled ? "hold_scaled" : "press";
}

uint64_t aiNowMs()
{
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

void resetRoute()
{
    gRoute.clear();
    gRouteIndex = 0;
    gRouteTargetId = 0;
    gRouteGoal = glm::vec3(0.0f);
    gRoutePlanTick = 0;
}

bool worldBlocks(const World& world, const glm::vec3& from, const glm::vec3& to);

struct TargetView {
    bool valid = false;
    uint32_t id = 0;
    int team = -1;
    glm::vec3 pos{0.0f};
    float distance = 0.0f;
};

int resolvedLocalTeam(const Player& player)
{
    if (player.matchTeam >= 0)
        return player.matchTeam;
    const uint8_t replicated =
        MimitaNet::CommunityMatchClient::instance().localTeam(
            MP_CONTEXT.localPlayerId);
    return replicated != 0xFF ? static_cast<int>(replicated) : -1;
}

int resolvedActorTeam(const Player& candidate, uint32_t candidateId)
{
    if (candidate.matchTeam >= 0)
        return candidate.matchTeam;
    const uint8_t replicated =
        MimitaNet::CommunityMatchClient::instance().teamForActor(candidateId);
    return replicated != 0xFF ? static_cast<int>(replicated) : -1;
}

// The client reads the same mode targeting policy the server uses. Configured
// team modes (payload/tdm/juggernaut) resolve hostility by replicated team;
// unconfigured modes keep the legacy npc-difficulty fallback.
NpcTargetingPolicy clientTargetingPolicy()
{
    const std::string& mode =
        MimitaNet::CommunityMatchClient::instance().mode();
    const Gamemode& gamemode = GamemodeRegistry::instance().get(mode);
    const bool knownMode = GamemodeRegistry::instance().has(mode);
    NpcTargetingPolicy policy;
    if (gamemode.npcTargeting.configured) {
        bool modeOk = false;
        policy.configured = true;
        policy.mode = npcTargetingModeFromString(
            gamemode.npcTargeting.mode, modeOk);
        if (!modeOk)
            policy.mode = NpcTargetingMode::Closest;
        policy.includePlayers = gamemode.npcTargeting.includePlayers;
        policy.includeNpcs = gamemode.npcTargeting.includeNpcs;
        return policy;
    }

    const auto& difficulty = NpcDifficultyConfig::instance().settings();
    policy.configured = false;
    // A known mode with declared teams keeps team-strict hostility even when it
    // does not configure npc_targeting. A known mode without teams is
    // free-for-all, where the legacy player-targeting policy treats unknown
    // teams as hostile. An unknown mode stays team-strict so missing mode data
    // can never turn a teammate into a target.
    policy.mode = (knownMode && gamemode.teams.empty())
        ? NpcTargetingMode::Player : NpcTargetingMode::Closest;
    policy.includePlayers = true;
    policy.includeNpcs = difficulty.damageOtherNpcs;
    return policy;
}

bool hostile(const Player& player, const Player& candidate,
             uint32_t candidateId, bool candidateIsNpc,
             const NpcTargetingPolicy& policy)
{
    if (candidate.dead || candidate.currentHp <= 0) return false;
    if (candidateIsNpc && !policy.includeNpcs) return false;
    if (!candidateIsNpc && !policy.includePlayers) return false;
    // Unknown team is never hostile in a configured team mode. The shared
    // predicate owns that rule so the client and server cannot disagree.
    return npcTargetingIsHostile(
        policy, resolvedLocalTeam(player),
        resolvedActorTeam(candidate, candidateId));
}

bool targetVisible(const World& world, const Player& player,
                   const Player& candidate)
{
    const glm::vec3 eye = player.pos + glm::vec3(0.0f, 0.0f, 1.35f);
    const glm::vec3 aim = candidate.pos + glm::vec3(0.0f, 0.0f, 0.85f);
    return !worldBlocks(world, eye, aim);
}

TargetView chooseTarget(const Player& player, const World& world)
{
    TargetView best;
    const NpcTargetingPolicy policy = clientTargetingPolicy();
    if (!gMeleeWeapon.empty() && gLatchedTargetId != 0) {
        const auto latch = [&](const std::unordered_map<uint32_t, Player>& map,
                               bool isNpc) {
            auto it = map.find(gLatchedTargetId);
            if (it == map.end() ||
                !hostile(player, it->second, it->first, isNpc, policy))
                return false;
            if (!targetVisible(world, player, it->second)) {
                gLatchedTargetId = 0;
                return false;
            }
            best.valid = true;
            best.id = it->first;
            best.team = resolvedActorTeam(it->second, it->first);
            best.pos = it->second.pos;
            best.distance = glm::length(it->second.pos - player.pos);
            // Keep a close target latched, but allow a freshly spawned near
            // target to take over when the latched one has drifted away. Six
            // metres is outside every focused melee weapon's contact volume.
            return best.distance <= 6.0f;
        };
        if (latch(MP_CONTEXT.remoteNpcs, true) ||
            latch(MP_CONTEXT.remotePlayers, false))
            return best;
        gLatchedTargetId = 0;
    }

    struct Candidate {
        const Player* actor = nullptr;
        uint32_t id = 0;
        float distance = 0.0f;
        float score = 0.0f;
    };
    std::vector<Candidate> candidates;
    const glm::vec3 mapExtent = world.collision().collisionMesh.boundsMax -
                                world.collision().collisionMesh.boundsMin;
    const float maxRange = std::max(glm::length(mapExtent), 60.0f);
    const auto consider = [&](const Player& candidate, uint32_t id,
                              bool isNpc) {
        if (id == MP_CONTEXT.localPlayerId) return;
        if (!hostile(player, candidate, id, isNpc, policy)) return;
        const glm::vec3 delta = candidate.pos - player.pos;
        const float distance = glm::length(delta);
        if (distance > maxRange) return;
        const glm::vec3 planar(delta.x, delta.y, 0.0f);
        const float len = glm::length(planar);
        float score = distance;
        if (len > 0.001f) {
            const glm::vec3 facing(std::cos(glm::radians(player.yaw)),
                                   std::sin(glm::radians(player.yaw)), 0.0f);
            score -= 0.75f * glm::dot(planar / len, facing);
        }
        candidates.push_back({&candidate, id, distance, score});
    };
    for (const auto& entry : MP_CONTEXT.remoteNpcs)
        consider(entry.second, entry.first, true);
    for (const auto& entry : MP_CONTEXT.remotePlayers)
        consider(entry.second, entry.first, false);
    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& a, const Candidate& b) {
                  return a.score < b.score;
              });

    // Cast only against the best few candidates; the nearest actor is often
    // behind cover and should not cause a per-tick raycast over every actor.
    constexpr size_t kMaxVisibilityChecks = 8;
    size_t checked = 0;
    for (const Candidate& candidate : candidates) {
        if (checked++ >= kMaxVisibilityChecks) break;
        if (!targetVisible(world, player, *candidate.actor)) continue;
        best.valid = true;
        best.id = candidate.id;
        best.team = resolvedActorTeam(*candidate.actor, candidate.id);
        best.pos = candidate.actor->pos;
        best.distance = candidate.distance;
        break;
    }
    // Keep the nearest known hostile as a pursuit goal when all candidates
    // are behind cover. buildFrame still blocks ranged fire until that target
    // has a clear world ray, so occlusion changes navigation, not authority.
    if (!best.valid && !candidates.empty()) {
        const Candidate& pursuit = candidates.front();
        best.valid = true;
        best.id = pursuit.id;
        best.team = resolvedActorTeam(*pursuit.actor, pursuit.id);
        best.pos = pursuit.actor->pos;
        best.distance = pursuit.distance;
    }
    if (!gMeleeWeapon.empty())
        gLatchedTargetId = best.valid && best.distance <= 15.0f ? best.id : 0;
    return best;
}

bool groundAhead(const World& world, const Player& player,
                 const glm::vec2& direction, float maxDrop, float& outGroundZ)
{
    if (glm::length(direction) < 0.001f) return false;
    const glm::vec3 forward =
        glm::normalize(glm::vec3(direction.x, direction.y, 0.0f));
    const glm::vec3 probe =
        player.pos + forward * 1.6f + glm::vec3(0.0f, 0.0f, 0.25f);
    outGroundZ = NpcNavigation::groundHeightAt(world, probe, 6.0f, 0.25f);
    return outGroundZ > -1.0e5f && outGroundZ >= player.pos.z - maxDrop;
}

bool groundAheadAt(const World& world, const Player& player,
                   const glm::vec2& direction, float distance,
                   float maxDrop, float& outGroundZ)
{
    if (glm::length(direction) < 0.001f) return false;
    const glm::vec3 forward =
        glm::normalize(glm::vec3(direction.x, direction.y, 0.0f));
    const glm::vec3 probe =
        player.pos + forward * distance + glm::vec3(0.0f, 0.0f, 0.25f);
    outGroundZ = NpcNavigation::groundHeightAt(world, probe, 8.0f, 0.25f);
    return outGroundZ > -1.0e5f && outGroundZ >= player.pos.z - maxDrop;
}

// Highest walkable surface above the player at a forward probe point. The
// plain ground probe starts one metre above the feet, so a knee/chest-high
// ledge top is invisible to it; this one searches upward by `searchUp`.
bool surfaceAheadHeight(const World& world, const Player& player,
                        const glm::vec2& direction, float distance,
                        float searchUp, float& outZ)
{
    if (glm::length(direction) < 0.001f) return false;
    const glm::vec3 forward =
        glm::normalize(glm::vec3(direction.x, direction.y, 0.0f));
    const glm::vec3 probe = player.pos + forward * distance +
        glm::vec3(0.0f, 0.0f, std::max(0.0f, searchUp) + 1.0f);
    const float search = std::max(0.0f, searchUp) + 2.0f;
    const float z = NpcNavigation::groundHeightAt(world, probe, search, 0.25f);
    if (z < -1.0e5f || z < player.pos.z - 0.5f)
        return false;
    glm::vec3 normal(0.0f, 0.0f, 1.0f);
    float surfaceZ = 0.0f;
    if (!NpcNavigation::groundNormalAt(world, probe, search, 0.25f,
                                       normal, surfaceZ))
        return false;
    if (normal.z < MAX_WALKABLE_SLOPE_DOT)
        return false;
    outZ = surfaceZ;
    return true;
}

// Capability comes from the active movement profile, not a fixed metre value.
// A HoldScaled profile starts at its minimum multiplier unless the controller
// deliberately holds the charge window; this client never does.
float clientJumpHeight(const Player& player, const MovementConfig& config)
{
    float velocity = movementScaledJumpVelocity(config, player.sizeScale);
    if (config.jumpInputMode == MovementJumpInputMode::HoldScaled)
        velocity *= std::max(0.0f, config.holdJumpMinMultiplier);
    const float gravity = std::fabs(config.gravityZ);
    if (velocity <= 0.0f || gravity <= 0.01f)
        return 0.0f;
    return (velocity * velocity) / (2.0f * gravity);
}

glm::vec2 avoidUnsafeGround(const World& world, const Player& player,
                            glm::vec2 desired, bool allowRouteDrop)
{
    if (!player.ground.onGround)
        return glm::vec2(0.0f);
    if (glm::length(desired) < 0.001f)
        return desired;
    desired = glm::normalize(desired);
    const float maxDrop = allowRouteDrop ? 8.0f : 3.0f;
    float groundZ = 0.0f;
    if (groundAhead(world, player, desired, maxDrop, groundZ))
        return desired;
    static const float angles[] = {25.0f, -25.0f, 50.0f, -50.0f,
                                   75.0f, -75.0f, 105.0f, -105.0f,
                                   140.0f, -140.0f, 180.0f};
    for (float degrees : angles) {
        const float radians = glm::radians(degrees);
        const glm::vec2 candidate(
            desired.x * std::cos(radians) - desired.y * std::sin(radians),
            desired.x * std::sin(radians) + desired.y * std::cos(radians));
        if (groundAhead(world, player, candidate, maxDrop, groundZ))
            return candidate;
    }
    return glm::vec2(0.0f);
}

NpcNavGraphSettings playerNavGraphSettings(const Player& player)
{
    const auto& difficulty = NpcDifficultyConfig::instance().settings();
    const MovementConfig& movement = MovementJsonConfig::instance().config();
    NpcNavGraphSettings settings;
    settings.chunkSize = difficulty.navGraphChunkSize;
    settings.cellSize = difficulty.navGraphCellSize;
    // The client controller consumes only routes.front(). Asking for the
    // extra equal-cost routes tripled A* work on the render thread with no
    // gameplay benefit (run 20261219_202000: 365 plans/60s, max 86.7 ms).
    settings.maxRoutes = 1;
    // Do not build the lazy global graph on the render thread: even one
    // atomic chunk build can cost 15-50 ms under load (run 20261219_205716,
    // BuildInput max 54.7 ms). The bounded local steering/traversal probe path
    // below owns client movement; the server NPC navigator keeps its own graph.
    settings.maxActiveChunks = 0;
    settings.maxDropHeight = difficulty.navGraphMaxDropHeight;
    settings.jumpHeight = std::max(0.0f, clientJumpHeight(player, movement));
    return settings;
}

// Shared route planning for a hostile target or the group objective. One owner
// so both callers keep the same nav-graph settings, replan cadence, and
// evidence shape.
void planRouteTo(const Player& player, const glm::vec3& goalPos, uint32_t goalId,
                 float goalDistance, bool objectiveGoal, const World& world)
{
    const uint32_t tick = (uint32_t)player.movementSimulationTick;
    // Replan on target identity change or the bounded interval. The previous
    // goalMoved bypass made a moving target replan almost every render frame
    // (365 queries and 3.47 s of main-thread planning in run 20261219_202000).
    if (gRouteTargetId == goalId && tick < gRoutePlanTick)
        return;

    const auto start = std::chrono::steady_clock::now();
    const std::vector<NpcNavRoute> routes = NpcNavGraph::instance().findRoutes(
        world, player.pos, goalPos, playerNavGraphSettings(player),
        MP_CONTEXT.localPlayerId, tick);
    const double milliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();

    gRoute.clear();
    gRouteIndex = 0;
    gRouteTargetId = goalId;
    gRouteGoal = goalPos;
    gRoutePlanTick = tick + 30u;
    if (!routes.empty() && routes.front().valid()) {
        gRoute = routes.front().points;
        if (gRoute.size() > 1 &&
            glm::length(glm::vec2(gRoute[0].x - player.pos.x,
                                  gRoute[0].y - player.pos.y)) < 1.5f)
            gRouteIndex = 1;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "player.ai.navplan", "player-ai",
        gRoute.empty() ? "no route; using local steering" : "route planned",
        tick, {{"target_id", goalId},
               {"objective_goal", objectiveGoal},
               {"target_distance", goalDistance},
               {"points", gRoute.size()},
               {"plan_ms", milliseconds},
               {"route_index", gRouteIndex}},
        __FILE__, __LINE__, __FUNCTION__);
}

void planRoute(const Player& player, const TargetView& target,
               const World& world)
{
    if (!target.valid) {
        resetRoute();
        return;
    }
    planRouteTo(player, target.pos, target.id, target.distance, false, world);
}

// The group objective (payload cart, or any replicated objective) is a route
// goal like a target, but it is not an actor and it moves. A reserved route id
// keeps replans from thrashing between the cart and a nearby hostile.
constexpr uint32_t kObjectiveRouteId = 0xFFFFFFFEu;

void planObjectiveRoute(const Player& player, const glm::vec3& goalPos,
                        float goalDistance, const World& world)
{
    planRouteTo(player, goalPos, kObjectiveRouteId, goalDistance, true, world);
}

// The client already replicates the objective position for the HUD. Payload
// exposes the cart; other modes expose the generic objective item.
bool playerObjectivePoint(const Player& player, glm::vec3& outPoint,
                          float& outDistance)
{
    const auto& client = MimitaNet::CommunityMatchClient::instance();
    const auto& hud = client.payloadHud();
    if (hud.active) {
        outPoint = hud.cartPosition;
    } else {
        const auto& objective = client.objective();
        if (!objective.active) return false;
        outPoint = objective.position;
    }
    outDistance = glm::length(outPoint - player.pos);
    return true;
}

bool chooseExploreGoal(const Player& player, const World& world,
                       glm::vec3& outGoal)
{
    const auto& mesh = world.collision().collisionMesh;
    if (mesh.triangles.empty()) return false;
    const glm::vec3 min = mesh.boundsMin;
    const glm::vec3 max = mesh.boundsMax;
    const float width = max.x - min.x;
    const float depth = max.y - min.y;
    const float height = max.z - min.z;
    if (width <= 1.0f || depth <= 1.0f) return false;
    const float insetX = std::clamp(width * 0.08f, 1.0f, 20.0f);
    const float insetY = std::clamp(depth * 0.08f, 1.0f, 20.0f);
    const glm::vec2 points[9] = {
        {min.x + insetX, min.y + insetY},
        {max.x - insetX, min.y + insetY},
        {min.x + insetX, max.y - insetY},
        {max.x - insetX, max.y - insetY},
        {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f},
        {(min.x + max.x) * 0.5f, min.y + insetY},
        {(min.x + max.x) * 0.5f, max.y - insetY},
        {min.x + insetX, (min.y + max.y) * 0.5f},
        {max.x - insetX, (min.y + max.y) * 0.5f},
    };
    float bestDistance = 6.0f;
    bool found = false;
    for (const glm::vec2& point : points) {
        const glm::vec3 probe(point.x, point.y, max.z + 10.0f);
        const float groundZ = NpcNavigation::groundHeightAt(
            world, probe, height + 60.0f, 2.0f);
        if (groundZ < -1.0e5f) continue;
        const glm::vec3 goal(point.x, point.y, groundZ + 0.1f);
        const float distance = glm::length(goal - player.pos);
        if (distance > bestDistance) {
            bestDistance = distance;
            outGoal = goal;
            found = true;
        }
    }
    return found;
}

bool planExploreRoute(const Player& player, const World& world)
{
    constexpr uint32_t kExploreRouteId = 0xFFFFFFFFu;
    const uint32_t tick = (uint32_t)player.movementSimulationTick;
    static uint32_t sLastExplorePlanTick = 0;
    if (sLastExplorePlanTick != 0 && tick >= sLastExplorePlanTick &&
        tick - sLastExplorePlanTick < 120u)
        return !gRoute.empty();
    // A plan is valid for its interval even if the route is empty. Without
    // this hard rate limit, an unreachable goal can replan and log every tick.
    if (gExplorePlanTick != 0 && tick < gExplorePlanTick)
        return !gRoute.empty();
    const bool goalReached = glm::length(player.pos - gExploreGoal) < 5.0f;
    const bool routeConsumed = !gRoute.empty() && gRouteIndex >= gRoute.size();
    const bool need = gRouteTargetId != kExploreRouteId ||
        tick >= gExplorePlanTick ||
        goalReached ||
        routeConsumed ||
        glm::length(gExploreGoal) < 0.001f;
    if (!need)
        return !gRoute.empty();

    if (goalReached || glm::length(gExploreGoal) < 0.001f) {
        glm::vec3 nextGoal{0.0f};
        if (!chooseExploreGoal(player, world, nextGoal)) {
            resetRoute();
            return false;
        }
        gExploreGoal = nextGoal;
    }

    const auto start = std::chrono::steady_clock::now();
    const std::vector<NpcNavRoute> routes = NpcNavGraph::instance().findRoutes(
        world, player.pos, gExploreGoal, playerNavGraphSettings(player),
        MP_CONTEXT.localPlayerId, tick);
    const double milliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();

    gRoute.clear();
    gRouteIndex = 0;
    gRouteTargetId = kExploreRouteId;
    gRouteGoal = gExploreGoal;
    gRoutePlanTick = tick + 120u;
    sLastExplorePlanTick = tick;
    if (!routes.empty() && routes.front().valid()) {
        gRoute = routes.front().points;
        if (gRoute.size() > 1 &&
            glm::length(glm::vec2(gRoute[0].x - player.pos.x,
                                  gRoute[0].y - player.pos.y)) < 1.5f)
            gRouteIndex = 1;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "player.ai.explore", "player-ai",
        gRoute.empty() ? "no exploration route; using local steering"
                       : "exploration route planned",
        tick,
        {{"player_id", MP_CONTEXT.localPlayerId},
         {"goal", {gExploreGoal.x, gExploreGoal.y, gExploreGoal.z}},
         {"distance", glm::length(gExploreGoal - player.pos)},
         {"points", gRoute.size()},
         {"plan_ms", milliseconds}},
        __FILE__, __LINE__, __FUNCTION__);
    return !gRoute.empty();
}

struct RouteTraversal {
    bool jump = false;
    bool dashJump = false;
    bool rocketJump = false;
    bool downDash = false;
};

bool followRoute(const Player& player, const MovementConfig& config,
                 glm::vec2& outDirection, RouteTraversal& outTraversal)
{
    const float jumpHeight = clientJumpHeight(player, config);
    while (gRouteIndex < gRoute.size()) {
        const glm::vec3& waypoint = gRoute[gRouteIndex];
        const float dx = waypoint.x - player.pos.x;
        const float dy = waypoint.y - player.pos.y;
        const float planar = std::sqrt(dx * dx + dy * dy);
        const float rise = waypoint.z - player.pos.z;
        if (planar <= 1.6f && rise <= 1.5f) {
            ++gRouteIndex;
            continue;
        }
        if (planar > 0.001f) outDirection = glm::vec2(dx, dy) / planar;
        if (rise > config.maximumStepHeight + 0.05f) {
            if (rise <= jumpHeight + 0.05f)
                outTraversal.jump = true;
            else if (config.dashEnabled)
                outTraversal.dashJump = true;
            else
                outTraversal.rocketJump = true;
        } else if (rise < -2.5f) {
            outTraversal.downDash = true;
        }
        return true;
    }
    return false;
}

int meleeLogicalSlot(const std::string& weaponId)
{
    auto& config = MimitaNet::CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    const int weaponSetId = MP_CONTEXT.communityWeaponSetId > 0
        ? MP_CONTEXT.communityWeaponSetId : 1;
    return config.slotForWeapon(weaponSetId, weaponId);
}

bool worldBlocks(const World& world, const glm::vec3& from, const glm::vec3& to)
{
    glm::vec3 delta = to - from;
    const float distance = glm::length(delta);
    if (distance < 0.5f) return false;
    delta /= distance;
    float hitDistance = distance;
    glm::vec3 normal(0.0f);
    if (!rayTraverseGridCells(world, from, delta, distance, hitDistance, &normal))
        return false;
    if (hitDistance <= 0.1f || hitDistance >= distance - 0.3f)
        return false;
    if (normal.z < 0.0f)
        normal = -normal;
    // A walkable ramp is terrain, not a wall. Only a non-walkable face blocks.
    return normal.z <= MAX_WALKABLE_SLOPE_DOT;
}

glm::vec2 avoidWalls(const World& world, const Player& player,
                     glm::vec2 desired)
{
    if (glm::length(desired) < 0.001f) return desired;
    desired = glm::normalize(desired);
    const auto blockedAt = [&](glm::vec2 direction, float z) {
        const glm::vec3 origin(player.pos.x, player.pos.y, z);
        const glm::vec3 to = origin + glm::vec3(direction.x, direction.y, 0.0f) * 2.5f;
        return worldBlocks(world, origin, to);
    };
    const auto clear = [&](glm::vec2 direction) {
        // A low walkable lip/ramp must not read as a full wall. A tall wall
        // blocks both the foot-level and chest-level probes.
        return !(blockedAt(direction, player.pos.z - 1.2f) &&
                 blockedAt(direction, player.pos.z + 0.4f));
    };
    if (clear(desired)) return desired;
    static const float angles[] = {25.0f, -25.0f, 50.0f, -50.0f,
                                   75.0f, -75.0f, 105.0f, -105.0f,
                                   140.0f, -140.0f};
    for (float degrees : angles) {
        const float radians = glm::radians(degrees);
        const glm::vec2 candidate(
            desired.x * std::cos(radians) - desired.y * std::sin(radians),
            desired.x * std::sin(radians) + desired.y * std::cos(radians));
        if (clear(candidate)) return candidate;
    }
    // Every candidate sees walkable terrain or a low lip; let the shared
    // movement solver climb it instead of reversing or oscillating.
    return desired;
}

// Geometry-driven traversal decision. The controller only requests an action
// the active movement profile can actually make; no modulo timers.
struct TraversalProbe {
    bool jump = false;
    bool doubleJump = false;
    bool dashJump = false;
    bool rocketJump = false;
    bool blockedRise = false;
    bool gap = false;
};

TraversalProbe probeTraversal(const World& world, const Player& player,
                              const glm::vec2& direction,
                              const MovementConfig& config,
                              bool allowRocketJump)
{
    TraversalProbe out;
    if (!player.ground.onGround || glm::length(direction) < 0.001f)
        return out;
    const glm::vec2 dir = glm::normalize(direction);
    const float jumpHeight = clientJumpHeight(player, config);
    if (jumpHeight <= 0.001f)
        return out;
    const float step = std::max(0.25f, config.maximumStepHeight);

    float nearZ = 0.0f;
    const bool nearGround = groundAheadAt(
        world, player, dir, 1.4f, 2.5f, nearZ);
    if (!nearGround) {
        float farZ = 0.0f;
        if (groundAheadAt(world, player, dir, 4.5f, 8.0f, farZ) &&
            farZ >= player.pos.z - 3.0f) {
            out.gap = true;
            out.blockedRise = true;
            if (config.dashEnabled)
                out.dashJump = true;
            else
                out.jump = true;
            return out;
        }
    }

    float aheadZ = 0.0f;
    const float searchUp = std::max(jumpHeight + 0.5f, 6.0f);
    if (surfaceAheadHeight(world, player, dir, 2.4f, searchUp, aheadZ)) {
        const float rise = aheadZ - player.pos.z;
        if (rise > step + 0.05f) {
            out.blockedRise = true;
            const float doubleReach = jumpHeight * 1.8f;
            if (rise <= jumpHeight + 0.05f) {
                out.jump = true;
            } else if (rise <= doubleReach + 0.05f) {
                out.jump = true;
                out.doubleJump = true;
            } else if (allowRocketJump) {
                out.rocketJump = true;
            } else {
                out.blockedRise = false;
            }
            return out;
        }
    }

    // A low lip can be hidden from the ground probe; if the foot is blocked
    // but the chest is clear, the rise is jumpable. A tall wall stays a wall.
    const glm::vec3 foot(player.pos.x, player.pos.y, player.pos.z - 1.0f);
    const glm::vec3 chest(player.pos.x, player.pos.y, player.pos.z + 0.5f);
    const glm::vec3 forward(dir.x, dir.y, 0.0f);
    const bool footBlocked = worldBlocks(world, foot, foot + forward * 2.2f);
    const bool chestBlocked = worldBlocks(world, chest, chest + forward * 2.2f);
    if (footBlocked && !chestBlocked) {
        out.jump = true;
        out.blockedRise = true;
    }
    return out;
}

void applySmoothAim(Camera& camera, float targetYaw, float targetPitch)
{
    static auto last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last).count();
    last = now;
    dt = std::clamp(dt, 0.0f, 0.05f);
    if (dt <= 0.0f) return;

    float deltaYaw = targetYaw - camera.yaw;
    while (deltaYaw > 180.0f) deltaYaw -= 360.0f;
    while (deltaYaw < -180.0f) deltaYaw += 360.0f;
    constexpr float kMaxTurnDegreesPerSecond = 720.0f;
    const float maxStep = kMaxTurnDegreesPerSecond * dt;
    const float yawStep = std::clamp(deltaYaw, -maxStep, maxStep);
    const float pitchStep = std::clamp(targetPitch - camera.pitch, -maxStep, maxStep);
    camera.yaw += yawStep;
    camera.pitch = std::clamp(camera.pitch + pitchStep, -89.0f, 89.0f);
    camera.updateVectors();
}

bool usableWeapon(const Player& player, const std::string& id)
{
    if (id.empty() || id == "nothing") return false;
    auto it = player.weaponRuntimeState().runtimes.find(id);
    if (it == player.weaponRuntimeState().runtimes.end()) return false;
    const WeaponDefinition* def = WeaponRegistry::instance().get(id);
    if (!def) return false;
    if (def->magazineSize <= 0) return true; // continuous-contact melee
    return it->second.currentAmmo > 0 || it->second.reserveAmmo > 0;
}

float equippedAimRange(const Player& player)
{
    const WeaponDefinition* def =
        WeaponRegistry::instance().get(player.equippedWeaponId);
    if (!def)
        return 60.0f;
    switch (def->behaviorType) {
        case WeaponBehaviorType::Melee:
        case WeaponBehaviorType::Swordsword:
        case WeaponBehaviorType::QuickHit:
        case WeaponBehaviorType::SpyKnife:
            return 5.0f;
        default:
            break;
    }
    if (def->projectileSpeed > 0.0f && def->projectileLifetime > 0.0f)
        return std::clamp(def->projectileSpeed * def->projectileLifetime + 2.0f,
                          8.0f, 120.0f);
    return 60.0f;
}

std::string usableRocketWeapon(const Player& player)
{
    std::string best;
    for (const auto& entry : player.weaponRuntimeState().runtimes) {
        if (!usableWeapon(player, entry.first))
            continue;
        const WeaponDefinition* def = WeaponRegistry::instance().get(entry.first);
        if (!def)
            continue;
        if (def->behaviorType != WeaponBehaviorType::RocketLauncher &&
            def->behaviorType != WeaponBehaviorType::Projectile)
            continue;
        if (entry.first.find("rocket") != std::string::npos)
            return entry.first;
        if (best.empty())
            best = entry.first;
    }
    return best;
}

void forceEquipWeapon(const Player& player, const std::string& weaponId)
{
    if (weaponId.empty() || player.equippedWeaponId == weaponId)
        return;
    const uint32_t tick = static_cast<uint32_t>(player.movementSimulationTick);
    if (gLastForcedEquipTick != 0 && tick < gLastForcedEquipTick + 20u)
        return;
    if (!usableWeapon(player, weaponId))
        return;
    gLastForcedEquipTick = tick;
    Terminal::instance().execute("equipweapon " + weaponId);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "player.ai.equip", "player-ai", "forced traversal equip",
        tick,
        {{"player_id", MP_CONTEXT.localPlayerId},
         {"from", player.equippedWeaponId},
         {"to", weaponId},
         {"forced_traversal", true}},
        __FILE__, __LINE__, __FUNCTION__);
}

constexpr int kJumpPressTicks = 3;

void startJumpPulse(uint32_t tick)
{
    if (gJumpHoldRemaining > 0)
        return;
    gJumpHoldTotal = kJumpPressTicks;
    gJumpHoldRemaining = kJumpPressTicks;
    gLastJumpPulseTick = tick;
}

std::string chooseWeapon(const Player& player, const TargetView& target)
{
    if (!gForcedWeapon.empty() &&
        gForcedWeaponUntilTick > player.movementSimulationTick &&
        usableWeapon(player, gForcedWeapon))
        return gForcedWeapon;
    if (!gMeleeWeapon.empty())
        return usableWeapon(player, gMeleeWeapon) ? gMeleeWeapon : std::string();

    // Visit the actor's resolved weapon runtimes rather than a hard-coded
    // subset. The server still owns equip, ammo, cadence, and damage checks;
    // this only ensures the AI actually tries every usable weapon in its set.
    std::vector<std::string> available;
    available.reserve(player.weaponRuntimeState().runtimes.size());
    for (const auto& entry : player.weaponRuntimeState().runtimes) {
        if (usableWeapon(player, entry.first))
            available.push_back(entry.first);
    }
    std::sort(available.begin(), available.end());
    if (available.empty()) {
        gWeaponVisit.clear();
        return {};
    }

    const uint32_t tick = static_cast<uint32_t>(player.movementSimulationTick);
    const bool visitExpired = gWeaponVisit.empty() ||
        tick >= gWeaponVisitEndsTick || !usableWeapon(player, gWeaponVisit);
    if (!visitExpired)
        return gWeaponVisit;

    const auto current = std::find(available.begin(), available.end(),
                                   player.equippedWeaponId);
    size_t start = current == available.end()
        ? 0u : (static_cast<size_t>(current - available.begin()) + 1u) % available.size();
    // Prefer legal weapons that fit the current range when several are
    // available, while continuing through the complete set over time.
    for (size_t offset = 0; offset < available.size(); ++offset) {
        const std::string& candidate = available[(start + offset) % available.size()];
        const bool explosive = candidate.find("rocket") != std::string::npos ||
                               candidate.find("grenade") != std::string::npos;
        if (target.distance < 5.0f && explosive)
            continue;
        gWeaponVisit = candidate;
        gWeaponVisitEndsTick = tick + 180u;
        return gWeaponVisit;
    }
    gWeaponVisit = available[start];
    gWeaponVisitEndsTick = tick + 180u;
    return gWeaponVisit;
}

void maybeEquipWeapon(const Player& player, const TargetView& target)
{
    static uint64_t lastAttemptTick = 0;
    const uint64_t tick = player.movementSimulationTick;
    if (tick < lastAttemptTick + 90u) return;
    const std::string from = player.equippedWeaponId;
    const std::string wanted = chooseWeapon(player, target);
    if (wanted.empty() || wanted == from) return;
    lastAttemptTick = tick;
    const int logicalSlot = meleeLogicalSlot(wanted);
    if (logicalSlot > 0 && !gMeleeWeapon.empty())
        Terminal::instance().execute("equipslot " + std::to_string(logicalSlot));
    else
        Terminal::instance().execute("equipweapon " + wanted);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "player.ai.equip", "player-ai", "normal equip command",
        (uint32_t)tick,
        {{"player_id", MP_CONTEXT.localPlayerId},
         {"from", from},
         {"to", wanted},
         {"logical_slot", logicalSlot},
         {"forced_melee", !gMeleeWeapon.empty()},
         {"target_distance", target.distance}},
        __FILE__, __LINE__, __FUNCTION__);
}

void checkPlayerFall(const Player& player, const World& world, uint32_t tick)
{
    const uint32_t generation = MP_CONTEXT.lastKnownSpawnGeneration;
    const bool hadGeneration = gLastSpawnGeneration != 0 && generation != 0;
    const bool respawned = hadGeneration && generation != gLastSpawnGeneration;
    const bool belowMap = !world.collision().collisionMesh.triangles.empty() &&
        player.pos.z < world.collision().collisionMesh.boundsMin.z - 2.0f;
    if (gLastSpawnGeneration == 0 && generation != 0)
        gLastSpawnGeneration = generation;
    const uint64_t now = aiNowMs();
    if ((respawned || belowMap || player.dead) && now - gLastFallLogMs >= 2000)
    {
        gLastFallLogMs = now;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Errors,
            "player.ai.fall_detected", "player-ai",
            belowMap ? "player below the map floor"
                     : (respawned ? "player respawned during AI mode"
                                  : "player died during AI mode"),
            tick,
            {{"player_id", MP_CONTEXT.localPlayerId},
             {"reason", belowMap ? "below_map"
                                 : (respawned ? "respawned" : "dead")},
             {"position", {player.pos.x, player.pos.y, player.pos.z}},
             {"spawn_generation", generation},
             {"previous_spawn_generation", gLastSpawnGeneration},
             {"dead", player.dead},
             {"weapon", gMeleeWeapon}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    gLastSpawnGeneration = generation;
}

} // namespace

namespace PlayerAiController {

bool active() { return gActive; }

void setActive(bool enabled)
{
    gActive = enabled;
    gHasCachedFrame = false;
    gCachedFrameConsumed = false;
    if (!enabled) {
        gMeleeWeapon.clear();
        gLatchedTargetId = 0;
        resetRoute();
        gWeaponVisit.clear();
        gWeaponVisitEndsTick = 0;
        gNextProgressCheckTick = 0;
        gNoProgressSamples = 0;
        gRecoveryUntilTick = 0;
        gFreezeReleaseTick = 0;
        gExploreGoal = glm::vec3(0.0f);
        gExplorePlanTick = 0;
        gJumpHoldRemaining = 0;
        gJumpHoldTotal = 0;
        gLastJumpPulseTick = 0;
        gJumpCommitUntilTick = 0;
        gLastDashTick = 0;
        gRocketJumpUntilTick = 0;
        gRocketJumpCooldownUntilTick = 0;
        gRocketJumpDirection = glm::vec2(0.0f);
        gForcedWeapon.clear();
        gForcedWeaponUntilTick = 0;
        gLastForcedEquipTick = 0;
    }
}

void setMeleeWeapon(const std::string& weaponId)
{
    gMeleeWeapon = weaponId;
    gHasCachedFrame = false;
    gCachedFrameConsumed = false;
    gLatchedTargetId = 0;
    resetRoute();
    gExploreGoal = glm::vec3(0.0f);
    gExplorePlanTick = 0;
    gWeaponVisit.clear();
    gWeaponVisitEndsTick = 0;
    gJumpHoldRemaining = 0;
    gJumpHoldTotal = 0;
    gJumpCommitUntilTick = 0;
    gRocketJumpUntilTick = 0;
    gRocketJumpCooldownUntilTick = 0;
    gForcedWeapon.clear();
    gForcedWeaponUntilTick = 0;
    gLastForcedEquipTick = 0;
}

const std::string& meleeWeapon() { return gMeleeWeapon; }

InputFrame buildFrame(const Player& player, Camera& camera,
                      const World& world)
{
    const uint32_t tick = (uint32_t)player.movementSimulationTick;
    const uint32_t playerId = MP_CONTEXT.localPlayerId;
    InputFrame frame;
    if (gActive)
        checkPlayerFall(player, world, tick);
    if (!gActive || player.dead) {
        gHasCachedFrame = false;
        gCachedFrameConsumed = false;
        return frame;
    }
    if (gHasCachedFrame && gCachedFrameTick == tick &&
        gCachedFramePlayerId == playerId &&
        gCachedFrameSpawnGeneration == MP_CONTEXT.lastKnownSpawnGeneration) {
        InputFrame cached = gCachedFrame;
        if (gCachedFrameConsumed) {
            // One-shot edges belong to the fixed tick that created them; keep
            // held bits for the render frames inside the same tick.
            cached.jumpPressed = false;
            cached.dashPressed = false;
            cached.downDashPressed = false;
            cached.freezePressed = false;
            cached.reloadPressed = false;
        } else {
            gCachedFrameConsumed = true;
        }
        return cached;
    }

    const TargetView target = chooseTarget(player, world);
    const MovementConfig& movement = MovementJsonConfig::instance().config();
    const WeaponDefinition* equippedDefinition =
        WeaponRegistry::instance().get(player.equippedWeaponId);
    const bool equippedMelee = equippedDefinition &&
        (equippedDefinition->behaviorType == WeaponBehaviorType::Melee ||
         equippedDefinition->behaviorType == WeaponBehaviorType::Swordsword ||
         equippedDefinition->behaviorType == WeaponBehaviorType::QuickHit ||
         equippedDefinition->behaviorType == WeaponBehaviorType::SpyKnife);
    const bool meleeMode = !gMeleeWeapon.empty() || equippedMelee;
    if (target.valid && target.distance <= 2.5f)
        resetRoute();

    const glm::vec3 eye = player.pos + glm::vec3(0.0f, 0.0f, 1.35f);
    const glm::vec3 aimPoint = target.pos + glm::vec3(0.0f, 0.0f, 0.85f);
    const bool hasLineOfSight = target.valid && !worldBlocks(world, eye, aimPoint);
    const float aimRange = meleeMode ? 5.0f : equippedAimRange(player);
    const bool canEngage = target.valid && hasLineOfSight &&
        target.distance <= aimRange;

    const int localTeam = resolvedLocalTeam(player);
    const bool targetIsTeammate = target.valid && localTeam >= 0 &&
        target.team == localTeam;

    glm::vec3 objectivePos(0.0f);
    float objectiveDistance = 0.0f;
    const bool objectiveKnown = playerObjectivePoint(player, objectivePos,
                                                     objectiveDistance);
    // The group objective is the movement goal whenever it is known, even while
    // a fight is visible. Combat is an aim/strafe overlay, not a travel goal.
    const bool objectiveFar = objectiveKnown && objectiveDistance > 3.0f;

    float desiredYaw = camera.yaw;
    float desiredPitch = camera.pitch;
    glm::vec3 aimDirection(std::cos(glm::radians(camera.yaw)),
                           std::sin(glm::radians(camera.yaw)), 0.0f);
    glm::vec2 worldMove(0.0f);
    bool followingRoute = false;
    bool exploring = false;
    RouteTraversal routeTraversal;

    if (objectiveFar)
        planObjectiveRoute(player, objectivePos, objectiveDistance, world);
    else if (!objectiveKnown && target.valid && target.distance > 2.5f &&
             (meleeMode || !hasLineOfSight))
        planRoute(player, target, world);

    if (objectiveFar) {
        glm::vec2 routeDirection(0.0f);
        followingRoute = followRoute(player, movement, routeDirection,
                                     routeTraversal);
        if (followingRoute)
            worldMove = routeDirection;
    }
    if (!followingRoute && !objectiveKnown && target.valid &&
        target.distance > 2.5f && !canEngage) {
        planRoute(player, target, world);
        glm::vec2 targetDirection(0.0f);
        RouteTraversal targetTraversal;
        if (followRoute(player, movement, targetDirection, targetTraversal)) {
            worldMove = targetDirection;
            followingRoute = true;
            routeTraversal = targetTraversal;
        }
    }
    if (!followingRoute && !objectiveKnown && !target.valid) {
        planExploreRoute(player, world);
        glm::vec2 exploreDirection(0.0f);
        RouteTraversal exploreTraversal;
        if (followRoute(player, movement, exploreDirection, exploreTraversal)) {
            worldMove = exploreDirection;
            followingRoute = true;
            exploring = true;
            routeTraversal = exploreTraversal;
        } else {
            worldMove = glm::vec2(std::cos(glm::radians(camera.yaw)),
                                  std::sin(glm::radians(camera.yaw)));
        }
    }
    if (!followingRoute && objectiveKnown) {
        worldMove = glm::vec2(objectivePos.x - player.pos.x,
                              objectivePos.y - player.pos.y);
        if (glm::length(worldMove) > 0.001f)
            worldMove = glm::normalize(worldMove);
    }

    // Combat is an overlay on the movement goal. The route/objective direction
    // stays authoritative; combat only adds an aim/strafe component. This is
    // the fix for the old behavior where a visible fight with line of sight
    // cancelled route planning and left the client walking into walls.
    if (target.valid) {
        glm::vec2 planar(target.pos.x - player.pos.x,
                         target.pos.y - player.pos.y);
        const float planarDistance = glm::length(planar);
        if (planarDistance > 0.001f) {
            planar /= planarDistance;
            const glm::vec2 strafe(-planar.y, planar.x);
            const float strafePhase =
                std::sin((float)player.movementSimulationTick * 0.035f);
            glm::vec2 combat(0.0f);
            if (meleeMode && hasLineOfSight && target.distance < 8.0f) {
                if (target.distance > 1.8f)
                    combat = planar;
                else if (target.distance < 0.8f)
                    combat = -planar * 0.6f;
                else
                    combat = strafe * (0.6f * strafePhase);
            } else if (canEngage) {
                if (target.distance > 6.0f)
                    combat = planar + strafe * (0.35f * strafePhase);
                else if (target.distance < 2.4f)
                    combat = -planar + strafe * (0.5f * strafePhase);
                else
                    combat = strafe * strafePhase + planar * 0.15f;
            } else if (!followingRoute && !objectiveKnown &&
                       target.distance > 6.0f) {
                combat = planar;
            }
            if (glm::length(combat) > 0.001f) {
                combat = glm::normalize(combat);
                if (followingRoute) {
                    worldMove = glm::normalize(worldMove * 0.72f +
                                               combat * 0.28f);
                } else if (objectiveKnown) {
                    worldMove = glm::normalize(worldMove * 0.55f +
                                               combat * 0.45f);
                } else {
                    worldMove = combat;
                }
            }
        }
    }

    const std::string rocketWeapon = usableRocketWeapon(player);
    TraversalProbe probe;
    if (player.ground.onGround && glm::length(worldMove) > 0.001f &&
        ((tick + playerId) % 4u) == 0u) {
        probe = probeTraversal(world, player, worldMove, movement,
                               !rocketWeapon.empty());
    }
    const bool traversalFeasible =
        probe.jump || probe.dashJump || probe.rocketJump ||
        tick < gJumpCommitUntilTick;
    if (!traversalFeasible)
        worldMove = avoidWalls(world, player, worldMove);
    if (meleeMode && !traversalFeasible)
        worldMove = avoidUnsafeGround(world, player, worldMove, followingRoute);

    const bool airborne = !player.ground.onGround;
    bool airStrafe = false;
    if (airborne && glm::length(worldMove) > 0.001f) {
        // Air strafe follows the movement goal/route, not a target. It must
        // work with no enemy and extend jumps across gaps.
        const glm::vec2 forward = glm::normalize(worldMove);
        const glm::vec2 side(-forward.y, forward.x);
        const float phase = std::sin(
            static_cast<float>(tick) * 0.045f +
            static_cast<float>(MP_CONTEXT.localPlayerId % 7u));
        worldMove = glm::normalize(worldMove +
                                   side * (phase >= 0.0f ? 0.8f : -0.8f));
        airStrafe = true;
    }

    // Detect sustained lack of progress and deliberately break the steering
    // symmetry that can keep the controller grinding against a corner. Every
    // recovery direction still passes the same world and ground probes as
    // ordinary navigation; jump/dash remain normal shared inputs.
    if (gNextProgressCheckTick == 0) {
        gNextProgressCheckTick = tick + 60u;
        gProgressCheckPosition = player.pos;
    } else if (tick >= gNextProgressCheckTick) {
        const float progress = glm::length(glm::vec2(
            player.pos.x - gProgressCheckPosition.x,
            player.pos.y - gProgressCheckPosition.y));
        if (glm::length(worldMove) > 0.1f && progress < 0.35f &&
            !player.freeze.freezeActive)
            ++gNoProgressSamples;
        else
            gNoProgressSamples = 0;

        gProgressCheckPosition = player.pos;
        gNextProgressCheckTick = tick + 60u;
        if (gNoProgressSamples >= 2) {
            const float angles[] = {90.0f, -90.0f, 135.0f, -135.0f, 180.0f};
            glm::vec2 base = glm::length(worldMove) > 0.001f
                ? glm::normalize(worldMove)
                : glm::vec2(std::cos(glm::radians(camera.yaw)),
                            std::sin(glm::radians(camera.yaw)));
            bool foundEscape = false;
            for (const float degrees : angles) {
                const float radians = glm::radians(degrees);
                const glm::vec2 candidate(
                    base.x * std::cos(radians) - base.y * std::sin(radians),
                    base.x * std::sin(radians) + base.y * std::cos(radians));
                const glm::vec3 eye(player.pos.x, player.pos.y,
                                    player.pos.z + 0.4f);
                const glm::vec3 end = eye +
                    glm::vec3(candidate.x, candidate.y, 0.0f) * 2.5f;
                if (worldBlocks(world, eye, end))
                    continue;
                float groundZ = 0.0f;
                if (player.ground.onGround &&
                    !groundAhead(world, player, candidate, 3.0f, groundZ))
                    continue;
                gRecoveryDirection = candidate;
                foundEscape = true;
                break;
            }
            if (!foundEscape)
                gRecoveryDirection = -base;
            gRecoveryUntilTick = tick + 45u;
            gNoProgressSamples = 0;
            routeTraversal.jump = true;
        }
    }
    const bool progressRecovery = tick < gRecoveryUntilTick;
    if (progressRecovery && glm::length(gRecoveryDirection) > 0.001f) {
        worldMove = gRecoveryDirection;
        followingRoute = false;
        routeTraversal.jump = true;
    }

    // Keep a little space from known teammates so they can take distinct
    // approach lanes. This uses the same resolved team as target hostility.
    glm::vec2 teammateSpacing(0.0f);
    int nearbyTeammates = 0;
    const auto addTeammateSpacing = [&](const Player& actor, uint32_t actorId) {
        if (actorId == playerId || actor.dead || actor.currentHp <= 0 ||
            localTeam < 0)
            return;
        if (resolvedActorTeam(actor, actorId) != localTeam)
            return;
        const glm::vec2 away(player.pos.x - actor.pos.x,
                             player.pos.y - actor.pos.y);
        const float distance = glm::length(away);
        if (distance <= 0.001f || distance >= 3.5f)
            return;
        teammateSpacing += (away / distance) * ((3.5f - distance) / 3.5f);
        ++nearbyTeammates;
    };
    for (const auto& entry : MP_CONTEXT.remotePlayers)
        addTeammateSpacing(entry.second, entry.first);
    for (const auto& entry : MP_CONTEXT.remoteNpcs)
        addTeammateSpacing(entry.second, entry.first);
    if (!meleeMode && nearbyTeammates > 0 && glm::length(worldMove) > 0.001f) {
        worldMove += teammateSpacing * 0.35f;
        if (glm::length(worldMove) > 0.001f)
            worldMove = glm::normalize(worldMove);
        if (!traversalFeasible)
            worldMove = avoidWalls(world, player, worldMove);
    }

    // Rocket-jump commit: only when geometry needs more than a jump and a
    // rocket-family weapon is usable. The shared weapon/explosion owner still
    // applies the launch; this controller only aims and fires normal input.
    const auto teammateWithin = [&](const glm::vec3& point, float radius) {
        if (localTeam < 0)
            return false;
        const auto check = [&](const std::unordered_map<uint32_t, Player>& map) {
            for (const auto& entry : map) {
                const Player& actor = entry.second;
                if (entry.first == playerId || actor.dead ||
                    actor.currentHp <= 0)
                    continue;
                if (resolvedActorTeam(actor, entry.first) != localTeam)
                    continue;
                if (glm::length(actor.pos - point) < radius)
                    return true;
            }
            return false;
        };
        return check(MP_CONTEXT.remotePlayers) || check(MP_CONTEXT.remoteNpcs);
    };
    const glm::vec2 rocketDirection = glm::length(worldMove) > 0.001f
        ? glm::normalize(worldMove)
        : glm::vec2(std::cos(glm::radians(camera.yaw)),
                    std::sin(glm::radians(camera.yaw)));
    const glm::vec3 rocketBlastPoint = player.pos -
        glm::vec3(rocketDirection.x, rocketDirection.y, 0.0f) * 1.5f;
    const bool rocketReady = !rocketWeapon.empty() &&
        player.currentHp * 2 >= player.maxHp &&
        !teammateWithin(rocketBlastPoint, 4.0f) &&
        (gRocketJumpCooldownUntilTick == 0 ||
         tick >= gRocketJumpCooldownUntilTick);
    const bool rocketRequested =
        (probe.rocketJump || routeTraversal.rocketJump) && rocketReady;
    if (rocketRequested && gRocketJumpUntilTick <= tick) {
        gRocketJumpDirection = rocketDirection;
        gRocketJumpUntilTick = tick + 36u;
        gRocketJumpCooldownUntilTick = tick + 120u;
        gForcedWeapon = rocketWeapon;
        gForcedWeaponUntilTick = tick + 48u;
        startJumpPulse(tick);
    }
    if (tick < gRocketJumpUntilTick) {
        if (player.equippedWeaponId != gForcedWeapon)
            forceEquipWeapon(player, gForcedWeapon);
    }
    const bool rocketActive = tick < gRocketJumpUntilTick;
    const bool rocketFiring = rocketActive && !gForcedWeapon.empty() &&
        player.equippedWeaponId == gForcedWeapon;

    // One aim-mode decision: enemy only when hostile, visible, and in the
    // equipped weapon's range; otherwise objective or movement.
    AimMode aimMode = AimMode::Movement;
    if (rocketActive) {
        aimMode = AimMode::RocketJump;
        glm::vec2 dir = gRocketJumpDirection;
        if (glm::length(dir) < 0.001f)
            dir = glm::vec2(1.0f, 0.0f);
        desiredYaw = glm::degrees(std::atan2(-dir.y, -dir.x));
        desiredPitch = -55.0f;
        aimDirection = glm::vec3(-dir.x, -dir.y, -1.0f);
        if (glm::length(aimDirection) > 0.001f)
            aimDirection = glm::normalize(aimDirection);
    } else if (canEngage) {
        aimMode = AimMode::Enemy;
        glm::vec3 toTarget = aimPoint - eye;
        if (glm::length(toTarget) > 0.001f)
            aimDirection = glm::normalize(toTarget);
        desiredYaw = glm::degrees(std::atan2(aimDirection.y, aimDirection.x));
        desiredPitch = glm::degrees(std::asin(
            glm::clamp(aimDirection.z, -1.0f, 1.0f)));
        desiredPitch = glm::clamp(desiredPitch, -60.0f, 60.0f);
    } else if (airborne && glm::length(worldMove) > 0.001f) {
        aimMode = AimMode::Movement;
        desiredYaw = glm::degrees(std::atan2(worldMove.y, worldMove.x));
        desiredPitch = -4.0f;
        aimDirection = glm::normalize(glm::vec3(worldMove.x, worldMove.y, -0.07f));
    } else if (objectiveKnown) {
        aimMode = AimMode::Objective;
        glm::vec3 toObjective = objectivePos + glm::vec3(0.0f, 0.0f, 0.5f) - eye;
        if (glm::length(toObjective) > 0.001f) {
            aimDirection = glm::normalize(toObjective);
            desiredYaw = glm::degrees(std::atan2(aimDirection.y,
                                                 aimDirection.x));
            desiredPitch = glm::degrees(std::asin(
                glm::clamp(aimDirection.z, -1.0f, 1.0f)));
            desiredPitch = glm::clamp(desiredPitch, -45.0f, 45.0f);
        }
    } else if (glm::length(worldMove) > 0.001f) {
        aimMode = AimMode::Movement;
        desiredYaw = glm::degrees(std::atan2(worldMove.y, worldMove.x));
        desiredPitch = -4.0f;
    }
    applySmoothAim(camera, desiredYaw, desiredPitch);

    const bool objectiveFollowing = objectiveKnown && followingRoute &&
        objectiveDistance > 3.0f;

    // Bounded objective-following evidence: one record per change, then 1 Hz.
    static bool sLastObjectiveFollowing = false;
    if (objectiveFollowing != sLastObjectiveFollowing ||
        (objectiveFollowing && ((tick + playerId) % 60u) == 0u)) {
        sLastObjectiveFollowing = objectiveFollowing;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "player.ai.objective", "player-ai",
            objectiveFollowing ? "following the group objective"
                               : "not following the group objective",
            tick,
            {{"player_id", playerId},
             {"known", objectiveKnown},
             {"distance", objectiveKnown ? objectiveDistance : -1.0f},
             {"following", objectiveFollowing},
             {"route_nodes", gRoute.size() > gRouteIndex
                                 ? gRoute.size() - gRouteIndex : 0},
             {"target_id", target.id},
             {"target_distance", target.distance},
             {"aim_mode", aimModeName(aimMode)},
             {"target_is_teammate", targetIsTeammate},
             {"pos", {player.pos.x, player.pos.y, player.pos.z}},
             {"objective_pos", {objectivePos.x, objectivePos.y,
                                objectivePos.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (((tick + playerId) % 60u) == 0u) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "player.ai.state", "player-ai", target.valid ? "has_target" : "seeking",
            tick,
            {{"player_id", playerId},
             {"team", localTeam},
             {"target_id", target.id},
             {"target_team", target.team},
             {"target_is_teammate", targetIsTeammate},
             {"target_distance", target.distance},
             {"has_line_of_sight", hasLineOfSight},
             {"can_engage", canEngage},
             {"aim_mode", aimModeName(aimMode)},
             {"jump_input_mode", jumpInputModeName(movement.jumpInputMode)},
             {"move", {worldMove.x, worldMove.y}},
             {"aim_yaw", desiredYaw},
             {"camera_yaw", camera.yaw},
             {"aim_pitch", desiredPitch},
             {"camera_pitch", camera.pitch},
             {"body_yaw", player.yaw},
             {"camera_body_error_deg", std::remainder(camera.yaw - player.yaw, 360.0f)},
             {"pos", {player.pos.x, player.pos.y, player.pos.z}},
             {"melee_weapon", gMeleeWeapon},
             {"following_route", followingRoute},
             {"exploring", exploring},
             {"objective_known", objectiveKnown},
             {"objective_distance", objectiveKnown ? objectiveDistance : -1.0f},
             {"objective_following", objectiveFollowing},
             {"explore_goal", {gExploreGoal.x, gExploreGoal.y, gExploreGoal.z}},
             {"route_nodes", gRoute.size() > gRouteIndex
                                 ? gRoute.size() - gRouteIndex : 0},
             {"on_ground", player.ground.onGround}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    frame.moveX = worldMove.x;
    frame.moveY = worldMove.y;
    frame.movementPressed = glm::length(worldMove) > 0.001f;
    frame.movementJustPressed = frame.movementPressed;
    frame.lookYaw = camera.yaw;
    frame.lookPitch = camera.pitch;
    frame.camForward = camera.front;

    const glm::vec3 forward(std::cos(glm::radians(camera.yaw)),
                            std::sin(glm::radians(camera.yaw)), 0.0f);
    const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 0, 1)));
    frame.wishForward = glm::dot(glm::vec3(worldMove.x, worldMove.y, 0.0f), forward);
    frame.wishSide = glm::dot(glm::vec3(worldMove.x, worldMove.y, 0.0f), right);

    // Jump intent must be the held bit: the authoritative network input only
    // carries jumpHeld, and the movement owner derives the press edge from its
    // transition. A 3-tick pulse is a full-strength jump in Press profiles.
    const bool jumpRequested = routeTraversal.jump || probe.jump ||
        routeTraversal.dashJump || probe.dashJump || progressRecovery ||
        tick < gJumpCommitUntilTick;
    if (gJumpHoldRemaining == 0 && jumpRequested) {
        const bool canGroundJump = player.ground.onGround;
        const bool canAirJump = airborne && player.jump.airJumpArmed &&
            player.jump.airJumpsLeft > 0;
        if (canGroundJump || canAirJump) {
            startJumpPulse(tick);
            gJumpCommitUntilTick = tick + 30u;
        }
    }
    if (gJumpHoldRemaining > 0) {
        frame.jump = true;
        frame.jumpPressed = (gJumpHoldRemaining == gJumpHoldTotal);
        --gJumpHoldRemaining;
    }

    const bool dashRequested = routeTraversal.dashJump || probe.dashJump;
    if (dashRequested && player.dash.dashAvailable &&
        (gLastDashTick == 0 || tick >= gLastDashTick + 20u)) {
        frame.dashPressed = true;
        gLastDashTick = tick;
    }
    if ((routeTraversal.downDash || (airborne && progressRecovery)) &&
        player.vel.z < -1.0f && player.dash.downDashAvailable &&
        movement.downDashEnabled) {
        frame.downDashPressed = true;
    }

    const float planarSpeed = std::sqrt(player.vel.x * player.vel.x +
                                        player.vel.y * player.vel.y);
    if (gFreezeReleaseTick > tick) {
        frame.freezeHeld = true;
    } else if (canEngage && player.ground.onGround &&
               planarSpeed < 2.0f && target.distance < 18.0f &&
               player.freeze.freezeAvailable &&
               tick >= gFreezeReleaseTick + 120u) {
        // Freeze intentionally stops motion, so only spend it while already
        // nearly still and in a grounded firing engagement.
        frame.freezePressed = true;
        frame.freezeHeld = true;
        gFreezeReleaseTick = tick + 12u;
    } else if (!target.valid && progressRecovery && player.ground.onGround &&
               player.freeze.freezeAvailable &&
               tick >= gFreezeReleaseTick + 180u) {
        // Use freeze only to break a stuck/blocked direction during
        // exploration; it is not a movement speed boost.
        frame.freezePressed = true;
        frame.freezeHeld = true;
        gFreezeReleaseTick = tick + 12u;
    }

    float aimError = 180.0f;
    if (aimMode == AimMode::Enemy) {
        aimError = glm::degrees(std::acos(glm::clamp(
            glm::dot(aimDirection, camera.front), -1.0f, 1.0f)));
    }
    if (rocketFiring) {
        const float rocketAimError = glm::degrees(std::acos(glm::clamp(
            glm::dot(aimDirection, camera.front), -1.0f, 1.0f)));
        frame.primaryHeld = rocketAimError < 15.0f;
    } else if (aimMode == AimMode::Enemy) {
        frame.primaryHeld = aimError < 12.0f;
        frame.secondaryHeld = target.distance < 8.0f && aimError < 18.0f;
        if (meleeMode) {
            frame.primaryHeld = target.distance < 4.8f && aimError < 20.0f;
            frame.secondaryHeld = false;
        }
    }

    // Reload when the equipped weapon is empty. This is the same reload input
    // a human sends; the server still owns ammo acceptance.
    auto it = player.weaponRuntimeState().runtimes.find(player.equippedWeaponId);
    if (it != player.weaponRuntimeState().runtimes.end() && it->second.currentAmmo <= 0 &&
        it->second.reserveAmmo > 0 && !it->second.isReloading)
        frame.reloadPressed = true;

    if (target.valid)
        maybeEquipWeapon(player, target);

    const int jumpHeldTicks = std::max(0, gJumpHoldTotal - gJumpHoldRemaining);
    const bool rocketJumpActive = rocketActive || rocketRequested;
    if (((tick + playerId) % 60u) == 0u || frame.jumpPressed ||
        frame.dashPressed || frame.downDashPressed || frame.freezePressed ||
        rocketJumpActive) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "player.ai.action", "player-ai",
            progressRecovery ? "stuck recovery" : "player-like movement and combat intent",
            tick,
            {{"player_id", playerId},
             {"target_id", target.id},
             {"target_team", target.team},
             {"target_is_teammate", targetIsTeammate},
             {"weapon", player.equippedWeaponId},
             {"aim_mode", aimModeName(aimMode)},
             {"move", {worldMove.x, worldMove.y}},
             {"jump", frame.jumpPressed},
             {"jump_held", frame.jump},
             {"jump_pressed", frame.jumpPressed},
             {"jump_input_mode", jumpInputModeName(movement.jumpInputMode)},
             {"jump_held_ticks", jumpHeldTicks},
             {"jump_charge_ticks", movement.holdJumpChargeTicks},
             {"double_jump", probe.doubleJump},
             {"air_jump_armed", player.jump.airJumpArmed},
             {"dash", frame.dashPressed},
             {"down_dash", frame.downDashPressed},
             {"rocket_jump", rocketJumpActive},
             {"rocket_weapon", rocketJumpActive ? gForcedWeapon : std::string()},
             {"freeze_pressed", frame.freezePressed},
             {"freeze_held", frame.freezeHeld},
             {"airborne", airborne},
             {"air_strafe", airStrafe},
             {"following_route", followingRoute},
             {"objective_following", objectiveFollowing},
             {"can_engage", canEngage},
             {"gap_ahead", probe.gap},
             {"progress_recovery", progressRecovery},
             {"exploring", exploring},
             {"explore_goal", {gExploreGoal.x, gExploreGoal.y, gExploreGoal.z}},
             {"nearby_teammates", nearbyTeammates},
             {"target_distance", target.distance},
             {"position", {player.pos.x, player.pos.y, player.pos.z}},
             {"velocity", {player.vel.x, player.vel.y, player.vel.z}}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    gCachedFrame = frame;
    gCachedFrameTick = tick;
    gCachedFramePlayerId = playerId;
    gCachedFrameSpawnGeneration = MP_CONTEXT.lastKnownSpawnGeneration;
    gHasCachedFrame = true;
    gCachedFrameConsumed = true;
    return frame;
}

} // namespace PlayerAiController
