#include "physics/collision-primitives.h"
#include "gamemode/arena-ball.h"
#include "vehicles/rocketsim-backend.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "debug/structured-log.h"
#include "gamemode/map-config.h"
#include "impact/destructible-world-config.h"
#include "devtools/terminal.h"
#include "physics/physical-entity.h"
#include "game/resident-state-module.h"
#include "network/multiplayer-context.h"

namespace ArenaBall
{
namespace
{
constexpr const char* kBallPersistenceId = "arena-ball";

// Ball test surface state. Declared here so spawnFromMap can arm the one-shot
// probe kick before the helpers below exist.
bool sHasPendingSet = false;
glm::vec3 sPendingPosition(0.0f);
glm::vec3 sPendingVelocity(0.0f);
glm::vec3 sPendingSpin(0.0f);
// One-shot probe kick from MIMITA_ARENA_BALL_KICK="vx,vy,vz". The dev-loop ball
// probe launch mode sets it; without it the field is inert.
bool sProbeKickPending = false;
bool sProbeKickHasPosition = false;
glm::vec3 sProbeKickVelocity(0.0f);
glm::vec3 sProbeKickSpin(0.0f);
glm::vec3 sProbeKickPosition(0.0f);

// The authored ball config is cached at spawn so the fixed tick can return an
// out-of-bounds ball to its spawn without re-reading the map.
MapObjectiveConfig sBallMapConfig;
bool sBallMapConfigValid = false;
struct ArenaBallBounds
{
    float maxAbsX = 60.0f;
    float maxAbsY = 60.0f;
    float killZ = -10.0f;
};
ArenaBallBounds sBallBounds;

bool ballOutOfBounds(const PhysicalEntity& ball)
{
    if (!sBallMapConfigValid)
        return false;
    const glm::vec3 position(ball.transform[3]);
    return std::fabs(position.x) > sBallBounds.maxAbsX ||
           std::fabs(position.y) > sBallBounds.maxAbsY ||
           position.z < sBallBounds.killZ;
}

// Convert the authored ball gravity into the per-entity scale the shared
// object integrator uses. Keeps global object gravity untouched for crates.
float ballGravityScale(float gravityMps2)
{
    const float worldGravity = std::fabs(
        MimitaImpact::DestructibleWorldConfig::instance().objectGravity());
    if (worldGravity <= 0.01f)
        return 1.0f;
    return gravityMps2 / worldGravity;
}

void removeExistingBall()
{
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    std::vector<uint32_t> doomed;
    for (const PhysicalEntity& entity : system.entities())
        if (entity.persistenceId == kBallPersistenceId)
            doomed.push_back(entity.id);
    for (uint32_t id : doomed)
        system.remove(id);
}
} // namespace

ArenaBallSpawn spawnFromMap(const MapObjectiveConfig& config, std::string* error)
{
    if (!config.arena.present || !config.arena.ball.present)
    {
        if (error) *error = "map has no arena ball";
        return 0;
    }
    const ArenaBallConfig& ball = config.arena.ball;
    const float radius = std::max(ball.radius, 0.001f);
    if (radius <= 0.0f || !std::isfinite(radius))
    {
        if (error) *error = "arena ball radius is invalid";
        return 0;
    }

    sBallMapConfig = config;
    sBallMapConfigValid = true;
    float maxAbsX = 60.0f;
    float maxAbsY = 60.0f;
    for (const ArenaGoalConfig& goal : config.arena.goals)
    {
        maxAbsX = std::max(maxAbsX,
                           std::fabs(goal.center.x) + goal.halfExtents.x +
                               8.0f);
        maxAbsY = std::max(maxAbsY,
                           std::fabs(goal.center.y) + goal.halfExtents.y +
                               8.0f);
    }
    sBallBounds.maxAbsX = maxAbsX;
    sBallBounds.maxAbsY = maxAbsY;
    sBallBounds.killZ = std::min(-5.0f, ball.spawn.z - 10.0f);

    removeExistingBall();

    // The ball is an analytic sphere. Do not author a tessellated triangle
    // soup: the world path and the car-ball pair path both use exact
    // sphere-vs-triangle/box tests, and a 512-triangle proxy would reintroduce
    // internal-edge normals and a non-spherical contact surface.
    std::vector<CollisionTriangle> triangles;

    glm::mat4 transform(1.0f);
    transform[3] = glm::vec4(ball.spawn, 1.0f);
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    const uint32_t id = system.add(triangles, transform,
                                   PhysicalEntityMotion::Dynamic, 0);
    PhysicalEntity* entity = system.find(id);
    if (!entity)
    {
        if (error) *error = "failed to create arena ball entity";
        return 0;
    }

    entity->persistenceId = kBallPersistenceId;
    entity->shape = PhysicalEntityShape::Sphere;
    entity->halfExtents = glm::vec3(radius);
    // Presentation scale/texture are separate from the analytic collision
    // radius; the renderer applies modelRenderScale only to the drawn sphere.
    entity->modelRenderScale = glm::vec3(
        std::max(ball.visualRadius, radius) / std::max(radius, 0.001f));
    if (!ball.visualTexture.empty())
        entity->texturePath = ball.visualTexture;
    entity->mass = std::max(ball.massKg, 0.001f);
    const float volume = (4.0f / 3.0f) * glm::pi<float>() * radius * radius * radius;
    entity->density = std::max(entity->mass / volume, 0.001f);
    entity->restitution = ball.restitution;
    entity->friction = ball.friction;
    entity->linearDamping = ball.linearDamping;
    // Rocket League's ball has one decay: drag 0.03/s. Replace the global
    // object damping instead of adding to it.
    entity->linearDampingOverride = ball.linearDamping;
    // RocketSim's ball body sets only linear damping; Bullet's angular damping
    // stays at 0. The old MiMITA path reused the linear drag and separately
    // braked spin, which coupled contact friction into extra linear drag.
    entity->angularDamping = ball.angularDamping;
    entity->angularDampingOverride = ball.angularDamping;
    // RocketSim BALL_MAX_ANG_SPEED = 6 rad/s. The old 66 rad/s value was a
    // MiMITA rolling workaround, not the reference; keep it configurable.
    entity->maxAngularSpeed = std::max(ball.maxAngularSpeed, 0.01f);
    // Creator decision: the arena ball has no linear speed cap in freeplay.
    // A zero override disables the global object cap for this entity.
    entity->maxLinearSpeedOverride =
        ball.maxSpeed > 0.0f ? ball.maxSpeed : 0.0f;
    entity->gravityScale = ballGravityScale(ball.gravityMps2);
    entity->collidesWithActors = true;
    entity->motion = PhysicalEntityMotion::Dynamic;
    entity->serverSimulated = true;
    entity->replicate = true;
    entity->renderModel = false;
    entity->collisionBox = false;
    entity->velocity = glm::vec3(0.0f);
    entity->angularVelocity = glm::vec3(0.0f);
    entity->sleeping = false;
    entity->sleepTicks = 0;
    entity->sleepAnchorValid = false;
    refreshEntityMassProperties(*entity);

    if (const char* probe = std::getenv("MIMITA_ARENA_BALL_KICK"))
    {
        float vx = 0.0f;
        float vy = 0.0f;
        float vz = 0.0f;
        float px = 0.0f;
        float py = 0.0f;
        float pz = 0.0f;
        float wx = 0.0f;
        float wy = 0.0f;
        float wz = 0.0f;
        // Three values = velocity at the current position; six values =
        // position and velocity; nine values add the spin, so a probe can
        // measure a spin-dependent bounce.
        const int parsed = std::sscanf(probe, "%f,%f,%f,%f,%f,%f,%f,%f,%f",
                                       &vx, &vy, &vz, &px, &py, &pz, &wx, &wy,
                                       &wz);
        if (parsed >= 3)
        {
            sProbeKickPending = true;
            sProbeKickVelocity = glm::vec3(vx, vy, vz);
            sProbeKickHasPosition = parsed >= 6;
            sProbeKickPosition = glm::vec3(px, py, pz);
            sProbeKickSpin = parsed >= 9 ? glm::vec3(wx, wy, wz)
                                         : glm::vec3(0.0f);
        }
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "arena.ball.spawned", std::to_string(entity->networkId),
        "server spawned the authored arena ball",
        0,
        nlohmann::json{
            {"network_id", entity->networkId},
            {"entity_id", entity->id},
            {"map", config.mapId},
            {"radius", radius},
            {"visual_radius", ball.visualRadius},
            {"mass", entity->mass},
            {"collision_shape", "analytic_sphere"},
            {"collision_triangles", entity->localTriangles.size()},
            {"position", {ball.spawn.x, ball.spawn.y, ball.spawn.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    return entity->networkId;
}

bool reset(PhysicalEntity& ball, const MapObjectiveConfig& config)
{
    if (!config.arena.present || !config.arena.ball.present)
        return false;
    const ArenaBallConfig& data = config.arena.ball;
    const float radius = std::max(data.radius, 0.001f);
    ball.shape = PhysicalEntityShape::Sphere;
    ball.halfExtents = glm::vec3(radius);
    ball.mass = std::max(data.massKg, 0.001f);
    ball.restitution = data.restitution;
    ball.friction = data.friction;
    ball.linearDamping = data.linearDamping;
    ball.linearDampingOverride = data.linearDamping;
    ball.angularDamping = data.angularDamping;
    ball.angularDampingOverride = data.angularDamping;
    ball.maxAngularSpeed = std::max(data.maxAngularSpeed, 0.01f);
    ball.maxLinearSpeedOverride =
        data.maxSpeed > 0.0f ? data.maxSpeed : 0.0f;
    ball.gravityScale = ballGravityScale(data.gravityMps2);
    ball.transform = glm::mat4(1.0f);
    ball.transform[3] = glm::vec4(data.spawn, 1.0f);
    ball.previousTransform = ball.transform;
    ball.orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    ball.velocity = glm::vec3(0.0f);
    ball.angularVelocity = glm::vec3(0.0f);
    ball.sleeping = false;
    ball.sleepTicks = 0;
    ball.sleepAnchorValid = false;
    ball.supportGraceTicks = 0;
    ball.lastWallContactTick = -1.0f;
    RocketSimBackend::instance().resetBallState(ball);
    ball.lastInteractionTick = 0;
    refreshEntityMassProperties(ball);
    return true;
}
} // namespace ArenaBall

namespace ArenaBall
{
PhysicalEntity* find()
{
    for (PhysicalEntity& entity : PhysicalEntitySystem::instance().entities())
        if (entity.persistenceId == kBallPersistenceId)
            return &entity;
    return nullptr;
}

void setState(PhysicalEntity& ball, const glm::vec3& position,
              const glm::vec3& velocity, const glm::vec3& spin)
{
    // Same discipline as reset(): the ball must never keep a stale contact,
    // sleep anchor, or previous transform from the pose it was moved out of.
    ball.transform = glm::mat4(1.0f);
    ball.transform[3] = glm::vec4(position, 1.0f);
    ball.previousTransform = ball.transform;
    ball.velocity = velocity;
    ball.angularVelocity = spin;
    ball.sleeping = false;
    ball.sleepTicks = 0;
    ball.sleepAnchorValid = false;
    ball.supportGraceTicks = 0;
    ball.lastWallContactTick = -1.0f;
    RocketSimBackend::instance().resetBallState(ball);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "arena.ball.test.set", std::to_string(ball.networkId),
        "arena ball placed by the test surface",
        0,
        nlohmann::json{{"network_id", ball.networkId},
                       {"position", {position.x, position.y, position.z}},
                       {"velocity", {velocity.x, velocity.y, velocity.z}},
                       {"angular_velocity", {spin.x, spin.y, spin.z}},
                       {"speed", glm::length(velocity)}},
        __FILE__, __LINE__, __FUNCTION__);
}

void requestState(const glm::vec3& position, const glm::vec3& velocity,
                  const glm::vec3& spin)
{
    if (PhysicalEntity* ball = find())
    {
        setState(*ball, position, velocity, spin);
        return;
    }
    sHasPendingSet = true;
    sPendingPosition = position;
    sPendingVelocity = velocity;
    sPendingSpin = spin;
}

BallPassPlan planPass(const glm::vec3& ballPosition,
                      const glm::vec3& carPosition,
                      const glm::vec3& carVelocity)
{
    BallPassPlan plan;
    plan.ballPosition = ballPosition;
    plan.carPosition = carPosition;
    plan.carVelocity = carVelocity;
    const glm::vec3 flatCarVelocity(carVelocity.x, carVelocity.y, 0.0f);
    plan.target = carPosition + flatCarVelocity * plan.leadSeconds;
    glm::vec3 delta = plan.target - ballPosition;
    delta.z = 0.0f;
    plan.distance = glm::length(delta);
    if (plan.distance < 0.01f)
        delta = glm::vec3(1.0f, 0.0f, 0.0f);
    plan.direction = glm::normalize(delta);
    const float carSpeed = glm::length(flatCarVelocity);
    plan.speed = glm::clamp(
        8.0f + plan.distance * 1.6f + carSpeed * 0.5f, 10.0f, 45.0f);
    plan.flightSeconds = plan.distance / std::max(plan.speed, 1.0f);
    const float targetHeight = plan.target.z + 0.15f;
    plan.lift = (targetHeight - ballPosition.z +
                 0.5f * 6.5f * plan.flightSeconds * plan.flightSeconds) /
                std::max(plan.flightSeconds, 0.05f);
    plan.velocity =
        plan.direction * plan.speed + glm::vec3(0.0f, 0.0f, plan.lift);
    glm::vec3 spinAxis =
        glm::cross(plan.direction, glm::vec3(0.0f, 0.0f, 1.0f));
    if (glm::dot(spinAxis, spinAxis) < 1e-6f)
        spinAxis = glm::vec3(0.0f, 1.0f, 0.0f);
    plan.spin = glm::normalize(spinAxis) * (3.0f + plan.distance * 0.25f);
    return plan;
}

void tick()
{
    if (sProbeKickPending)
    {
        if (PhysicalEntity* ball = find())
        {
            sProbeKickPending = false;
            const glm::vec3 position =
                sProbeKickHasPosition ? sProbeKickPosition
                                      : glm::vec3(ball->transform[3]);
            setState(*ball, position, sProbeKickVelocity, sProbeKickSpin);
        }
        return;
    }

    PhysicalEntity* ball = find();
    if (!ball)
        return;

    // Rolling truth, once per second: the visual sphere uses the physics
    // orientation, so a ratio away from 1.0 is a physics/friction defect, not a
    // separate visual spin.
    {
        static auto sLastRollLog = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(now - sLastRollLog).count() >= 1.0)
        {
            sLastRollLog = now;
            const float speed = glm::length(ball->velocity);
            const float angularSpeed = glm::length(ball->angularVelocity);
            const float radius = std::max(ball->halfExtents.x, 0.001f);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "arena.ball.roll", std::to_string(ball->networkId),
                "arena ball rolling ratio sample", 0,
                nlohmann::json{
                    {"network_id", ball->networkId},
                    {"angular_speed_rad_s", angularSpeed},
                    {"speed_mps", speed},
                    {"radius_m", radius},
                    {"omega_r_over_v",
                     speed > 0.1f ? angularSpeed * radius / speed : 0.0f},
                    {"visual_spin_rad_s", angularSpeed},
                    {"angular_velocity",
                     {ball->angularVelocity.x, ball->angularVelocity.y,
                      ball->angularVelocity.z}},
                    {"position",
                     {ball->transform[3].x, ball->transform[3].y,
                      ball->transform[3].z}},
                    {"sleeping", ball->sleeping}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (ballOutOfBounds(*ball))
    {
        const glm::vec3 before(ball->transform[3]);
        const glm::vec3 beforeVelocity = ball->velocity;
        reset(*ball, sBallMapConfig);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.reset", std::to_string(ball->networkId),
            "arena ball left the authored bounds and returned to spawn", 0,
            nlohmann::json{
                {"network_id", ball->networkId},
                {"reason", "out_of_bounds"},
                {"position_before",
                 {before.x, before.y, before.z}},
                {"velocity_before",
                 {beforeVelocity.x, beforeVelocity.y, beforeVelocity.z}},
                {"spawn",
                 {sBallMapConfig.arena.ball.spawn.x,
                  sBallMapConfig.arena.ball.spawn.y,
                  sBallMapConfig.arena.ball.spawn.z}},
                {"max_abs_x", sBallBounds.maxAbsX},
                {"max_abs_y", sBallBounds.maxAbsY},
                {"kill_z", sBallBounds.killZ}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    if (!sHasPendingSet)
        return;
    sHasPendingSet = false;
    setState(*ball, sPendingPosition, sPendingVelocity, sPendingSpin);
}

namespace
{
bool parseFloatArg(const std::string& text, float& out)
{
    try
    {
        size_t used = 0;
        out = std::stof(text, &used);
        return used == text.size();
    }
    catch (...)
    {
        return false;
    }
}
} // namespace

void registerArenaBallCommands()
{
    Terminal::instance().registerCommand({
        "ball_set",
        "Place the arena ball with optional velocity and spin (server authority)",
        "ball_set <x> <y> <z> [vx vy vz [wx wy wz]]",
        [](const std::vector<std::string>& args) {
            glm::vec3 position(0.0f);
            glm::vec3 velocity(0.0f);
            glm::vec3 spin(0.0f);
            const bool ok =
                (args.size() == 3 || args.size() == 6 || args.size() == 9) &&
                parseFloatArg(args[0], position.x) &&
                parseFloatArg(args[1], position.y) &&
                parseFloatArg(args[2], position.z) &&
                (args.size() < 6 || (parseFloatArg(args[3], velocity.x) &&
                                     parseFloatArg(args[4], velocity.y) &&
                                     parseFloatArg(args[5], velocity.z))) &&
                (args.size() < 9 || (parseFloatArg(args[6], spin.x) &&
                                     parseFloatArg(args[7], spin.y) &&
                                     parseFloatArg(args[8], spin.z)));
            if (!ok)
            {
                Terminal::instance().addLog(
                    "[BALL] usage: ball_set <x> <y> <z> [vx vy vz]");
                return;
            }
            requestState(position, velocity, spin);
            // In multiplayer the server owns the ball. Forward the same placement
            // so a console/scenario command sets both the local prediction and
            // the authoritative copy instead of leaving them diverged.
            if (auto* mp = ::mimita::game::mpContextPtr();
                mp && mp->active)
            {
                char command[320];
                std::snprintf(
                    command, sizeof(command),
                    "va_ball_set %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f",
                    position.x, position.y, position.z, velocity.x,
                    velocity.y, velocity.z, spin.x, spin.y, spin.z);
                MimitaNet::mpSendServerCommand(*mp, command);
            }
            Terminal::instance().addLog(
                "[BALL] placed x=" + std::to_string(position.x) +
                " y=" + std::to_string(position.y) +
                " z=" + std::to_string(position.z) +
                " speed=" + std::to_string(glm::length(velocity)));
        }
    });

    Terminal::instance().registerCommand({
        "ball_status",
        "Report the arena ball position, velocity and speed",
        "ball_status",
        [](const std::vector<std::string>&) {
            PhysicalEntity* ball = find();
            if (!ball)
            {
                Terminal::instance().addLog("[BALL] no arena ball in this map");
                return;
            }
            const glm::vec3 position(ball->transform[3]);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "arena.ball.status", std::to_string(ball->networkId),
                "arena ball state on request", 0,
                nlohmann::json{{"network_id", ball->networkId},
                               {"position",
                                {position.x, position.y, position.z}},
                               {"velocity",
                                {ball->velocity.x, ball->velocity.y,
                                 ball->velocity.z}},
                               {"speed", glm::length(ball->velocity)},
                               {"angular_speed",
                                glm::length(ball->angularVelocity)},
                               {"sleeping", ball->sleeping}},
                __FILE__, __LINE__, __FUNCTION__);
            Terminal::instance().addLog(
                "[BALL] speed=" + std::to_string(glm::length(ball->velocity)));
        }
    });
}
} // namespace ArenaBall
