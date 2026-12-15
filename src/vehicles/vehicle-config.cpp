// 2026-10-27

#include "vehicles/vehicle-config.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "utils/json-comments.h"

using json = nlohmann::json;

namespace {

int64_t modifiedTime(const std::string& path)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    if (ec)
        return 0;
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               time.time_since_epoch())
        .count();
}

float readFloat(const json& root, const char* key, float fallback,
                float minimum, float maximum)
{
    if (!root.contains(key) || !root[key].is_number())
        return fallback;
    const float value = root[key].get<float>();
    if (!std::isfinite(value))
        return fallback;
    return std::clamp(value, minimum, maximum);
}

glm::vec3 readVec3(const json& root, const char* key, const glm::vec3& fallback)
{
    if (!root.contains(key) || !root[key].is_array() || root[key].size() != 3)
        return fallback;
    glm::vec3 value(fallback);
    for (int i = 0; i < 3; ++i)
    {
        if (!root[key][i].is_number())
            return fallback;
        value[i] = root[key][i].get<float>();
        if (!std::isfinite(value[i]))
            return fallback;
    }
    return value;
}

bool readBool(const json& root, const char* key, bool fallback)
{
    if (!root.contains(key) || !root[key].is_boolean())
        return fallback;
    return root[key].get<bool>();
}

std::string readString(const json& root, const char* key,
                       const std::string& fallback)
{
    if (!root.contains(key) || !root[key].is_string())
        return fallback;
    return root[key].get<std::string>();
}

VehicleWheelSpec parseWheel(const json& wheel)
{
    VehicleWheelSpec spec;
    spec.hub = readVec3(wheel, "hub", spec.hub);
    spec.radius = readFloat(wheel, "radius", spec.radius, 0.05f, 2.0f);
    spec.collisionRadius =
        readFloat(wheel, "collisionRadius", spec.collisionRadius, 0.0f, 2.0f);
    spec.width = readFloat(wheel, "width", spec.width, 0.02f, 1.5f);
    spec.suspensionAxis =
        readVec3(wheel, "suspensionAxis", spec.suspensionAxis);
    if (glm::dot(spec.suspensionAxis, spec.suspensionAxis) < 1e-6f)
        spec.suspensionAxis = glm::vec3(0.0f, 0.0f, -1.0f);
    spec.suspensionAxis = glm::normalize(spec.suspensionAxis);
    spec.spinAxis = readVec3(wheel, "spinAxis", spec.spinAxis);
    if (glm::dot(spec.spinAxis, spec.spinAxis) < 1e-6f)
        spec.spinAxis = glm::vec3(0.0f, 1.0f, 0.0f);
    spec.spinAxis = glm::normalize(spec.spinAxis);
    spec.steerAxis = readVec3(wheel, "steerAxis", spec.steerAxis);
    if (glm::dot(spec.steerAxis, spec.steerAxis) < 1e-6f)
        spec.steerAxis = glm::vec3(0.0f, 0.0f, 1.0f);
    spec.steerAxis = glm::normalize(spec.steerAxis);
    spec.restLength =
        readFloat(wheel, "restLength", spec.restLength, 0.0f, 3.0f);
    spec.travel = readFloat(wheel, "travel", spec.travel, 0.0f, 2.0f);
    spec.springRate =
        readFloat(wheel, "springRate", spec.springRate, 0.0f, 2.0e6f);
    spec.damperRate =
        readFloat(wheel, "damperRate", spec.damperRate, 0.0f, 2.0e5f);
    spec.antiRoll =
        readFloat(wheel, "antiRoll", spec.antiRoll, 0.0f, 2.0e6f);
    spec.antiRollDamping = readFloat(wheel, "antiRollDamping",
                                     spec.antiRollDamping, 0.0f, 2.0e6f);
    spec.unsprungMass =
        readFloat(wheel, "unsprungMass", spec.unsprungMass, 0.1f, 2000.0f);
    spec.spinInertia = readFloat(wheel, "spinInertia", spec.spinInertia,
                                 0.0f, 1.0e5f);
    spec.maxSpinVelocity = readFloat(wheel, "maxSpinVelocity",
                                     spec.maxSpinVelocity, 1.0f, 5000.0f);
    spec.camberDeg = readFloat(wheel, "camberDeg", spec.camberDeg,
                               -20.0f, 20.0f);
    spec.toeDeg = readFloat(wheel, "toeDeg", spec.toeDeg, -20.0f, 20.0f);
    spec.casterDeg = readFloat(wheel, "casterDeg", spec.casterDeg,
                               -20.0f, 20.0f);
    if (wheel.contains("visualHub") && wheel["visualHub"].is_array()) {
        spec.visualHub = readVec3(wheel, "visualHub", spec.visualHub);
        spec.hasVisualTransform = true;
    }
    if (wheel.contains("visualRadius")) {
        spec.visualRadius =
            readFloat(wheel, "visualRadius", spec.visualRadius, 0.02f, 2.0f);
        spec.hasVisualTransform = true;
    }
    if (wheel.contains("visualWidth")) {
        spec.visualWidth =
            readFloat(wheel, "visualWidth", spec.visualWidth, 0.02f, 1.5f);
        spec.hasVisualTransform = true;
    }
    spec.visualModel = readString(wheel, "visualModel", spec.visualModel);
    spec.steer = readBool(wheel, "steer", spec.steer);
    spec.drive = readBool(wheel, "drive", spec.drive);
    spec.brake = readBool(wheel, "brake", spec.brake);
    return spec;
}

VehicleTireSpec parseTire(const json& root)
{
    VehicleTireSpec spec;
    spec.mu = readFloat(root, "mu", spec.mu, 0.05f, 4.0f);
    spec.loadSensitivity = readFloat(root, "loadSensitivity",
                                     spec.loadSensitivity, 0.0f, 0.01f);
    spec.nominalLoad = readFloat(root, "nominalLoad", spec.nominalLoad,
                                 1.0f, 1.0e6f);
    spec.peakSlipRatio = readFloat(root, "peakSlipRatio",
                                   spec.peakSlipRatio, 0.01f, 2.0f);
    spec.peakSlipAngle = readFloat(root, "peakSlipAngle",
                                   spec.peakSlipAngle, 0.01f, 1.5f);
    spec.frictionCircle = readBool(root, "frictionCircle", spec.frictionCircle);
    spec.lowSpeed = readFloat(root, "lowSpeed", spec.lowSpeed, 0.01f, 10.0f);
    spec.lowSpeedGrip = readFloat(root, "lowSpeedGrip", spec.lowSpeedGrip,
                                  0.1f, 5.0f);
    spec.rollingResistance = readFloat(root, "rollingResistance",
                                       spec.rollingResistance, 0.0f, 1.0f);
    spec.maxLoadScale = readFloat(root, "maxLoadScale",
                                  spec.maxLoadScale, 0.1f, 20.0f);
    spec.slipStiffness = readFloat(root, "slipStiffness",
                                   spec.slipStiffness, 0.05f, 5.0f);
    spec.camberGain = readFloat(root, "camberGain", spec.camberGain,
                                -5.0f, 5.0f);
    return spec;
}

VehicleEngineSpec parseEngine(const json& root)
{
    VehicleEngineSpec spec;
    spec.inertia = readFloat(root, "inertia", spec.inertia, 0.01f, 50.0f);
    spec.idleRpm = readFloat(root, "idleRpm", spec.idleRpm, 1.0f, 5000.0f);
    spec.redlineRpm =
        readFloat(root, "redlineRpm", spec.redlineRpm, spec.idleRpm + 100.0f,
                  20000.0f);
    spec.frictionTorque = readFloat(root, "frictionTorque",
                                    spec.frictionTorque, 0.0f, 5000.0f);
    if (root.contains("torqueCurve") && root["torqueCurve"].is_array())
    {
        spec.torqueCurve.clear();
        for (const json& point : root["torqueCurve"])
        {
            if (!point.is_array() || point.size() != 2 ||
                !point[0].is_number() || !point[1].is_number())
                continue;
            const float rpm = point[0].get<float>();
            const float torque = point[1].get<float>();
            if (!std::isfinite(rpm) || !std::isfinite(torque) || rpm < 0.0f)
                continue;
            spec.torqueCurve.emplace_back(rpm, std::max(torque, 0.0f));
        }
        std::sort(spec.torqueCurve.begin(), spec.torqueCurve.end(),
                  [](const glm::vec2& a, const glm::vec2& b) {
                      return a.x < b.x;
                  });
    }
    if (root.contains("turbo") && root["turbo"].is_object())
    {
        const json& turbo = root["turbo"];
        spec.turboMaxBoost = readFloat(turbo, "maxBoost", 0.0f, 0.0f, 5.0f);
        spec.turboSpoolRate =
            readFloat(turbo, "spoolRate", spec.turboSpoolRate, 0.0f, 50.0f);
        spec.turboLag = readFloat(turbo, "lag", spec.turboLag, 0.0f, 2.0f);
    }
    spec.clutchKickBoost = readFloat(root, "clutchKickBoost",
                                     spec.clutchKickBoost, 0.0f, 10.0f);
    return spec;
}

VehicleGearboxSpec parseGearbox(const json& root)
{
    VehicleGearboxSpec spec;
    if (root.contains("ratios") && root["ratios"].is_array())
    {
        spec.ratios.clear();
        for (const json& value : root["ratios"])
        {
            if (!value.is_number())
                continue;
            const float ratio = value.get<float>();
            if (std::isfinite(ratio))
                spec.ratios.push_back(ratio);
        }
    }
    if (spec.ratios.size() < 3)
        spec.ratios = VehicleGearboxSpec{}.ratios;
    spec.finalDrive = readFloat(root, "finalDrive", spec.finalDrive,
                                0.1f, 20.0f);
    spec.shiftTime = readFloat(root, "shiftTime", spec.shiftTime, 0.0f, 2.0f);
    spec.clutchCapacity = readFloat(root, "clutchCapacity",
                                    spec.clutchCapacity, 1.0f, 20000.0f);
    return spec;
}

json vec3Json(const glm::vec3& value)
{
    return json::array({value.x, value.y, value.z});
}

json vehicleSpecJson(const VehicleSpec& spec)
{
    json root = json::object();
    root["id"] = spec.id;
    root["massKg"] = spec.massKg;
    root["density"] = spec.density;
    root["centerOfMass"] = vec3Json(spec.centerOfMass);
    root["length"] = spec.halfExtents.x * 2.0f;
    root["width"] = spec.halfExtents.y * 2.0f;
    root["height"] = spec.halfExtents.z * 2.0f;
    root["collisionCenter"] = vec3Json(spec.collisionCenter);
    root["drag"] = spec.drag;
    root["downforce"] = spec.downforce;
    root["bodyFriction"] = spec.bodyFriction;
    root["bodyWallFriction"] = spec.bodyWallFriction;
    root["bodyRestitution"] = spec.bodyRestitution;
    root["reboundScale"] = spec.reboundScale;
    root["coastDeceleration"] = spec.coastDeceleration;
    root["coastSpinDamping"] = spec.coastSpinDamping;
    root["speedTargets"] = {
        {"zeroTo60KmhSeconds", spec.targetZeroTo60Seconds},
        {"topSpeedKmh", spec.targetTopSpeedKmh},
    };
    root["linearDamping"] = spec.linearDamping;
    root["angularDamping"] = spec.angularDamping;
    root["maxAngularSpeed"] = spec.maxAngularSpeed;
    root["sleepLinearThreshold"] = spec.sleepLinearThreshold;
    root["sleepAngularThreshold"] = spec.sleepAngularThreshold;
    root["sleepRequiredTicks"] = spec.sleepRequiredTicks;
    root["maxSuspensionForce"] = spec.maxSuspensionForce;
    root["bumpStopStiffness"] = spec.bumpStopStiffness;
    root["bumpStopDamping"] = spec.bumpStopDamping;
    root["antiRollForceScale"] = spec.antiRollForceScale;
    root["stabilityVerticalDamping"] = spec.stabilityVerticalDamping;
    root["stabilityAngularDamping"] = spec.stabilityAngularDamping;
    root["idleSettleSpeed"] = spec.idleSettleSpeed;
    root["idleSettleHorizontal"] = spec.idleSettleHorizontal;
    root["idleSettleVertical"] = spec.idleSettleVertical;
    root["idleSettleAngular"] = spec.idleSettleAngular;
    root["interactionRadius"] = spec.interactionRadius;
    root["bodyTexture"] = spec.bodyTexture;
    root["wheelTexture"] = spec.wheelTexture;
    root["engineSound"] = spec.engineSound;
    root["wheelSegments"] = spec.wheelSegments;

    root["wheels"] = json::array();
    for (const VehicleWheelSpec& wheel : spec.wheels)
    {
        root["wheels"].push_back({
            {"hub", vec3Json(wheel.hub)},
            {"radius", wheel.radius},
            {"width", wheel.width},
            {"suspensionAxis", vec3Json(wheel.suspensionAxis)},
            {"spinAxis", vec3Json(wheel.spinAxis)},
            {"steerAxis", vec3Json(wheel.steerAxis)},
            {"restLength", wheel.restLength},
            {"travel", wheel.travel},
            {"springRate", wheel.springRate},
            {"damperRate", wheel.damperRate},
            {"antiRoll", wheel.antiRoll},
            {"antiRollDamping", wheel.antiRollDamping},
            {"unsprungMass", wheel.unsprungMass},
            {"spinInertia", wheel.spinInertia},
            {"maxSpinVelocity", wheel.maxSpinVelocity},
            {"camberDeg", wheel.camberDeg},
            {"toeDeg", wheel.toeDeg},
            {"casterDeg", wheel.casterDeg},
            {"steer", wheel.steer},
            {"drive", wheel.drive},
            {"brake", wheel.brake},
        });
    }

    root["tire"] = {
        {"mu", spec.tire.mu},
        {"loadSensitivity", spec.tire.loadSensitivity},
        {"nominalLoad", spec.tire.nominalLoad},
        {"peakSlipRatio", spec.tire.peakSlipRatio},
        {"peakSlipAngle", spec.tire.peakSlipAngle},
        {"frictionCircle", spec.tire.frictionCircle},
        {"lowSpeed", spec.tire.lowSpeed},
        {"lowSpeedGrip", spec.tire.lowSpeedGrip},
        {"rollingResistance", spec.tire.rollingResistance},
        {"maxLoadScale", spec.tire.maxLoadScale},
        {"slipStiffness", spec.tire.slipStiffness},
        {"camberGain", spec.tire.camberGain},
    };
    root["engine"] = {
        {"inertia", spec.engine.inertia},
        {"idleRpm", spec.engine.idleRpm},
        {"redlineRpm", spec.engine.redlineRpm},
        {"frictionTorque", spec.engine.frictionTorque},
        {"clutchKickBoost", spec.engine.clutchKickBoost},
        {"torqueCurve", json::array()},
        {"turbo", {
            {"maxBoost", spec.engine.turboMaxBoost},
            {"spoolRate", spec.engine.turboSpoolRate},
            {"lag", spec.engine.turboLag},
        }},
    };
    for (const glm::vec2& point : spec.engine.torqueCurve)
        root["engine"]["torqueCurve"].push_back(json::array({point.x, point.y}));

    root["gearbox"] = {
        {"ratios", spec.gearbox.ratios},
        {"finalDrive", spec.gearbox.finalDrive},
        {"shiftTime", spec.gearbox.shiftTime},
        {"clutchCapacity", spec.gearbox.clutchCapacity},
    };
    root["differential"] = {
        {"type", spec.differential.type},
        {"frontRearSplit", spec.differential.frontRearSplit},
        {"preloadTorque", spec.differential.preloadTorque},
        {"powerLock", spec.differential.powerLock},
        {"coastLock", spec.differential.coastLock},
        {"lockStrength", spec.differential.lockStrength},
        {"biasRatio", spec.differential.biasRatio},
    };
    root["steering"] = {
        {"maxAngleDeg", spec.steering.maxAngleDeg},
        {"speedFalloff", spec.steering.speedFalloff},
        {"returnRate", spec.steering.returnRate},
        {"directionSign", spec.steering.directionSign},
        {"ackermann", spec.steering.ackermann},
    };
    root["brakes"] = {
        {"maxTorque", spec.brakes.maxTorque},
        {"handbrakeTorque", spec.brakes.handbrakeTorque},
        {"handbrakeGripScale", spec.brakes.handbrakeGripScale},
    };
    root["seats"] = json::array();
    for (const VehicleSeatSpec& seat : spec.seats)
    {
        root["seats"].push_back({
            {"name", seat.name},
            {"anchor", vec3Json(seat.anchor)},
            {"pose", seat.pose},
            {"riderOffset", vec3Json(seat.riderOffset)},
        });
    }
    return root;
}

// Schema v2 separates solver-native geometry, presentation-only visual
// geometry, and human metadata. It is intentionally strict: unsupported modes
// and malformed native blocks fail the load and keep the last known-good spec.
bool parseSchemaV2(const json& root, VehicleSpec& spec)
{
    const json& physics = root["physics"];
    if (!physics.is_object())
        return false;
    const std::string mode = readString(physics, "mode", "");
    if (mode != "native")
        return false;
    if (!physics.contains("native") || !physics["native"].is_object())
        return false;
    const json& native = physics["native"];

    VehicleNativeGeometrySpec& ng = spec.nativeGeometry;
    ng.authored = true;
    ng.hitboxSizeM =
        readVec3(native, "hitboxSizeM", ng.hitboxSizeM);
    ng.hitboxOffsetM =
        readVec3(native, "hitboxOffsetM", ng.hitboxOffsetM);
    ng.frontAxleOffsetM =
        readVec3(native, "frontAxleOffsetM", ng.frontAxleOffsetM);
    ng.rearAxleOffsetM =
        readVec3(native, "rearAxleOffsetM", ng.rearAxleOffsetM);
    if (ng.hitboxSizeM.x <= 0.05f || ng.hitboxSizeM.y <= 0.05f ||
        ng.hitboxSizeM.z <= 0.05f)
        return false;
    ng.frontWheelRadiusM =
        readFloat(native, "frontWheelRadiusM", ng.frontWheelRadiusM, 0.01f, 2.0f);
    ng.rearWheelRadiusM =
        readFloat(native, "rearWheelRadiusM", ng.rearWheelRadiusM, 0.01f, 2.0f);
    ng.frontSuspensionRestM = readFloat(
        native, "frontSuspensionRestM", ng.frontSuspensionRestM, 0.01f, 3.0f);
    ng.rearSuspensionRestM = readFloat(
        native, "rearSuspensionRestM", ng.rearSuspensionRestM, 0.01f, 3.0f);
    const auto readCurve = [&native](const char* key, float* out,
                                     size_t count) {
        if (!native.contains(key) || !native[key].is_array() ||
            native[key].size() < count)
            return;
        for (size_t i = 0; i < count; ++i)
            out[i] = std::clamp(native[key][i].get<float>(), 0.0f, 90.0f);
    };
    readCurve("steerAngleCurveDeg", ng.steerAngleCurveDeg.data(), 6);
    readCurve("powerslideSteerCurveDeg",
              ng.powerslideSteerCurveDeg.data(), 2);
    ng.dodgeDeadzone =
        readFloat(native, "dodgeDeadzone", ng.dodgeDeadzone, 0.0f, 1.0f);
    ng.bodyId = static_cast<int>(readFloat(
        native, "bodyId", static_cast<float>(ng.bodyId), 0.0f, 10000.0f));
    ng.spawnZM = readFloat(native, "spawnZM", ng.spawnZM, 0.0f, 5.0f);
    ng.threeWheels = readBool(native, "threeWheels", ng.threeWheels);

    // Compatibility projection for MiMITA systems that still query the
    // template (render entity, seat/interaction, authoritative spawn). The
    // RocketGPU adapter reads nativeGeometry directly.
    spec.nativePhysicsOverride = true;
    spec.halfExtents = ng.hitboxSizeM * 0.5f;
    spec.collisionHalfExtents = ng.hitboxSizeM * 0.5f;
    spec.collisionCenter = ng.hitboxOffsetM;
    spec.centerOfMass = glm::vec3(0.0f);
    spec.massKg = 180.0f;
    spec.steerAngleCurveDeg = ng.steerAngleCurveDeg;
    spec.powerslideSteerCurveDeg = ng.powerslideSteerCurveDeg;
    spec.dodgeDeadzone = ng.dodgeDeadzone;
    spec.nativeBodyId = ng.bodyId;
    spec.nativeSpawnZM = ng.spawnZM;
    spec.threeWheels = ng.threeWheels;

    const json visual =
        root.contains("visual") && root["visual"].is_object()
            ? root["visual"] : json::object();
    spec.bodyTexture = readString(
        visual, "bodyTexture", spec.bodyTexture);
    spec.renderShell = readString(visual, "renderShell", "");
    spec.renderOffset = glm::clamp(
        readVec3(visual, "renderOffsetM", spec.renderOffset),
        glm::vec3(-10.0f), glm::vec3(10.0f));
    spec.renderRotationEuler = glm::clamp(
        readVec3(visual, "renderRotationEulerDeg",
                 spec.renderRotationEuler),
        glm::vec3(-3600.0f), glm::vec3(3600.0f));
    spec.renderScale = glm::clamp(
        readVec3(visual, "renderScale", spec.renderScale),
        glm::vec3(0.01f), glm::vec3(100.0f));
    spec.wheelTexture = readString(visual, "wheelTexture", "");
    spec.wheelSegments = static_cast<int>(
        readFloat(visual, "wheelSegments",
                  static_cast<float>(spec.wheelSegments), 3.0f, 64.0f));

    // Schema v2 currently authors native geometry and visual presentation.
    // Vehicles still need a valid seat contract for authoritative enter/exit.
    spec.seats.clear();
    spec.seats.push_back(
        VehicleSeatSpec{"driver", glm::vec3(0.0f, 0.0f, 0.10f), "sit",
                        glm::vec3(0.0f, 0.0f, 0.42f)});

    static const char* kNames[4] = {"FL", "FR", "RL", "RR"};
    spec.wheels.clear();
    spec.wheels.reserve(4);
    for (int i = 0; i < 4; ++i) {
        VehicleWheelSpec wheel;
        const bool front = i < 2;
        const bool left = (i % 2) == 0;
        const glm::vec3 axle =
            front ? ng.frontAxleOffsetM : ng.rearAxleOffsetM;
        wheel.hub = glm::vec3(axle.x, left ? -std::fabs(axle.y)
                                           : std::fabs(axle.y), axle.z);
        wheel.radius = front ? ng.frontWheelRadiusM : ng.rearWheelRadiusM;
        wheel.restLength = front ? ng.frontSuspensionRestM
                                 : ng.rearSuspensionRestM;
        wheel.width = 0.22f;
        wheel.steer = front;
        wheel.drive = true;
        wheel.brake = true;
        if (visual.contains("wheels") && visual["wheels"].is_object()) {
            const json& vw = visual["wheels"];
            if (vw.contains(kNames[i]) && vw[kNames[i]].is_object()) {
                const json& entry = vw[kNames[i]];
                if (entry.contains("visualHubM")) {
                    wheel.visualHub = readVec3(
                        entry, "visualHubM", wheel.hub);
                    wheel.hasVisualTransform = true;
                }
                if (entry.contains("visualRadiusM")) {
                    wheel.visualRadius = readFloat(
                        entry, "visualRadiusM", wheel.visualRadius,
                        0.02f, 2.0f);
                    wheel.hasVisualTransform = true;
                }
                if (entry.contains("visualWidthM")) {
                    wheel.visualWidth = readFloat(
                        entry, "visualWidthM", wheel.visualWidth,
                        0.02f, 1.5f);
                    wheel.hasVisualTransform = true;
                }
                if (entry.contains("texture")) {
                    wheel.hasTexture = true;
                    wheel.texture = readString(entry, "texture", "");
                }
            }
        }
        if (!wheel.hasVisualTransform) {
            wheel.visualHub = wheel.hub;
            wheel.visualRadius = wheel.radius;
            wheel.visualWidth = wheel.width;
        }
        spec.wheels.push_back(std::move(wheel));
    }
    return true;
}

} // namespace

VehicleConfigRegistry& VehicleConfigRegistry::instance()
{
    static VehicleConfigRegistry registry;
    return registry;
}

bool VehicleConfigRegistry::loadFile(const std::string& path,
                                     VehicleSpec& out) const
{
    std::ifstream file(path);
    if (!file.is_open())
        return false;

    const json root = parseJsonConfig(file);
    if (!root.is_object())
        return false;

    if (root.contains("physics") || root.contains("visual")) {
        VehicleSpec spec;
        if (!parseSchemaV2(root, spec)) {
            Debug::warn(Debug::Category::Physics,
                        "[VEHICLE CONFIG] invalid schema v2 %s; skipped\n",
                        path.c_str());
            return false;
        }
        spec.id = readString(root, "id", "");
        if (spec.id.empty()) {
            const std::filesystem::path filePath(path);
            spec.id = filePath.stem().string();
        }
        out = std::move(spec);
        return true;
    }

    VehicleSpec spec;
    spec.id = readString(root, "id", "");
    if (spec.id.empty())
    {
        const std::filesystem::path filePath(path);
        spec.id = filePath.stem().string();
    }
    spec.massKg = readFloat(root, "massKg", spec.massKg, 1.0f, 1.0e6f);
    spec.density = readFloat(root, "density", spec.density, 0.001f, 1.0e6f);
    spec.centerOfMass =
        readVec3(root, "centerOfMass", spec.centerOfMass);
    const float length = readFloat(root, "length", spec.halfExtents.x * 2.0f,
                                   0.2f, 30.0f);
    const float width = readFloat(root, "width", spec.halfExtents.y * 2.0f,
                                  0.2f, 10.0f);
    const float height = readFloat(root, "height", spec.halfExtents.z * 2.0f,
                                   0.2f, 10.0f);
    spec.halfExtents = glm::vec3(length, width, height) * 0.5f;
    // Collision extents default to the rendered body. Authors can make the
    // collision slab narrower/lower so the wheels are the lowest and widest
    // points and the car has no stable face to rest on.
    const float collisionLength = readFloat(
        root, "collisionLength", spec.halfExtents.x * 2.0f, 0.05f, 50.0f);
    const float collisionWidth = readFloat(
        root, "collisionWidth", spec.halfExtents.y * 2.0f, 0.05f, 50.0f);
    const float collisionHeight = readFloat(
        root, "collisionHeight", spec.halfExtents.z * 2.0f, 0.05f, 50.0f);
    spec.collisionHalfExtents =
        glm::vec3(collisionLength, collisionWidth, collisionHeight) * 0.5f;
    if (root.contains("collisionCenter") && root["collisionCenter"].is_array() &&
        root["collisionCenter"].size() == 3)
    {
        spec.collisionCenter = glm::vec3(
            root["collisionCenter"][0].get<float>(),
            root["collisionCenter"][1].get<float>(),
            root["collisionCenter"][2].get<float>());
    }
    spec.drag = readFloat(root, "drag", spec.drag, 0.0f, 10.0f);
    spec.downforce = readFloat(root, "downforce", spec.downforce, 0.0f, 10.0f);
    spec.bodyFriction = readFloat(root, "bodyFriction",
                                  spec.bodyFriction, 0.0f, 2.0f);
    spec.bodyWallFriction = readFloat(root, "bodyWallFriction",
                                      spec.bodyWallFriction, 0.0f, 2.0f);
    spec.bodyRestitution = readFloat(root, "bodyRestitution",
                                     spec.bodyRestitution, 0.0f, 2.0f);
    spec.reboundScale = readFloat(root, "reboundScale",
                                  spec.reboundScale, 0.0f, 5.0f);
    spec.coastDeceleration = readFloat(root, "coastDeceleration",
                                       spec.coastDeceleration, 0.0f, 50.0f);
    spec.coastSpinDamping = readFloat(root, "coastSpinDamping",
                                      spec.coastSpinDamping, 0.0f, 50.0f);
    if (root.contains("speedTargets") && root["speedTargets"].is_object())
    {
        const json& targets = root["speedTargets"];
        spec.targetZeroTo60Seconds = readFloat(
            targets, "zeroTo60KmhSeconds", 0.0f, 0.0f, 60.0f);
        spec.targetTopSpeedKmh = readFloat(
            targets, "topSpeedKmh", 0.0f, 0.0f, 5000.0f);
    }
    spec.linearDamping = readFloat(root, "linearDamping",
                                   spec.linearDamping, 0.0f, 20.0f);
    spec.angularDamping = readFloat(root, "angularDamping",
                                    spec.angularDamping, 0.0f, 50.0f);
    spec.maxAngularSpeed = readFloat(root, "maxAngularSpeed",
                                     spec.maxAngularSpeed, 0.0f, 100.0f);
    spec.sleepLinearThreshold = readFloat(
        root, "sleepLinearThreshold", spec.sleepLinearThreshold, 0.0f, 10.0f);
    spec.sleepAngularThreshold = readFloat(
        root, "sleepAngularThreshold", spec.sleepAngularThreshold, 0.0f,
        10.0f);
    spec.sleepRequiredTicks = static_cast<int>(readFloat(
        root, "sleepRequiredTicks", (float)spec.sleepRequiredTicks, 0.0f,
        1000.0f));
    spec.maxSuspensionForce = readFloat(root, "maxSuspensionForce",
                                        spec.maxSuspensionForce, 1.0f, 1.0e7f);
    spec.bumpStopStiffness = readFloat(root, "bumpStopStiffness",
                                       spec.bumpStopStiffness, 0.0f, 1.0e7f);
    spec.bumpStopDamping = readFloat(root, "bumpStopDamping",
                                     spec.bumpStopDamping, 0.0f, 1.0e6f);
    spec.antiRollForceScale = readFloat(root, "antiRollForceScale",
                                        spec.antiRollForceScale, 0.1f, 100.0f);
    spec.stabilityVerticalDamping = readFloat(
        root, "stabilityVerticalDamping", spec.stabilityVerticalDamping, 0.0f,
        100.0f);
    spec.stabilityAngularDamping = readFloat(
        root, "stabilityAngularDamping", spec.stabilityAngularDamping, 0.0f,
        100.0f);
    spec.idleSettleSpeed = readFloat(root, "idleSettleSpeed",
                                     spec.idleSettleSpeed, 0.0f, 50.0f);
    spec.idleSettleHorizontal = readFloat(
        root, "idleSettleHorizontal", spec.idleSettleHorizontal, 0.0f, 1.0f);
    spec.idleSettleVertical = readFloat(
        root, "idleSettleVertical", spec.idleSettleVertical, 0.0f, 1.0f);
    spec.idleSettleAngular = readFloat(
        root, "idleSettleAngular", spec.idleSettleAngular, 0.0f, 1.0f);
    spec.interactionRadius = readFloat(root, "interactionRadius",
                                       spec.interactionRadius, 1.0f, 50.0f);
    spec.bodyTexture = readString(root, "bodyTexture", spec.bodyTexture);
    spec.renderShell = readString(root, "renderShell", spec.renderShell);
    // R-RL-COLLISION-VISUAL-01: artist adjustments affect only the GLB shell.
    spec.renderOffset = glm::clamp(
        readVec3(root, "renderOffset", spec.renderOffset), glm::vec3(-10.0f),
        glm::vec3(10.0f));
    spec.renderRotationEuler = glm::clamp(
        readVec3(root, "renderRotationEuler", spec.renderRotationEuler),
        glm::vec3(-3600.0f), glm::vec3(3600.0f));
    spec.renderScale = glm::clamp(
        readVec3(root, "renderScale", spec.renderScale), glm::vec3(0.01f),
        glm::vec3(100.0f));
    spec.wheelTexture = readString(root, "wheelTexture", spec.wheelTexture);
    spec.nativePhysicsOverride =
        readBool(root, "nativePhysicsOverride", spec.nativePhysicsOverride);
    spec.dodgeDeadzone = readFloat(
        root, "dodgeDeadzone", spec.dodgeDeadzone, 0.0f, 1.0f);
    spec.nativeBodyId = static_cast<int>(
        readFloat(root, "nativeBodyId", (float)spec.nativeBodyId, 0.0f, 10000.0f));
    spec.nativeSpawnZM = readFloat(
        root, "nativeSpawnZM", spec.nativeSpawnZM, 0.0f, 5.0f);
    spec.threeWheels = readBool(root, "threeWheels", spec.threeWheels);
    const auto readCurve = [&root](const char* key, float* out, size_t count) {
        if (!root.contains(key) || !root[key].is_array() ||
            root[key].size() < count)
            return;
        for (size_t i = 0; i < count; ++i)
            out[i] = std::clamp(root[key][i].get<float>(), 0.0f, 90.0f);
    };
    readCurve("steerAngleCurveDeg", spec.steerAngleCurveDeg.data(), 6);
    readCurve("powerslideSteerCurveDeg",
              spec.powerslideSteerCurveDeg.data(), 2);
    spec.engineSound = readString(root, "engineSound", spec.engineSound);
    spec.wheelSegments = static_cast<int>(
        readFloat(root, "wheelSegments", (float)spec.wheelSegments, 8.0f,
                  64.0f));

    if (root.contains("wheels") && root["wheels"].is_array())
    {
        spec.wheels.clear();
        for (const json& wheel : root["wheels"])
        {
            if (wheel.is_object())
                spec.wheels.push_back(parseWheel(wheel));
        }
    }
    if (spec.wheels.size() < 2)
        return false;

    if (root.contains("tire") && root["tire"].is_object())
        spec.tire = parseTire(root["tire"]);
    if (root.contains("engine") && root["engine"].is_object())
        spec.engine = parseEngine(root["engine"]);
    if (root.contains("gearbox") && root["gearbox"].is_object())
        spec.gearbox = parseGearbox(root["gearbox"]);
    if (root.contains("differential") && root["differential"].is_object())
    {
        const json& diff = root["differential"];
        spec.differential.type =
            readString(diff, "type", spec.differential.type);
        spec.differential.frontRearSplit =
            readFloat(diff, "frontRearSplit", spec.differential.frontRearSplit,
                      0.0f, 1.0f);
        spec.differential.preloadTorque = readFloat(
            diff, "preloadTorque", spec.differential.preloadTorque, 0.0f,
            1.0e5f);
        spec.differential.powerLock = readFloat(
            diff, "powerLock", spec.differential.powerLock, 0.0f, 1.0f);
        spec.differential.coastLock = readFloat(
            diff, "coastLock", spec.differential.coastLock, 0.0f, 1.0f);
        spec.differential.lockStrength = readFloat(
            diff, "lockStrength", spec.differential.lockStrength, 0.0f, 1.0f);
        spec.differential.biasRatio = readFloat(
            diff, "biasRatio", spec.differential.biasRatio, 1.0f, 10.0f);
    }
    if (root.contains("steering") && root["steering"].is_object())
    {
        const json& steering = root["steering"];
        spec.steering.maxAngleDeg =
            readFloat(steering, "maxAngleDeg", spec.steering.maxAngleDeg,
                      1.0f, 80.0f);
        spec.steering.speedFalloff =
            readFloat(steering, "speedFalloff", spec.steering.speedFalloff,
                      0.0f, 2.0f);
        spec.steering.returnRate =
            readFloat(steering, "returnRate", spec.steering.returnRate,
                      0.0f, 20.0f);
        spec.steering.directionSign = readFloat(
            steering, "directionSign", spec.steering.directionSign, -1.0f,
            1.0f);
        spec.steering.ackermann = readFloat(
            steering, "ackermann", spec.steering.ackermann, 0.0f, 1.0f);
    }
    if (root.contains("brakes") && root["brakes"].is_object())
    {
        const json& brakes = root["brakes"];
        spec.brakes.maxTorque =
            readFloat(brakes, "maxTorque", spec.brakes.maxTorque,
                      0.0f, 100000.0f);
        spec.brakes.handbrakeTorque =
            readFloat(brakes, "handbrakeTorque", spec.brakes.handbrakeTorque,
                      0.0f, 100000.0f);
        spec.brakes.handbrakeGripScale = readFloat(
            brakes, "handbrakeGripScale", spec.brakes.handbrakeGripScale,
            0.0f, 1.0f);
    }
    if (root.contains("seats") && root["seats"].is_array())
    {
        spec.seats.clear();
        for (const json& seat : root["seats"])
        {
            if (!seat.is_object())
                continue;
            VehicleSeatSpec seatSpec;
            seatSpec.name = readString(seat, "name", "seat");
            seatSpec.anchor = readVec3(seat, "anchor", seatSpec.anchor);
            seatSpec.pose = readString(seat, "pose", seatSpec.pose);
            seatSpec.riderOffset =
                readVec3(seat, "riderOffset", seatSpec.riderOffset);
            spec.seats.push_back(seatSpec);
        }
    }
    if (spec.seats.empty())
    {
        spec.seats.push_back(VehicleSeatSpec{"driver",
                                             glm::vec3(-0.38f, 0.0f, 0.1f),
                                             "sit"});
        spec.seats.push_back(VehicleSeatSpec{"passenger",
                                             glm::vec3(0.38f, 0.0f, 0.1f),
                                             "sit"});
    }

    out = std::move(spec);
    return true;
}

bool VehicleConfigRegistry::loadDirectory(const std::string& directory)
{
    mDirectory = directory;
    std::unordered_map<std::string, VehicleSpec> specs;
    std::unordered_map<std::string, std::string> specPaths;
    std::unordered_map<std::string, int64_t> times;

    std::error_code ec;
    if (!std::filesystem::is_directory(directory, ec))
    {
        Debug::warn(Debug::Category::Physics,
                    "[VEHICLE CONFIG] missing directory %s\n",
                    directory.c_str());
        mSpecs.clear();
        mSpecPaths.clear();
        mFileTimes.clear();
        ++mRevision;
        return false;
    }

    for (const auto& entry :
         std::filesystem::directory_iterator(directory, ec))
    {
        if (ec || !entry.is_regular_file())
            continue;
        if (entry.path().extension() != ".json")
            continue;
        VehicleSpec spec;
        if (!loadFile(entry.path().string(), spec))
        {
            Debug::warn(Debug::Category::Physics,
                        "[VEHICLE CONFIG] invalid %s; skipped\n",
                        entry.path().string().c_str());
            continue;
        }
        times[entry.path().string()] = modifiedTime(entry.path().string());
        specPaths[spec.id] = entry.path().string();
        specs[spec.id] = std::move(spec);
    }

    mSpecs = std::move(specs);
    mSpecPaths = std::move(specPaths);
    mFileTimes = std::move(times);
    ++mRevision;
    Debug::log(Debug::Category::Physics,
               "[VEHICLE CONFIG] loaded %zu templates from %s\n",
               mSpecs.size(), directory.c_str());
    return !mSpecs.empty();
}

bool VehicleConfigRegistry::pollReload()
{
    std::error_code ec;
    if (!std::filesystem::is_directory(mDirectory, ec))
        return false;

    bool changed = false;
    std::set<std::string> seen;
    for (const auto& entry :
         std::filesystem::directory_iterator(mDirectory, ec))
    {
        if (ec || !entry.is_regular_file())
            continue;
        if (entry.path().extension() != ".json")
            continue;
        const std::string path = entry.path().string();
        seen.insert(path);
        const int64_t time = modifiedTime(path);
        auto it = mFileTimes.find(path);
        if (it == mFileTimes.end() || it->second != time)
            changed = true;
    }
    if (seen.size() != mFileTimes.size())
        changed = true;
    if (changed)
        return loadDirectory(mDirectory);
    return false;
}

const VehicleSpec* VehicleConfigRegistry::find(const std::string& id) const
{
    auto it = mSpecs.find(id);
    return it != mSpecs.end() ? &it->second : nullptr;
}

VehicleSpec* VehicleConfigRegistry::findMutable(const std::string& id)
{
    auto it = mSpecs.find(id);
    return it != mSpecs.end() ? &it->second : nullptr;
}

bool VehicleConfigRegistry::saveTemplate(const std::string& id,
                                         std::string* error)
{
    const VehicleSpec* spec = find(id);
    const auto pathIt = mSpecPaths.find(id);
    if (!spec || pathIt == mSpecPaths.end())
    {
        if (error) *error = "template not loaded";
        return false;
    }

    json root = json::object();
    std::ifstream existing(pathIt->second);
    if (existing.is_open())
    {
        try
        {
            const json parsed = parseJsonConfig(existing);
            if (parsed.is_object())
                root = parsed;
        }
        catch (const std::exception&)
        {
            // Keep the current file content recoverable through the normal
            // map/vehicle backup path; writing a valid template is better than
            // leaving a half-edited file.
        }
    }

    if (root.contains("physics") && root["physics"].is_object() &&
        root["physics"].contains("native") &&
        root["physics"]["native"].is_object() &&
        spec->nativeGeometry.authored) {
        // Preserve schema v2 structure/comments' keys and manual visual
        // blocks; only update the values the authoring tool changed.
        const VehicleNativeGeometrySpec& ng = spec->nativeGeometry;
        json& native = root["physics"]["native"];
        native["hitboxSizeM"] = vec3Json(ng.hitboxSizeM);
        native["hitboxOffsetM"] = vec3Json(ng.hitboxOffsetM);
        native["frontAxleOffsetM"] = vec3Json(ng.frontAxleOffsetM);
        native["rearAxleOffsetM"] = vec3Json(ng.rearAxleOffsetM);
        native["frontWheelRadiusM"] = ng.frontWheelRadiusM;
        native["rearWheelRadiusM"] = ng.rearWheelRadiusM;
        native["frontSuspensionRestM"] = ng.frontSuspensionRestM;
        native["rearSuspensionRestM"] = ng.rearSuspensionRestM;
        native["dodgeDeadzone"] = ng.dodgeDeadzone;
        native["bodyId"] = ng.bodyId;
        native["spawnZM"] = ng.spawnZM;
        native["threeWheels"] = ng.threeWheels;
        if (root.contains("visual") && root["visual"].is_object()) {
            json& visual = root["visual"];
            visual["bodyTexture"] = spec->bodyTexture;
            visual["renderShell"] = spec->renderShell;
            visual["renderOffsetM"] = vec3Json(spec->renderOffset);
            visual["renderRotationEulerDeg"] =
                vec3Json(spec->renderRotationEuler);
            visual["renderScale"] = vec3Json(spec->renderScale);
            visual["wheelTexture"] = spec->wheelTexture;
            visual["wheelSegments"] = spec->wheelSegments;
        }
    } else {
        const json serialized = vehicleSpecJson(*spec);
        for (auto it = serialized.begin(); it != serialized.end(); ++it)
            root[it.key()] = it.value();
    }

    std::ofstream out(pathIt->second, std::ios::trunc);
    if (!out.is_open())
    {
        if (error) *error = "could not open template file";
        return false;
    }
    out << root.dump(2) << "\n";
    if (!out.good())
    {
        if (error) *error = "could not write template file";
        return false;
    }

    mFileTimes[pathIt->second] = modifiedTime(pathIt->second);
    ++mRevision;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.config.saved", id, "vehicle template saved from authoring",
        0, nlohmann::json{{"template", id}, {"path", pathIt->second}},
        __FILE__, __LINE__, __func__);
    Debug::log(Debug::Category::Physics,
               "[VEHICLE CONFIG] saved template %s path=%s\n",
               id.c_str(), pathIt->second.c_str());
    return true;
}

std::vector<std::string> VehicleConfigRegistry::ids() const
{
    std::vector<std::string> out;
    out.reserve(mSpecs.size());
    for (const auto& pair : mSpecs)
        out.push_back(pair.first);
    std::sort(out.begin(), out.end());
    return out;
}
