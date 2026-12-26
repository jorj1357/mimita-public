// 2026-10-27

#include "world/world.h"
#include "camera.h"
#include "vehicles/vehicle-commands.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "game/resident-state-module.h"
#include "gamemode/map-config.h"
#include "input/gamepad-input.h"
#include "input/input-router.h"
#include "network/multiplayer-context.h"
#include "physics/movement/physics-collision.h"
#include "physics/physical-entity.h"
#include "terminal/terminal-state.h"
#include "vehicles/rocketsim-backend.h"
#include "vehicles/rl-input-probe.h"
#include "vehicles/vehicle-config.h"
#include "vehicles/vehicle-render.h"
#include "vehicles/vehicle-system.h"
#include "vehicles/vehicle-test-driver.h"

namespace {

bool parseFloat(const std::string& text, float& out)
{
    try
    {
        size_t used = 0;
        out = std::stof(text, &used);
        return used == text.size() && std::isfinite(out);
    }
    catch (...)
    {
        return false;
    }
}

bool parseUint(const std::string& text, uint32_t& out)
{
    try
    {
        size_t used = 0;
        unsigned long value = std::stoul(text, &used);
        if (used != text.size())
            return false;
        out = static_cast<uint32_t>(value);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

// Vehicle id argument for commands. "local" resolves the vehicle this process
// is currently driving, so a scenario or a human never has to guess which
// spawn slot the seat landed in.
bool parseVehicleId(const std::string& text, uint32_t& out)
{
    if (text == "local" || text == "self")
    {
        out = VehicleSystem::instance().localVehicleId();
        return out != 0;
    }
    return parseUint(text, out);
}

const char* modeName(VehicleControlMode mode)
{
    return mode == VehicleControlMode::Automatic ? "AUTO" : "MANUAL";
}

const char* gearName(int gear, char* buffer, size_t size)
{
    if (gear < 0)
        return "R";
    if (gear == 0)
        return "N";
    std::snprintf(buffer, size, "%d", gear);
    return buffer;
}

uint32_t nearestVehicleToPlayer()
{
    // One owner: VehicleSystem resolves the nearest car to the local pilot.
    return VehicleSystem::instance().nearestVehicleToLocalPlayer(1.0e30f);
}

void logVehicleState(const VehicleState& state)
{
    const PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state.entityId);
    const glm::vec3 position =
        entity ? glm::vec3(entity->transform[3]) : glm::vec3(0.0f);
    char gearBuffer[8] = {0};
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer),
                  "[VEHICLE] id=%u template=%s entity=%u pos=(%.2f %.2f %.2f) "
                  "engine=%d rpm=%.0f torque=%.0f boost=%.2f mode=%s gear=%s "
                  "throttle=%.2f brake=%.2f steer=%.2f clutch=%.2f "
                  "handbrake=%.2f speed=%.2f driver=%d seat=%d",
                  state.id, state.templateId.c_str(), state.entityId,
                  position.x, position.y, position.z,
                  state.engineOn ? 1 : 0, state.engineRpm,
                  state.engineTorque, state.boost, modeName(state.mode),
                  gearName(state.gear, gearBuffer, sizeof(gearBuffer)),
                  state.throttle, state.brake, state.steer, state.clutch,
                  state.handbrake, state.speed, state.driverActorId,
                  state.driverSeat);
    Terminal::instance().addLog(buffer);

    nlohmann::json fields;
    fields["vehicleId"] = state.id;
    fields["template"] = state.templateId;
    const VehicleSpec* configSpec =
        VehicleConfigRegistry::instance().find(state.templateId);
    fields["templateRevision"] =
        static_cast<uint64_t>(VehicleConfigRegistry::instance().revision());
    fields["nativeOverride"] =
        configSpec ? configSpec->nativePhysicsOverride : false;
    rl_physics::NativeCarConfig appliedNative;
    uint64_t appliedNativeRevision = 0;
    const bool hasAppliedNative =
        RocketSimBackend::instance().appliedNativeCarConfig(
            state.id, appliedNative, appliedNativeRevision);
    fields["nativeConfigAvailable"] = hasAppliedNative;
    fields["nativeAppliedRevision"] = appliedNativeRevision;
    if (hasAppliedNative) {
        const auto vec = [](const rl_physics::Vec3& v) {
            return nlohmann::json::array({v.x, v.y, v.z});
        };
        fields["nativeEffective"] = {
            {"overrideReference", appliedNative.overrideReference},
            {"hitboxSizeM", vec(appliedNative.hitboxSizeM)},
            {"hitboxOffsetM", vec(appliedNative.hitboxOffsetM)},
            {"frontAxleOffsetM", vec(appliedNative.frontWheelsOffsetM)},
            {"rearAxleOffsetM", vec(appliedNative.backWheelsOffsetM)},
            {"frontWheelRadiusM", appliedNative.frontWheelRadiusM},
            {"rearWheelRadiusM", appliedNative.backWheelRadiusM},
            {"frontSuspensionRestM",
             appliedNative.frontSuspensionRestM},
            {"rearSuspensionRestM",
             appliedNative.backSuspensionRestM},
            {"steerAngleCurveDeg",
             nlohmann::json::array(
                 {appliedNative.steerAngleCurveDeg[0],
                  appliedNative.steerAngleCurveDeg[1],
                  appliedNative.steerAngleCurveDeg[2],
                  appliedNative.steerAngleCurveDeg[3],
                  appliedNative.steerAngleCurveDeg[4],
                  appliedNative.steerAngleCurveDeg[5]})},
            {"powerslideSteerCurveDeg",
             nlohmann::json::array(
                 {appliedNative.powerslideSteerCurveDeg[0],
                  appliedNative.powerslideSteerCurveDeg[1]})},
            {"dodgeDeadzone", appliedNative.dodgeDeadzone},
            {"bodyId", appliedNative.body},
            {"spawnZM", appliedNative.spawnZM},
            {"threeWheels", appliedNative.threeWheels}};
    }
    if (configSpec && configSpec->nativeGeometry.authored) {
        const VehicleNativeGeometrySpec& ng = configSpec->nativeGeometry;
        fields["configuredNative"] = {
            {"overrideReference", configSpec->nativePhysicsOverride},
            {"hitboxSizeM",
             {ng.hitboxSizeM.x, ng.hitboxSizeM.y, ng.hitboxSizeM.z}},
            {"hitboxOffsetM",
             {ng.hitboxOffsetM.x, ng.hitboxOffsetM.y, ng.hitboxOffsetM.z}},
            {"frontAxleOffsetM",
             {ng.frontAxleOffsetM.x, ng.frontAxleOffsetM.y,
              ng.frontAxleOffsetM.z}},
            {"rearAxleOffsetM",
             {ng.rearAxleOffsetM.x, ng.rearAxleOffsetM.y,
              ng.rearAxleOffsetM.z}},
            {"frontWheelRadiusM", ng.frontWheelRadiusM},
            {"rearWheelRadiusM", ng.rearWheelRadiusM},
            {"frontSuspensionRestM", ng.frontSuspensionRestM},
            {"rearSuspensionRestM", ng.rearSuspensionRestM},
            {"steerAngleCurveDeg",
             nlohmann::json::array(
                 {ng.steerAngleCurveDeg[0], ng.steerAngleCurveDeg[1],
                  ng.steerAngleCurveDeg[2], ng.steerAngleCurveDeg[3],
                  ng.steerAngleCurveDeg[4], ng.steerAngleCurveDeg[5]})},
            {"powerslideSteerCurveDeg",
             nlohmann::json::array(
                 {ng.powerslideSteerCurveDeg[0],
                  ng.powerslideSteerCurveDeg[1]})},
            {"dodgeDeadzone", ng.dodgeDeadzone},
            {"bodyId", ng.bodyId},
            {"spawnZM", ng.spawnZM},
            {"threeWheels", ng.threeWheels}};
    }
    if (configSpec) {
        fields["visualEffective"] = {
            {"bodyTexture", configSpec->bodyTexture},
            {"renderShell", configSpec->renderShell},
            {"renderOffsetM",
             {configSpec->renderOffset.x, configSpec->renderOffset.y,
              configSpec->renderOffset.z}},
            {"renderRotationEulerDeg",
             {configSpec->renderRotationEuler.x,
              configSpec->renderRotationEuler.y,
              configSpec->renderRotationEuler.z}},
            {"renderScale",
             {configSpec->renderScale.x, configSpec->renderScale.y,
              configSpec->renderScale.z}},
            {"wheelTexture", configSpec->wheelTexture},
            {"wheelSegments", configSpec->wheelSegments}};
    }
    fields["entityId"] = state.entityId;
    fields["x"] = position.x;
    fields["y"] = position.y;
    fields["z"] = position.z;
    fields["engineOn"] = state.engineOn;
    fields["rpm"] = state.engineRpm;
    fields["torque"] = state.engineTorque;
    fields["boost"] = state.boost;
    fields["mode"] = modeName(state.mode);
    fields["gear"] = state.gear;
    fields["throttle"] = state.throttle;
    fields["brake"] = state.brake;
    fields["steer"] = state.steer;
    fields["clutch"] = state.clutch;
    fields["handbrake"] = state.handbrake;
    fields["speed"] = state.speed;
    fields["driverActorId"] = state.driverActorId;
    fields["driverSeat"] = state.driverSeat;
    fields["localDriver"] = state.localDriver;
    nlohmann::json wheelArray = nlohmann::json::array();
    for (size_t i = 0; i < state.wheels.size(); ++i)
    {
        const VehicleWheelState& wheel = state.wheels[i];
        const VehicleWheelSpec* wheelSpec =
            configSpec && i < configSpec->wheels.size()
                ? &configSpec->wheels[i] : nullptr;
        static const char* kWheelNames[4] = {"FL", "FR", "RL", "RR"};
        wheelArray.push_back({
            {"index", i},
            {"name", i < 4 ? kWheelNames[i] : "?"},
            {"physicalHub",
             wheelSpec ? nlohmann::json::array(
                             {wheelSpec->hub.x, wheelSpec->hub.y,
                              wheelSpec->hub.z})
                        : nlohmann::json(nullptr)},
            {"visualHub",
             wheelSpec
                 ? nlohmann::json::array(
                       {wheelSpec->hasVisualTransform
                            ? wheelSpec->visualHub.x : wheelSpec->hub.x,
                        wheelSpec->hasVisualTransform
                            ? wheelSpec->visualHub.y : wheelSpec->hub.y,
                        wheelSpec->hasVisualTransform
                            ? wheelSpec->visualHub.z : wheelSpec->hub.z})
                 : nlohmann::json(nullptr)},
            {"radius", wheelSpec ? wheelSpec->radius : 0.0f},
            {"visualRadius",
             wheelSpec && wheelSpec->hasVisualTransform &&
                     wheelSpec->visualRadius > 0.0f
                 ? wheelSpec->visualRadius
                 : (wheelSpec ? wheelSpec->radius : 0.0f)},
            {"visualWidth",
             wheelSpec && wheelSpec->hasVisualTransform &&
                     wheelSpec->visualWidth > 0.0f
                 ? wheelSpec->visualWidth
                 : (wheelSpec ? wheelSpec->width : 0.0f)},
            {"textureRequested",
             wheelSpec
                 ? (wheelSpec->hasTexture
                        ? wheelSpec->texture
                        : (configSpec ? configSpec->wheelTexture
                                      : std::string{}))
                 : std::string{}},
            {"nativeGeometryResolved", wheel.nativeGeometryResolved},
            {"rayOrigin",
             {wheel.rayOrigin.x, wheel.rayOrigin.y, wheel.rayOrigin.z}},
            {"rayDirection",
             {wheel.rayDirection.x, wheel.rayDirection.y,
              wheel.rayDirection.z}},
            {"worldCenter",
             {wheel.worldCenter.x, wheel.worldCenter.y,
              wheel.worldCenter.z}},
            {"contactPoint",
             {wheel.contactPoint.x, wheel.contactPoint.y,
              wheel.contactPoint.z}},
            {"contactNormal",
             {wheel.contactNormal.x, wheel.contactNormal.y,
              wheel.contactNormal.z}},
            {"grounded", wheel.grounded},
            {"rayHit", wheel.rayHit},
            {"rayDistance", wheel.rayDistance},
            {"rayMaxDistance", wheel.rayMaxDistance},
            {"suspensionLength", wheel.suspensionLength},
            {"compression", wheel.compression},
            {"load", wheel.load},
            {"slipRatio", wheel.slipRatio},
            {"slipAngle", wheel.slipAngle},
            {"spinVelocity", wheel.spinVelocity},
            {"steerAngle", wheel.steerAngle}});
    }
    fields["wheels"] = wheelArray;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.state", std::to_string(state.id),
        "vehicle state snapshot", 0, fields, __FILE__, __LINE__, __func__);
}

} // namespace

void registerVehicleCommands()
{
    Terminal::instance().registerCommand({
        "vehicle_reload",
        "Reload config/vehicles/*.json templates",
        "vehicle_reload",
        [](const std::vector<std::string>&) {
            VehicleSystem::instance().loadConfig("config/vehicles");
            const auto ids = VehicleConfigRegistry::instance().ids();
            std::string message = "[VEHICLE] templates:";
            for (const std::string& id : ids)
                message += " " + id;
            if (ids.empty())
                message += " (none)";
            Terminal::instance().addLog(message);

            nlohmann::json fields;
            fields["ids"] = ids;
            fields["revision"] = VehicleConfigRegistry::instance().revision();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.config.loaded", "vehicle-config",
                "vehicle templates reloaded", 0, fields,
                __FILE__, __LINE__, __func__);
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_spawn",
        "Spawn a vehicle template ahead of the player",
        "vehicle_spawn <template> [x y z yaw]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_spawn <template> [x y z yaw]");
                return;
            }

            const VehicleSpec* spec =
                VehicleConfigRegistry::instance().find(args[0]);
            if (!spec)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] unknown template; run vehicle_reload");
                return;
            }

            glm::vec3 position(0.0f);
            float yaw = 0.0f;
            bool spawnGroundHit = false;
            float spawnGroundZ = 0.0f;
            if (args.size() >= 5)
            {
                if (!parseFloat(args[1], position.x) ||
                    !parseFloat(args[2], position.y) ||
                    !parseFloat(args[3], position.z) ||
                    !parseFloat(args[4], yaw))
                {
                    Terminal::instance().addLog(
                        "[VEHICLE] position/yaw must be finite numbers");
                    return;
                }
            }
            else
            {
                glm::vec3 forward = THE_CAMERA.front;
                if (glm::dot(forward, forward) < 1e-6f)
                    forward = glm::vec3(1.0f, 0.0f, 0.0f);
                forward = glm::normalize(forward);
                position = THE_PLAYER.pos + forward * 3.5f +
                           glm::vec3(0.0f, 0.0f, 0.6f);

                // Place the chassis on the first ground below the chosen spot.
                // Fall back to the ground under the player when the forward
                // spot is over a void or platform edge.
                World& world = THE_WORLD;
                float hitDistance = 0.0f;
                glm::vec3 hitNormal(0.0f, 0.0f, 1.0f);
                glm::vec3 target = THE_PLAYER.pos;
                glm::vec3 rayOrigin = target + glm::vec3(0.0f, 0.0f, 6.0f);
                bool groundHit = vehicleRaycastWorld(
                    world, rayOrigin, glm::vec3(0.0f, 0.0f, -1.0f), 40.0f,
                    hitDistance, hitNormal);
                if (!groundHit)
                {
                    target = THE_PLAYER.pos;
                    rayOrigin = target + glm::vec3(0.0f, 0.0f, 6.0f);
                    groundHit = vehicleRaycastWorld(
                        world, rayOrigin, glm::vec3(0.0f, 0.0f, -1.0f), 40.0f,
                        hitDistance, hitNormal);
                }
                if (groundHit)
                {
                    const float groundZ = rayOrigin.z - hitDistance;
                    spawnGroundHit = true;
                    spawnGroundZ = groundZ;
                    position.x = target.x;
                    position.y = target.y;
                    // Ride height is data-driven so editing wheel radius,
                    // hub, or rest length in config/vehicles/*.json keeps the
                    // terminal spawn on the ground.
                    float rideHeight = 0.0f;
                    for (const VehicleWheelSpec& wheel : spec->wheels)
                        rideHeight = std::max(
                            rideHeight,
                            -wheel.hub.z + wheel.restLength + wheel.radius);
                    rideHeight = std::max(0.2f, rideHeight - 0.05f);
                    position.z = groundZ + rideHeight;
                }
                yaw = std::atan2(forward.y, forward.x);
            }

            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), position) *
                glm::mat4_cast(
                    glm::angleAxis(yaw, glm::vec3(0.0f, 0.0f, 1.0f)));
            const uint32_t id =
                VehicleSystem::instance().spawn(args[0], transform);
            if (id == 0)
            {
                Terminal::instance().addLog("[VEHICLE] spawn failed");
                return;
            }

            char buffer[192];
            std::snprintf(buffer, sizeof(buffer),
                          "[VEHICLE] spawned id=%u template=%s at "
                          "(%.2f %.2f %.2f) yaw=%.2f",
                          id, args[0].c_str(), position.x, position.y,
                          position.z, yaw);
            Terminal::instance().addLog(buffer);

            nlohmann::json fields;
            fields["vehicleId"] = id;
            fields["template"] = args[0];
            fields["x"] = position.x;
            fields["y"] = position.y;
            fields["z"] = position.z;
            fields["groundHit"] = spawnGroundHit;
            fields["groundZ"] = spawnGroundZ;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.spawned", std::to_string(id),
                "vehicle template spawned by terminal", 0, fields,
                __FILE__, __LINE__, __func__);
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_list",
        "List spawned vehicles and drivetrain state",
        "vehicle_list",
        [](const std::vector<std::string>&) {
            const auto& vehicles = VehicleSystem::instance().vehicles();
            Terminal::instance().addLog("[VEHICLE] count=" +
                                        std::to_string(vehicles.size()));
            for (const VehicleState& state : vehicles)
                logVehicleState(state);
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_despawn",
        "Remove a vehicle by id",
        "vehicle_despawn <id>",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            if (args.empty() || !parseUint(args[0], id))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_despawn <id>");
                return;
            }
            const bool removed = VehicleSystem::instance().despawn(id);
            Terminal::instance().addLog(
                removed ? "[VEHICLE] despawned id=" + std::to_string(id)
                        : "[VEHICLE] id not found");
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_enter",
        "Enter the nearest vehicle seat and take local control",
        "vehicle_enter [vehicleId] [seat]",
        [](const std::vector<std::string>& args) {
            VehicleSystem& vehicles = VehicleSystem::instance();
            uint32_t id = 0;
            int seat = 0;

            if (!args.empty())
            {
                uint32_t parsed = 0;
                if (parseUint(args[0], parsed) && vehicles.find(parsed))
                {
                    id = parsed;
                    if (args.size() >= 2)
                    {
                        uint32_t seatValue = 0;
                        if (parseUint(args[1], seatValue))
                            seat = static_cast<int>(seatValue);
                    }
                }
                else
                {
                    uint32_t seatValue = 0;
                    if (parseUint(args[0], seatValue))
                        seat = static_cast<int>(seatValue);
                    id = nearestVehicleToPlayer();
                }
            }
            else
            {
                id = nearestVehicleToPlayer();
            }

            if (id == 0)
            {
                Terminal::instance().addLog("[VEHICLE] no vehicle found");
                return;
            }
            const VehicleState* state = vehicles.find(id);
            if (MP_CONTEXT.active && state && state->serverMirror)
            {
                vehicles.requestSeat(id, seat, false);
                Terminal::instance().addLog(
                    "[VEHICLE] requested server seat id=" + std::to_string(id) +
                    " seat=" + std::to_string(seat));
                return;
            }
            if (!vehicles.enterLocalDriver(id, seat))
            {
                Terminal::instance().addLog("[VEHICLE] enter failed");
                return;
            }
            Terminal::instance().addLog(
                "[VEHICLE] entered id=" + std::to_string(id) +
                " seat=" + std::to_string(seat));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_exit",
        "Leave the current vehicle",
        "vehicle_exit",
        [](const std::vector<std::string>&) {
            if (!VehicleSystem::instance().hasLocalDriver())
            {
                Terminal::instance().addLog("[VEHICLE] not in a vehicle");
                return;
            }
            const uint32_t localId =
                VehicleSystem::instance().localVehicleId();
            const VehicleState* state =
                VehicleSystem::instance().find(localId);
            if (MP_CONTEXT.active && state && state->serverMirror)
            {
                VehicleSystem::instance().requestSeat(localId, -1, true);
                Terminal::instance().addLog("[VEHICLE] requested server exit");
                return;
            }
            VehicleSystem::instance().exitLocalDriver();
            Terminal::instance().addLog("[VEHICLE] exited");
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_input",
        "Inject non-local vehicle input for validation (0..1 / -1..1)",
        "vehicle_input <id|local> <throttle> <brake> <steer> <clutch> "
        "<handbrake> [pitch] [yaw] [roll] [jump] [boost]",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            float throttle = 0.0f;
            float brake = 0.0f;
            float steer = 0.0f;
            float clutch = 1.0f;
            float handbrake = 0.0f;
            float pitch = 0.0f;
            float yaw = 0.0f;
            float roll = 0.0f;
            float jump = 0.0f;
            float boost = 0.0f;
            const bool ok =
                args.size() >= 6 && parseVehicleId(args[0], id) &&
                parseFloat(args[1], throttle) &&
                parseFloat(args[2], brake) &&
                parseFloat(args[3], steer) &&
                parseFloat(args[4], clutch) &&
                parseFloat(args[5], handbrake) &&
                (args.size() < 7 || parseFloat(args[6], pitch)) &&
                (args.size() < 8 || parseFloat(args[7], yaw)) &&
                (args.size() < 9 || parseFloat(args[8], roll)) &&
                (args.size() < 10 || parseFloat(args[9], jump)) &&
                (args.size() < 11 || parseFloat(args[10], boost));
            if (!ok)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_input <id|local> <throttle> <brake> "
                    "<steer> <clutch> <handbrake> [pitch] [yaw] [roll] "
                    "[jump] [boost]");
                return;
            }
            VehicleInput input;
            // Signed throttle: negative travels through the brake channel so
            // physics still gets drive = throttle - brake and the drivetrain
            // clamp (0..1) cannot eat a reverse command.
            const float signedThrottle = std::clamp(throttle, -1.0f, 1.0f);
            input.throttle = std::max(0.0f, signedThrottle);
            input.brake = std::max(std::clamp(brake, 0.0f, 1.0f),
                                   std::max(0.0f, -signedThrottle));
            input.steer = std::clamp(steer, -1.0f, 1.0f);
            input.clutch = std::clamp(clutch, 0.0f, 1.0f);
            input.handbrake = std::clamp(handbrake, 0.0f, 1.0f);
            input.powerslide = handbrake > 0.5f;
            input.pitch = std::clamp(pitch, -1.0f, 1.0f);
            input.yaw = std::clamp(yaw, -1.0f, 1.0f);
            input.roll = std::clamp(roll, -1.0f, 1.0f);
            input.jumpHeld = jump > 0.5f;
            input.boost = std::clamp(boost, 0.0f, 1.0f);
            if (!VehicleSystem::instance().find(id))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] input rejected: id not found");
                return;
            }
            VehicleSystem::instance().setInput(id, input);
            Terminal::instance().addLog("[VEHICLE] input queued for id=" +
                                        std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_ballcam",
        "Set or toggle the local driver ball cam (presentation only)",
        "vehicle_ballcam <id|local> [on|off]",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            if (args.empty() || !parseVehicleId(args[0], id))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_ballcam <id|local> [on|off]");
                return;
            }
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] id not found");
                return;
            }
            if (args.size() >= 2 && (args[1] == "on" || args[1] == "off"))
                state->ballCam = args[1] == "on";
            else
                state->ballCam = !state->ballCam;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.ballcam", std::to_string(id),
                "ball cam set by command", 0,
                {{"vehicle_id", id},
                 {"on", state->ballCam},
                 {"source", "command"}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                std::string("[VEHICLE] ball cam ") +
                (state->ballCam ? "on" : "off") +
                " for id=" + std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_air_dribble",
        "Apply the deterministic wall air-dribble reset (same as D-pad down)",
        "vehicle_air_dribble",
        [](const std::vector<std::string>&) {
            const uint32_t tick = static_cast<uint32_t>(
                PhysicalEntitySystem::instance().simulationTick());
            const bool sent =
                VehicleSystem::instance().requestArenaAirDribble(tick);
            Terminal::instance().addLog(
                sent ? "[VEHICLE] air-dribble setup requested"
                     : "[VEHICLE] air-dribble setup needs an active session");
        }});

    Terminal::instance().registerCommand({
        "vehicle_seat_enter",
        "Attempt manual seat entry through the active profile policy",
        "vehicle_seat_enter",
        [](const std::vector<std::string>&) {
            const uint32_t tick = static_cast<uint32_t>(
                PhysicalEntitySystem::instance().simulationTick());
            const bool allowed =
                VehicleSystem::instance().attemptManualSeatEntry(tick);
            Terminal::instance().addLog(
                allowed ? "[VEHICLE] manual seat entry allowed"
                        : "[VEHICLE] manual seat entry blocked by profile policy");
        }});

    Terminal::instance().registerCommand({
        "vehicle_press",
        "Queue a one-shot vehicle control edge (engine/mode/shiftup/shiftdown)",
        "vehicle_press <id> <engine|mode|shiftup|shiftdown>",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            if (args.size() < 2 || !parseUint(args[0], id))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_press <id> "
                    "<engine|mode|shiftup|shiftdown>");
                return;
            }
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] id not found");
                return;
            }
            VehicleInput input = state->pendingInput;
            if (args[1] == "engine")
                input.engineToggle = true;
            else if (args[1] == "mode")
                input.modeToggle = true;
            else if (args[1] == "shiftup")
                input.shiftUp = true;
            else if (args[1] == "shiftdown")
                input.shiftDown = true;
            else
            {
                Terminal::instance().addLog(
                    "[VEHICLE] unknown control; use "
                    "engine|mode|shiftup|shiftdown");
                return;
            }
            VehicleSystem::instance().setInput(id, input);
            Terminal::instance().addLog("[VEHICLE] pressed " + args[1] +
                                        " for id=" + std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_tune",
        "Tune one vehicle live (mass, spring, damper, grip, torque, drag)",
        "vehicle_tune <id> <mass|spring|damper|grip|torque|drag> <value>",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            float value = 0.0f;
            if (args.size() < 3 || !parseUint(args[0], id) ||
                !parseFloat(args[2], value))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_tune <id> "
                    "<mass|spring|damper|grip|torque|drag> <value>");
                return;
            }
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] id not found");
                return;
            }
            const std::string& field = args[1];
            if (field == "mass")
            {
                PhysicalEntity* entity =
                    PhysicalEntitySystem::instance().find(state->entityId);
                if (!entity)
                {
                    Terminal::instance().addLog("[VEHICLE] entity missing");
                    return;
                }
                entity->mass = std::max(value, 1.0f);
                refreshEntityMassProperties(*entity);
            }
            else if (field == "spring")
                state->springScale = std::max(value, 0.01f);
            else if (field == "damper")
                state->damperScale = std::max(value, 0.01f);
            else if (field == "grip")
                state->gripScale = std::max(value, 0.01f);
            else if (field == "torque")
                state->torqueScale = std::max(value, 0.0f);
            else if (field == "drag")
                state->dragScale = std::max(value, 0.0f);
            else
            {
                Terminal::instance().addLog(
                    "[VEHICLE] unknown field; use "
                    "mass|spring|damper|grip|torque|drag");
                return;
            }

            nlohmann::json fields;
            fields["vehicleId"] = id;
            fields["field"] = field;
            fields["value"] = value;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.tuned", std::to_string(id),
                "live vehicle tuning applied", 0, fields, __FILE__, __LINE__,
                __func__);
            Terminal::instance().addLog("[VEHICLE] tuned " + field +
                                        " for id=" + std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_teleport",
        "Teleport a vehicle to a world position",
        "vehicle_teleport <id|local> <x> <y> <z> [yaw] [roll] [pitch] (degrees)",
        [](const std::vector<std::string>& args) {
            uint32_t id = 0;
            glm::vec3 position(0.0f);
            float yaw = 0.0f;
            float roll = 0.0f;
            float pitch = 0.0f;
            if (args.size() < 4 || !parseVehicleId(args[0], id) ||
                !parseFloat(args[1], position.x) ||
                !parseFloat(args[2], position.y) ||
                !parseFloat(args[3], position.z))
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_teleport <id|local> <x> <y> <z> "
                    "[yaw] [roll] [pitch]");
                return;
            }
            if (args.size() >= 5)
                parseFloat(args[4], yaw);
            if (args.size() >= 6)
                parseFloat(args[5], roll);
            if (args.size() >= 7)
                parseFloat(args[6], pitch);
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] id not found");
                return;
            }
            // Optional attitude lets a scenario drop the car at an angle and
            // prove it still settles flat instead of resting on a corner.
            const glm::quat attitude =
                glm::angleAxis(glm::radians(yaw), glm::vec3(0.0f, 0.0f, 1.0f)) *
                glm::angleAxis(glm::radians(roll), glm::vec3(1.0f, 0.0f, 0.0f)) *
                glm::angleAxis(glm::radians(pitch), glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), position) *
                glm::mat4_cast(attitude);
            PhysicalEntitySystem::instance().moveKinematic(
                state->entityId, transform, 0.0f);
            Terminal::instance().addLog("[VEHICLE] teleported id=" +
                                        std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "va_car_reset",
        "Reset the car you are in to a normal arena spawn",
        "va_car_reset [blue|orange]",
        [](const std::vector<std::string>& args) {
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] not in a car");
                return;
            }
            std::string team;
            if (!args.empty() &&
                (args[0] == "blue" || args[0] == "orange"))
                team = args[0];
            else if (const PhysicalEntity* entity =
                         PhysicalEntitySystem::instance().find(state->entityId))
                team = entity->transform[3].x > 0.0f ? "orange" : "blue";
            else
                team = "blue";

            glm::vec3 position(-40.0f, 0.0f, 0.3f);
            float yaw = 0.0f;
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            for (const ArenaKickoffConfig& kickoff : map.arena.kickoffs)
                if (kickoff.enabled && kickoff.team == team)
                {
                    position = kickoff.position;
                    yaw = kickoff.yaw;
                    break;
                }
            // Authored kickoffs sit on the floor; reset the chassis centre at
            // the same clearance as va_spawn so the wheels are never born
            // inside the floor slab.
            position.z = std::max(position.z, 0.35f);

            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                               "va_car_reset " + team);
            VehicleSystem::instance().resetToPose(id, position, yaw);
            Terminal::instance().addLog("[VEHICLE] car reset to " + team +
                                        " spawn");
        }
    });

    Terminal::instance().registerCommand({
        "va_infboost",
        "Keep the seated car's boost meter at maximum (1/0)",
        "va_infboost [1|0]",
        [](const std::vector<std::string>& args) {
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] not in a car");
                return;
            }
            bool enabled = !state->infiniteBoost;
            if (!args.empty())
                enabled = args[0] == "1" || args[0] == "on" ||
                          args[0] == "true";
            state->infiniteBoost = enabled;
            if (enabled)
            {
                if (auto profile = VehicleSystem::instance().profileFor(*state))
                    state->boostCharge = profile->boost.max;
            }
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                    enabled ? "va_infboost 1" : "va_infboost 0");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.infboost", std::to_string(id),
                "infinite boost toggled", 0,
                {{"vehicle_id", id},
                 {"enabled", enabled},
                 {"boost", state->boostCharge}});
            Terminal::instance().addLog(
                enabled ? "[VEHICLE] infinite boost on"
                        : "[VEHICLE] infinite boost off");
        }
    });

    Terminal::instance().registerCommand({
        "va_boost_hold",
        "Hold full throttle + boost indefinitely (optional steer) for smoothness tests",
        "va_boost_hold <on|off> [steer]",
        [](const std::vector<std::string>& args) {
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            VehicleState* state = VehicleSystem::instance().find(id);
            if (!state)
            {
                Terminal::instance().addLog("[VEHICLE] not in a car");
                return;
            }
            const bool enabled = args.empty() || args[0] != "0" &&
                                 args[0] != "off" && args[0] != "false";
            if (!enabled)
            {
                state->inputOverride = false;
                state->inputOverrideTicks = 0;
                state->pendingInput = VehicleInput{};
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.boost_hold", std::to_string(id),
                    "full throttle + boost hold released", 0,
                    {{"vehicle_id", id}, {"enabled", false}});
                Terminal::instance().addLog("[VEHICLE] boost hold off");
                return;
            }
            float steer = 0.0f;
            if (args.size() >= 2)
                parseFloat(args[1], steer);
            VehicleInput input;
            input.throttle = 1.0f;
            input.clutch = 0.0f;
            input.steer = std::clamp(steer, -1.0f, 1.0f);
            input.boost = 1.0f;
            state->infiniteBoost = true;
            if (auto profile = VehicleSystem::instance().profileFor(*state))
                state->boostCharge = profile->boost.max;
            state->pendingInput = input;
            state->inputOverride = true;
            // The shared tick decrements only while this is positive; the max
            // value keeps the hold active until va_boost_hold off.
            state->inputOverrideTicks = std::numeric_limits<uint32_t>::max();
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                               "va_infboost 1");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.boost_hold", std::to_string(id),
                "full throttle + boost held indefinitely", 0,
                {{"vehicle_id", id},
                 {"enabled", true},
                 {"steer", input.steer},
                 {"boost", state->boostCharge}});
            Terminal::instance().addLog(
                "[VEHICLE] boost hold on, steer=" +
                std::to_string(input.steer));
        }
    });

    Terminal::instance().registerCommand({
        "va_car_spawn",
        "Spawn a driverless arena car at the nearest free kickoff (freeplay)",
        "va_car_spawn",
        [](const std::vector<std::string>&) {
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
            {
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                               "va_car_spawn");
                Terminal::instance().addLog("[VEHICLE] car spawn requested");
                return;
            }
            // Single-player fallback: spawn the arena car locally at the
            // nearest kickoff with no driver.
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            const VehicleSpec* spec =
                VehicleConfigRegistry::instance().find("octane_rl");
            if (!spec)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] car template octane_rl is missing");
                return;
            }
            glm::vec3 position(0.0f);
            float yaw = 0.0f;
            float bestDistance = 1.0e30f;
            for (const ArenaKickoffConfig& kickoff : map.arena.kickoffs)
            {
                if (!kickoff.enabled)
                    continue;
                const float distance =
                    glm::distance(kickoff.position, glm::vec3(THE_PLAYER.pos));
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    position = kickoff.position;
                    yaw = kickoff.yaw;
                }
            }
            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), position) *
                glm::mat4_cast(glm::angleAxis(yaw, glm::vec3(0.0f, 0.0f, 1.0f)));
            const uint32_t id =
                VehicleSystem::instance().spawn("octane_rl", transform, 0);
            Terminal::instance().addLog(
                id ? "[VEHICLE] car spawned" : "[VEHICLE] car spawn failed");
        }
    });

    Terminal::instance().registerCommand({
        "va_ball_pass",
        "Throw the arena ball at the seated car (harder when far, with spin)",
        "va_ball_pass",
        [](const std::vector<std::string>&) {
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            if (id == 0)
            {
                Terminal::instance().addLog("[VEHICLE] not in a car");
                return;
            }
            const bool sent = VehicleSystem::instance().requestArenaBallPass(
                id, "terminal", 0);
            Terminal::instance().addLog(sent
                ? "[VEHICLE] ball pass requested"
                : "[VEHICLE] ball pass requires a server");
        }
    });

    Terminal::instance().registerCommand({
        "va_ball_reset",
        "Reset the arena ball to its authored spawn (zero velocity and spin)",
        "va_ball_reset",
        [](const std::vector<std::string>&) {
            if (!::mimita::game::mpContextPtr() ||
                !::mimita::game::mpContextPtr()->active)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] ball reset requires a server");
                return;
            }
            MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                           "va_ball_reset");
            Terminal::instance().addLog("[VEHICLE] ball reset requested");
        }
    });

    Terminal::instance().registerCommand({
        "va_wall_run",
        "Scripted infinite-boost wall/ceiling run (~10 deg turn every 5-15 s)",
        "va_wall_run <on|off> [seed]",
        [](const std::vector<std::string>& args) {
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            if (!VehicleSystem::instance().find(id))
            {
                Terminal::instance().addLog("[VEHICLE] not in a car");
                return;
            }
            const bool enabled = args.empty() || args[0] != "0" &&
                                 args[0] != "off" && args[0] != "false";
            static uint32_t sSeed = 1;
            uint32_t seed = sSeed++;
            if (args.size() >= 2)
                parseUint(args[1], seed);
            setVehicleWallRun(id, enabled, seed);
            if (enabled && ::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                               "va_infboost 1");
            Terminal::instance().addLog(
                enabled ? "[VEHICLE] wall run on, seed=" +
                              std::to_string(seed)
                        : "[VEHICLE] wall run off");
        }
    });

    Terminal::instance().registerCommand({
        "va_wall_drive",
        "Server-authoritative scripted wall/ceiling drive (test only)",
        "va_wall_drive [off] [seed]",
        [](const std::vector<std::string>& args) {
            if (!::mimita::game::mpContextPtr() ||
                !::mimita::game::mpContextPtr()->active)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] wall drive requires a server");
                return;
            }
            const bool enabled = args.empty() || (args[0] != "off" &&
                                                  args[0] != "0" &&
                                                  args[0] != "false");
            std::string command = enabled ? "va_wall_drive" : "va_wall_drive off";
            if (enabled && args.size() >= 1)
                command += " " + args[0];
            MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                           command);
            Terminal::instance().addLog(enabled
                                            ? "[VEHICLE] server wall drive on"
                                            : "[VEHICLE] server wall drive off");
        }
    });

    Terminal::instance().registerCommand({
        "va_spawn",
        "Spawn and seat a car at the nearest kickoff (or reset the current car)",
        "va_spawn [template]",
        [](const std::vector<std::string>& args) {
            const std::string templateId =
                args.empty() ? "octane_rl" : args[0];
            const VehicleSpec* spec =
                VehicleConfigRegistry::instance().find(templateId);
            if (!spec)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] unknown template; run vehicle_reload");
                return;
            }
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            const glm::vec3 playerPos = THE_PLAYER.pos;
            const ArenaKickoffConfig* best = nullptr;
            float bestDistance = std::numeric_limits<float>::max();
            for (const ArenaKickoffConfig& kickoff : map.arena.kickoffs)
            {
                if (!kickoff.enabled)
                    continue;
                const float distance = glm::length(kickoff.position - playerPos);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    best = &kickoff;
                }
            }
            glm::vec3 position =
                best ? best->position : glm::vec3(-40.0f, 0.0f, 0.35f);
            const float yaw = best ? best->yaw : 0.0f;
            position.z = std::max(position.z, 0.35f);

            // Keep the authoritative server in sync: it resets the seated car
            // or moves a stranded player back to a kickoff.
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                               "va_spawn");

            if (VehicleSystem::instance().hasLocalDriver())
            {
                if (VehicleSystem::instance().resetToPose(
                        VehicleSystem::instance().localVehicleId(), position,
                        yaw))
                {
                    Terminal::instance().addLog(
                        "[VEHICLE] current car reset to the nearest kickoff");
                    return;
                }
            }

            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), position) *
                glm::mat4_cast(glm::angleAxis(
                    glm::radians(yaw), glm::vec3(0.0f, 0.0f, 1.0f)));
            const uint32_t id =
                VehicleSystem::instance().spawn(templateId, transform, 0);
            if (id == 0)
            {
                Terminal::instance().addLog("[VEHICLE] spawn failed");
                return;
            }
            const uint32_t actorId =
                (::mimita::game::mpContextPtr() &&
                 ::mimita::game::mpContextPtr()->active)
                    ? ::mimita::game::mpContextPtr()->localPlayerId
                    : 1u;
            VehicleSystem::instance().enterLocalDriver(id, 0, actorId);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.spawn.command", std::to_string(id),
                "spawned and seated a car at the nearest kickoff", 0,
                {{"vehicle_id", id},
                 {"template", templateId},
                 {"position", {position.x, position.y, position.z}},
                 {"yaw", yaw},
                 {"actor_id", actorId}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                "[VEHICLE] spawned and seated id=" + std::to_string(id));
        }
    });

    Terminal::instance().registerCommand({
        "va_unstick",
        "Reset the car, or teleport the player to the nearest kickoff if stranded",
        "va_unstick",
        [](const std::vector<std::string>&) {
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            const glm::vec3 playerPos = THE_PLAYER.pos;
            const ArenaKickoffConfig* best = nullptr;
            float bestDistance = std::numeric_limits<float>::max();
            for (const ArenaKickoffConfig& kickoff : map.arena.kickoffs)
            {
                if (!kickoff.enabled)
                    continue;
                const float distance = glm::length(kickoff.position - playerPos);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    best = &kickoff;
                }
            }
            glm::vec3 position =
                best ? best->position : glm::vec3(-40.0f, 0.0f, 0.35f);
            const float yaw = best ? best->yaw : 0.0f;
            position.z = std::max(position.z, 0.35f);
            if (VehicleSystem::instance().hasLocalDriver())
            {
                VehicleSystem::instance().resetToPose(
                    VehicleSystem::instance().localVehicleId(), position, yaw);
            }
            else
            {
                THE_PLAYER.pos = position + glm::vec3(0.0f, 0.0f, 1.0f);
                THE_PLAYER.vel = glm::vec3(0.0f);
            }
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
                MimitaNet::mpSendServerCommand(
                    *::mimita::game::mpContextPtr(), "va_unstick");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "player.unstick", "local",
                "player or car moved to the nearest kickoff", 0,
                {{"position", {position.x, position.y, position.z}},
                 {"yaw", yaw},
                 {"had_vehicle", VehicleSystem::instance().hasLocalDriver()}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog("[VEHICLE] unstuck to the nearest kickoff");
        }
    });

    // One-shot deterministic test starts. Spawning and entering in separate
    // commands raced the journal, so the car sometimes never received input.
    const auto startSeatedTest = [](const char* kind, const glm::vec3& position,
                                    float yawDegrees) {
        const glm::mat4 transform =
            glm::translate(glm::mat4(1.0f), position) *
            glm::mat4_cast(glm::angleAxis(
                glm::radians(yawDegrees), glm::vec3(0.0f, 0.0f, 1.0f)));
        const uint32_t id =
            VehicleSystem::instance().spawn("octane_rl", transform, 0);
        if (id == 0)
        {
            Terminal::instance().addLog("[VEHICLE] test spawn failed");
            return;
        }
        const uint32_t actorId =
            (::mimita::game::mpContextPtr() &&
             ::mimita::game::mpContextPtr()->active)
                ? ::mimita::game::mpContextPtr()->localPlayerId
                : 1u;
        VehicleSystem::instance().enterLocalDriver(id, 0, actorId);
        VehicleState* state = VehicleSystem::instance().find(id);
        if (state)
        {
            state->infiniteBoost = true;
            if (auto profile = VehicleSystem::instance().profileFor(*state))
                state->boostCharge = profile->boost.max;
            VehicleInput input;
            input.throttle = 1.0f;
            input.clutch = 0.0f;
            input.boost = 1.0f;
            state->pendingInput = input;
            state->inputOverride = true;
            state->inputOverrideTicks =
                std::numeric_limits<uint32_t>::max();
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.testrun", std::to_string(id), "seated test run started", 0,
            {{"vehicle_id", id},
             {"kind", kind},
             {"position", {position.x, position.y, position.z}},
             {"yaw_deg", yawDegrees}},
            __FILE__, __LINE__, __func__);
        Terminal::instance().addLog(
            std::string("[VEHICLE] test run ") + kind + " id=" +
            std::to_string(id));
    };
    Terminal::instance().registerCommand({
        "va_pose",
        "Test only: place the seated car at x y z and yaw pitch roll degrees",
        "va_pose <x> <y> <z> <yaw> <pitch> <roll>",
        [](const std::vector<std::string>& args) {
            float values[6] = {};
            if (args.size() < 6)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: va_pose <x> <y> <z> <yaw> <pitch> <roll>");
                return;
            }
            for (int index = 0; index < 6; ++index)
            {
                if (!parseFloat(args[static_cast<size_t>(index)],
                                values[index]))
                {
                    Terminal::instance().addLog("[VEHICLE] va_pose: bad number");
                    return;
                }
            }
            const uint32_t id = VehicleSystem::instance().localVehicleId();
            VehicleState* state = VehicleSystem::instance().find(id);
            PhysicalEntity* entity =
                state ? PhysicalEntitySystem::instance().find(state->entityId)
                      : nullptr;
            if (!state || !entity)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] va_pose: seat a car first");
                return;
            }
            const glm::vec3 position(values[0], values[1], values[2]);
            const glm::quat rotation =
                glm::angleAxis(glm::radians(values[3]), glm::vec3(0, 0, 1)) *
                glm::angleAxis(glm::radians(values[4]), glm::vec3(0, 1, 0)) *
                glm::angleAxis(glm::radians(values[5]), glm::vec3(1, 0, 0));
            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), position) *
                glm::mat4_cast(rotation);
            entity->transform = transform;
            entity->previousTransform = transform;
            // The test pose must rotate the physics orientation too. Setting
            // only the transform left the roof-drop probe upright (up_dot
            // 0.999) while the visual box was rolled 180 degrees.
            entity->orientation = glm::normalize(rotation);
            entity->velocity = glm::vec3(0.0f);
            entity->angularVelocity = glm::vec3(0.0f);
            entity->sleeping = false;
            entity->sleepTicks = 0;
            state->originVelocity = glm::vec3(0.0f);
            state->originAngularVelocity = glm::vec3(0.0f);
            state->inputOverride = false;
            state->inputOverrideTicks = 0;
            state->pendingInput = VehicleInput{};
            // The server owns the authoritative body; send the same test pose
            // so the roof/landing probe is not a client-only teleport.
            if (::mimita::game::mpContextPtr() &&
                ::mimita::game::mpContextPtr()->active)
            {
                char poseCommand[160];
                std::snprintf(poseCommand, sizeof(poseCommand),
                              "va_pose %.5f %.5f %.5f %.5f %.5f %.5f",
                              values[0], values[1], values[2], values[3],
                              values[4], values[5]);
                MimitaNet::mpSendServerCommand(
                    *::mimita::game::mpContextPtr(), poseCommand);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.pose.test", std::to_string(id),
                "test-only car pose applied", 0,
                {{"vehicle_id", id},
                 {"position", {position.x, position.y, position.z}},
                 {"yaw_deg", values[3]},
                 {"pitch_deg", values[4]},
                 {"roll_deg", values[5]}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog("[VEHICLE] pose applied");
        }});

    Terminal::instance().registerCommand({
        "va_wall_test",
        "Spawn, seat and boost a car head-on at the +Y wall",
        "va_wall_test",
        [startSeatedTest](const std::vector<std::string>&) {
            startSeatedTest("wall", glm::vec3(-40.0f, -20.0f, 0.35f), -90.0f);
        }
    });
    Terminal::instance().registerCommand({
        "va_goal_test",
        "Spawn, seat and boost a car straight into the orange goal back",
        "va_goal_test",
        [startSeatedTest](const std::vector<std::string>&) {
            startSeatedTest("goal", glm::vec3(52.0f, 0.0f, 0.35f), 0.0f);
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_axes",
        "Toggle the local car front/back/left/right/up/down axis arrows",
        "vehicle_axes [on|off]",
        [](const std::vector<std::string>& args) {
            const bool on = args.empty() ? !vehicleAxesEnabled()
                                         : (args[0] == "on" || args[0] == "1");
            setVehicleAxesEnabled(on);
            Terminal::instance().addLog(std::string("[VEHICLE] axes ") +
                                        (on ? "on" : "off"));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_wheels",
        "Toggle the wheel physics overlay: suspension ray, contact point, radius sphere, chassis hitbox",
        "vehicle_wheels [on|off]",
        [](const std::vector<std::string>& args) {
            const bool on = args.empty() ? !vehiclePhysicsDebugEnabled()
                                         : (args[0] == "on" || args[0] == "1");
            setVehiclePhysicsDebugEnabled(on);
            Terminal::instance().addLog(
                std::string("[VEHICLE] debug overlay ") +
                (on ? "on (saved to config/debug/rocket-league-debug.json)"
                    : "off (saved to config/debug/rocket-league-debug.json)"));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_sticky",
        "Live wall/ceiling adhesion base scale (no arg prints, 'off' clears)",
        "vehicle_sticky [scale|off]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                const float value = vehicleStickyScaleOverride();
                Terminal::instance().addLog(
                    value >= 0.0f
                        ? "[VEHICLE] sticky override " + std::to_string(value)
                        : "[VEHICLE] sticky override off (profile value)");
                return;
            }
            if (args[0] == "off" || args[0] == "reset" || args[0] == "0")
            {
                setVehicleStickyScaleOverride(-1.0f);
                Terminal::instance().addLog("[VEHICLE] sticky override off");
                return;
            }
            try
            {
                const float value = std::stof(args[0]);
                setVehicleStickyScaleOverride(std::max(0.0f, value));
                Terminal::instance().addLog(
                    "[VEHICLE] sticky base scale " + std::to_string(value));
            }
            catch (...)
            {
                Terminal::instance().addLog("[VEHICLE] usage: vehicle_sticky [scale|off]");
            }
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_stickywall",
        "Live wall/ceiling sticky term (1.0 RocketSim, 1.5 stylish; 'off' clears)",
        "vehicle_stickywall [scale|off]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog(
                    "[VEHICLE] sticky wall term " +
                    std::to_string(vehicleStickyWallOverride()) +
                    " (negative = profile)");
                return;
            }
            if (args[0] == "off" || args[0] == "reset")
            {
                setVehicleStickyWallOverride(-1.0f);
                Terminal::instance().addLog(
                    "[VEHICLE] sticky wall term profile default");
                return;
            }
            try
            {
                const float value = std::stof(args[0]);
                setVehicleStickyWallOverride(std::max(0.0f, value));
                Terminal::instance().addLog(
                    "[VEHICLE] sticky wall term " + std::to_string(value));
            }
            catch (...)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_stickywall [scale|off]");
            }
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_dodge",
        "Live dodge cap and pitch/roll acceleration (no arg prints, 'off' clears)",
        "vehicle_dodge [radps|off] [pitchAccel] [rollAccel]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                const float value = vehicleDodgeMaxOverride();
                const float pitch = vehicleDodgePitchAccelOverride();
                const float roll = vehicleDodgeRollAccelOverride();
                Terminal::instance().addLog(
                    value > 0.0f
                        ? "[VEHICLE] dodge cap " + std::to_string(value) +
                              " rad/s, pitch " + std::to_string(pitch) +
                              ", roll " + std::to_string(roll)
                        : "[VEHICLE] dodge overrides off (profile values)");
                return;
            }
            if (args[0] == "off" || args[0] == "reset" || args[0] == "0")
            {
                setVehicleDodgeMaxOverride(-1.0f);
                setVehicleDodgeAccelOverride(-1.0f, -1.0f);
                Terminal::instance().addLog("[VEHICLE] dodge overrides off");
                return;
            }
            try
            {
                const float value = std::stof(args[0]);
                setVehicleDodgeMaxOverride(std::max(0.0f, value));
                if (args.size() >= 3)
                    setVehicleDodgeAccelOverride(
                        std::max(0.0f, std::stof(args[1])),
                        std::max(0.0f, std::stof(args[2])));
                Terminal::instance().addLog(
                    "[VEHICLE] dodge cap " + std::to_string(value) + " rad/s");
            }
            catch (...)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_dodge [radps|off] [pitchAccel] [rollAccel]");
            }
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_cancel",
        "Live residual dodge-spin damping rate in s^-1 (no arg prints, 'off' restores 20/s, 0 disables)",
        "vehicle_cancel [rate|off]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                Terminal::instance().addLog(
                    "[VEHICLE] cancel damping " +
                    std::to_string(vehicleCancelDamping()) + " s^-1");
                return;
            }
            if (args[0] == "off" || args[0] == "reset")
            {
                setVehicleCancelDamping(-1.0f);
                Terminal::instance().addLog(
                    "[VEHICLE] cancel damping 20.0 s^-1 (built-in)");
                return;
            }
            try
            {
                const float value = std::stof(args[0]);
                setVehicleCancelDamping(std::max(0.0f, value));
                Terminal::instance().addLog(
                    "[VEHICLE] cancel damping " + std::to_string(value) +
                    " s^-1");
            }
            catch (...)
            {
                Terminal::instance().addLog(
                    "[VEHICLE] usage: vehicle_cancel [rate|off]");
            }
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_edgeassist",
        "Toggle the opt-in edge/corner righting assist (1:1 default is off)",
        "vehicle_edgeassist [on|off|profile]",
        [](const std::vector<std::string>& args) {
            if (args.empty())
            {
                const int value = vehicleEdgeAssistOverride();
                Terminal::instance().addLog(
                    value < 0 ? "[VEHICLE] edge assist profile default"
                              : (value ? "[VEHICLE] edge assist on"
                                       : "[VEHICLE] edge assist off"));
                return;
            }
            if (args[0] == "on" || args[0] == "1")
                setVehicleEdgeAssistOverride(1);
            else if (args[0] == "off" || args[0] == "0")
                setVehicleEdgeAssistOverride(0);
            else
                setVehicleEdgeAssistOverride(-1);
            Terminal::instance().addLog(
                std::string("[VEHICLE] edge assist ") + args[0]);
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_debug",
        "Toggle the vehicle debug overlay flag",
        "vehicle_debug [on|off]",
        [](const std::vector<std::string>& args) {
            const bool enabled = args.empty()
                ? !vehiclePhysicsDebugEnabled()
                : (args[0] == "on" || args[0] == "1");
            setVehiclePhysicsDebugEnabled(enabled);
            Terminal::instance().addLog(
                enabled ? "[VEHICLE] debug on (persisted)"
                        : "[VEHICLE] debug off (persisted)");
        }
    });

    Terminal::instance().registerCommand({
        "gamepad_status",
        "Log the current gamepad device and logical action values",
        "gamepad_status",
        [](const std::vector<std::string>&) {
            GamepadInput& pad = GamepadInput::instance();
            pad.logState("gamepad status requested");
            Terminal::instance().addLog(
                std::string("[GAMEPAD] connected=") +
                (pad.connected() ? "yes" : "no") +
                " name=" + pad.name() +
                " standard=" + (pad.standardMapping() ? "yes" : "no") +
                " raw=" + (pad.rawFallback() ? "yes" : "no") +
                " virtual=" + (pad.virtualActive() ? "yes" : "no"));
        }
    });

    Terminal::instance().registerCommand({
        "hud_car_assist",
        "Show or hide the engine/gear assist readout (default off)",
        "hud_car_assist [on|off]",
        [](const std::vector<std::string>& args) {
            VehicleSystem& vehicles = VehicleSystem::instance();
            const bool on = args.empty() ? !vehicles.hudCarAssistEnabled()
                                         : (args[0] == "on");
            vehicles.setHudCarAssistEnabled(on);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.preference", "vehicle",
                "hud car assist toggled", 0,
                {{"preference", "hud_car_assist"},
                 {"enabled", on},
                 {"default", VehicleSystem::defaultHudCarAssist()}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(std::string("[VEHICLE] hud_car_assist ") +
                                        (on ? "on" : "off"));
        }
    });

    Terminal::instance().registerCommand({
        "hud_speed",
        "Show or hide the km/h and rpm readout (default off)",
        "hud_speed [on|off]",
        [](const std::vector<std::string>& args) {
            VehicleSystem& vehicles = VehicleSystem::instance();
            const bool on = args.empty() ? !vehicles.hudSpeedEnabled()
                                         : (args[0] == "on");
            vehicles.setHudSpeedEnabled(on);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.preference", "vehicle",
                "hud speed readout toggled", 0,
                {{"preference", "hud_speed"},
                 {"enabled", on},
                 {"default", VehicleSystem::defaultHudSpeed()}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(std::string("[VEHICLE] hud_speed ") +
                                        (on ? "on" : "off"));
        }
    });

    Terminal::instance().registerCommand({
        "vehicle_exit_prompt",
        "Show or hide the enter/exit vehicle prompt (default off; F still exits)",
        "vehicle_exit_prompt [on|off]",
        [](const std::vector<std::string>& args) {
            VehicleSystem& vehicles = VehicleSystem::instance();
            const bool on = args.empty() ? !vehicles.exitPromptEnabled()
                                         : (args[0] == "on");
            vehicles.setExitPromptEnabled(on);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.preference", "vehicle",
                "vehicle exit prompt toggled", 0,
                {{"preference", "vehicle_exit_prompt"},
                 {"enabled", on},
                 {"default", VehicleSystem::defaultExitPrompt()}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                std::string("[VEHICLE] vehicle_exit_prompt ") +
                (on ? "on" : "off"));
        }
    });

    // The defaults are stated once at startup so a missing prompt or readout is
    // explained by the journal instead of looking broken.
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "vehicle.preferences", "vehicle",
        "presentation preference defaults", 0,
        {{"hud_speed", VehicleSystem::defaultHudSpeed()},
         {"hud_car_assist", VehicleSystem::defaultHudCarAssist()},
         {"vehicle_exit_prompt", VehicleSystem::defaultExitPrompt()},
         {"exit_key", "F"}},
        __FILE__, __LINE__, __func__);

    Terminal::instance().registerCommand({
        "focus_window",
        "Bring the game window to the foreground so keyboard input works",
        "focus_window",
        [](const std::vector<std::string>&) {
            const bool ok = InputRouter::focusGameWindow();
            Terminal::instance().addLog(
                ok ? "[INPUT] game window focused"
                   : "[INPUT] could not take focus; click the game window");
        }
    });

    Terminal::instance().registerCommand({
        "gamepad_virtual",
        "Inject bounded synthetic pad values for controller-path proof",
        "gamepad_virtual <throttle> <brake> <steer> <jump> <boost> <powerslide> <ballcam> | off",
        [](const std::vector<std::string>& args) {
            GamepadInput& pad = GamepadInput::instance();
            if (args.size() == 1 &&
                (args[0] == "off" || args[0] == "0" || args[0] == "clear"))
            {
                pad.clearVirtualState();
                Terminal::instance().addLog("[GAMEPAD] virtual off");
                return;
            }
            if (args.size() != 7)
            {
                Terminal::instance().addLog(
                    "[GAMEPAD] usage: gamepad_virtual <throttle> <brake> "
                    "<steer> <jump> <boost> <powerslide> <ballcam> | off");
                return;
            }
            float values[7] = {};
            for (int i = 0; i < 7; ++i)
                if (!parseFloat(args[i], values[i]))
                {
                    Terminal::instance().addLog(
                        "[GAMEPAD] non-numeric argument");
                    return;
                }
            pad.setVirtualState(values[0], values[1], values[2],
                                values[3] > 0.5f, values[4] > 0.5f,
                                values[5] > 0.5f, values[6] > 0.5f);
            Terminal::instance().addLog(
                "[GAMEPAD] virtual throttle=" + args[0] +
                " brake=" + args[1] + " steer=" + args[2] +
                " jump=" + args[3] + " boost=" + args[4] +
                " powerslide=" + args[5] + " ballcam=" + args[6]);
        }
    });

    Terminal::instance().registerCommand({
        "gamepad_virtual_action",
        "Inject one bounded synthetic gamepad action (D-pad, jump, air roll)",
        "gamepad_virtual_action <jump|airRollLeft|airRollRight|passBall|airDribble|takePossession|defendShot> <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 2) {
                Terminal::instance().addLog(
                    "[GAMEPAD] usage: gamepad_virtual_action <action> <0|1>");
                return;
            }
            const bool pressed = args[1] != "0" && args[1] != "false";
            GamepadInput::instance().setVirtualAction(args[0], pressed);
            Terminal::instance().addLog(
                "[GAMEPAD] virtual action " + args[0] + "=" +
                (pressed ? "1" : "0"));
        }
    });

    Terminal::instance().registerCommand({
        "rl_regression_probe",
        "Run RocketGPU input-direction and infinite-boost regression probes",
        "rl_regression_probe",
        [](const std::vector<std::string>&) {
            const RocketGpuRegressionProbeResult result =
                runRocketGpuRegressionProbe();
            nlohmann::json inputCases = nlohmann::json::array();
            for (const RocketGpuProbeCase& entry : result.inputCases)
            {
                inputCases.push_back({
                    {"name", entry.name},
                    {"pass", entry.pass},
                    {"metric_a", entry.metricA},
                    {"metric_b", entry.metricB},
                    {"detail", entry.detail}});
            }
            nlohmann::json boostCases = nlohmann::json::array();
            for (const RocketGpuProbeCase& entry : result.boostCases)
            {
                boostCases.push_back({
                    {"name", entry.name},
                    {"pass", entry.pass},
                    {"metric_a", entry.metricA},
                    {"metric_b", entry.metricB},
                    {"detail", entry.detail}});
            }
            Terminal::instance().addLog(
                result.ok
                    ? "[RL] RocketGPU regression probe PASS"
                    : "[RL] RocketGPU regression probe FAIL: " + result.error);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.regression_probe", "rocketgpu",
                result.ok
                    ? "RocketGPU input-direction and infinite-boost regression proof passed"
                    : "RocketGPU regression probe failed",
                0,
                {{"backend", "rocketgpu"},
                 {"ok", result.ok},
                 {"mapping_ok", result.mappingOk},
                 {"input_directions_ok", result.inputDirectionsOk},
                 {"infinite_boost_ok", result.infiniteBoostOk},
                 {"input_cases", inputCases},
                 {"boost_cases", boostCases},
                 {"boost_max_observed", result.boostMaxObserved},
                 {"boost_min_while_infinite",
                  result.boostMinWhileInfinite},
                 {"boost_after_enable_hold", result.boostAfterEnableHold},
                 {"boost_after_disable_hold", result.boostAfterDisableHold},
                 {"boost_consumed_after_disable",
                  result.boostConsumedAfterDisable},
                 {"error", result.error}},
                __FILE__, __LINE__, __func__);
        }
    });

    Terminal::instance().registerCommand({
        "rl_input_timing_probe",
        "Run tick-duration input matrices against an independent RocketGPU reference",
        "rl_input_timing_probe",
        [](const std::vector<std::string>&) {
            const RlInputTimingProbeResult result = runRlInputTimingProbe();
            int loggedFailedCases = 0;
            for (const RlInputTimingCaseResult& entry : result.cases) {
                if (entry.pass || loggedFailedCases >= 12)
                    continue;
                ++loggedFailedCases;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.physics.backend.input_timing_probe.failed_case",
                    "rocketgpu",
                    "one tick-duration input reference matrix case failed",
                    0,
                    {{"kind", entry.kind},
                     {"magnitude", entry.magnitude},
                     {"duration_ticks", entry.durationTicks},
                     {"pass", entry.pass},
                     {"release_zero_ok", entry.releaseZeroOk},
                     {"trajectory_match_ok", entry.trajectoryMatchOk},
                     {"max_position_delta_m", entry.maxPositionDeltaM},
                     {"max_velocity_delta_mps", entry.maxVelocityDeltaMps},
                     {"max_angular_delta_radps", entry.maxAngularDeltaRadps},
                     {"final_position_x", entry.finalPositionX},
                     {"final_velocity_x", entry.finalVelocityX},
                     {"final_angular_x", entry.finalAngularX},
                     {"detail", entry.detail}},
                    __FILE__, __LINE__, __func__);
            }
            Terminal::instance().addLog(
                result.ok
                    ? "[RL] input timing probe PASS"
                    : "[RL] input timing probe FAIL: " + result.error);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.input_timing_probe", "rocketgpu",
                result.ok
                    ? "tick-duration input matrices matched an independent RocketGPU reference"
                    : "tick-duration input reference probe failed",
                0,
                {{"backend", "rocketgpu"},
                 {"ok", result.ok},
                 {"mapping_ok", result.mappingOk},
                 {"release_zero_ok", result.releaseZeroOk},
                 {"trajectory_match_ok", result.trajectoryMatchOk},
                 {"case_count", result.caseCount},
                 {"passed_cases", result.passedCases},
                 {"failed_cases", result.failedCases},
                 {"failed_cases_logged", loggedFailedCases},
                 {"max_position_delta_m", result.maxPositionDeltaM},
                 {"max_velocity_delta_mps", result.maxVelocityDeltaMps},
                 {"max_angular_delta_radps", result.maxAngularDeltaRadps},
                 {"tolerance", 1e-4f},
                 {"error", result.error}},
                __FILE__, __LINE__, __func__);
        }
    });

    Terminal::instance().registerCommand({
        "rl_checkpoint_probe",
        "Run Gate-1 RocketGPU native checkpoint/read-only/fallback proof",
        "rl_checkpoint_probe",
        [](const std::vector<std::string>&) {
            const RocketGpuCheckpointProbeResult result =
                runRocketGpuCheckpointProbe();
            Terminal::instance().addLog(
                result.ok
                    ? "[RL] RocketGPU checkpoint probe PASS"
                    : "[RL] RocketGPU checkpoint probe FAIL: " + result.error);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.checkpoint_probe", "rocketgpu",
                result.ok
                    ? "RocketGPU native checkpoint determinism and read-only proof passed"
                    : "RocketGPU native checkpoint probe failed",
                0,
                {{"backend", "rocketgpu"},
                 {"ok", result.ok},
                 {"checkpoint_bit_exact", result.checkpointBitExact},
                 {"fresh_restore_bit_exact", result.freshRestoreBitExact},
                 {"reset_ok", result.resetOk},
                 {"snapshot_read_only", result.snapshotReadOnly},
                 {"fallback_blocked", result.fallbackBlocked},
                 {"ticks", result.ticks},
                 {"hash_a", result.hashA},
                 {"hash_b", result.hashB},
                 {"initial_z_m", result.initialZ},
                 {"final_x_m", result.finalX},
                 {"final_y_m", result.finalY},
                 {"final_z_m", result.finalZ},
                 {"settle_x_m", result.settleX},
                 {"settle_y_m", result.settleY},
                 {"settle_z_m", result.settleZ},
                 {"settle_speed_mps", result.settleSpeed},
                 {"settle_on_ground", result.settleOnGround},
                 {"step_ownership_enforced", result.stepOwnershipEnforced},
                 {"state_digest_exact", result.stateDigestExact},
                 {"full_state_load_exact", result.fullStateLoadExact},
                 {"diagnostics_available", result.diagnosticsAvailable},
                 {"digest_hash", result.digestHash},
                 {"digest_bytes", result.digestBytes},
                 {"error", result.error}},
                __FILE__, __LINE__, __func__);
        }
    });
}
