// 2026-10-27

#include "vehicles/vehicle-render.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "camera.h"
#include "debug/debug-visuals.h"
#include "debug/jitter-probe.h"
#include "debug/structured-log.h"
#include "gamemode/map-config.h"
#include "physics/physical-entity.h"
#include "render/procedural-cylinder.h"
#include "rl_physics/rl_simulation.h"
#include "vehicles/rocketsim-backend.h"
#include "vehicles/vehicle-boost-pads.h"
#include "vehicles/vehicle-config.h"
#include "vehicles/vehicle-system.h"
#include "world/texture-store.h"
#include "utils/json-comments.h"

namespace {

glm::vec3 safeNormalize(const glm::vec3& value, const glm::vec3& fallback)
{
    const float lengthSq = glm::dot(value, value);
    return lengthSq > 1e-8f ? value / std::sqrt(lengthSq) : fallback;
}

bool sVehiclePhysicsDebug = false;

// One canonical persisted owner for the Rocket League vehicle/ball debug
// overlay. Presentation-only; edits reload live and invalid edits keep the
// last known-good style.
struct VehicleDebugStyle {
    bool enabled = false;
    glm::vec4 hitboxColor{1.0f, 0.82f, 0.05f, 0.98f};
    glm::vec4 rayColor{0.0f, 1.0f, 1.0f, 1.0f};
    float rayThicknessM = 0.025f;
    float originSphereM = 0.035f;
    float arrowSizeM = 0.065f;
    uint64_t revision = 0;
};

VehicleDebugStyle& vehicleDebugStyleState()
{
    static VehicleDebugStyle style;
    static std::filesystem::file_time_type lastWrite{};
    static bool loaded = false;
    static uint64_t revision = 0;
    constexpr const char* kPath =
        "config/debug/rocket-league-debug.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (loaded && (ec || writeTime == lastWrite))
        return style;
    loaded = true;
    lastWrite = writeTime;
    const VehicleDebugStyle previous = style;
    const bool hadValid = style.revision != 0;
    VehicleDebugStyle next{};
    bool valid = false;
    std::ifstream file(kPath);
    if (file.is_open()) {
        try {
            const nlohmann::json root = parseJsonConfig(file);
            if (root.is_object()) {
                next.enabled = root.value("enabled", next.enabled);
                const auto color = [&root](const char* key,
                                           const glm::vec4& fallback) {
                    if (!root.contains(key) || !root[key].is_array() ||
                        root[key].size() < 3)
                        return fallback;
                    const auto& a = root[key];
                    return glm::vec4(
                        std::clamp(a[0].get<float>(), 0.0f, 1.0f),
                        std::clamp(a[1].get<float>(), 0.0f, 1.0f),
                        std::clamp(a[2].get<float>(), 0.0f, 1.0f),
                        a.size() > 3
                            ? std::clamp(a[3].get<float>(), 0.0f, 1.0f)
                            : fallback.a);
                };
                next.hitboxColor = color("hitboxColor", next.hitboxColor);
                next.rayColor = color("rayColor", next.rayColor);
                const auto bounded = [&root](const char* key, float fallback,
                                             float lo, float hi) {
                    const float value = root.value(key, fallback);
                    return std::isfinite(value)
                        ? std::clamp(value, lo, hi) : fallback;
                };
                next.rayThicknessM = bounded(
                    "rayThicknessM", next.rayThicknessM, 0.002f, 0.25f);
                next.originSphereM = bounded(
                    "originSphereM", next.originSphereM, 0.0f, 0.25f);
                next.arrowSizeM = bounded(
                    "arrowSizeM", next.arrowSizeM, 0.01f, 0.5f);
                next.revision = ++revision;
                valid = true;
            }
        } catch (...) {
        }
    }
    if (valid) style = next;
    else if (hadValid) style = previous;
    return style;
}

void persistVehicleDebugEnabled(bool enabled)
{
    const VehicleDebugStyle& style = vehicleDebugStyleState();
    nlohmann::json root;
    root["enabled"] = enabled;
    root["hitboxColor"] = {style.hitboxColor.r, style.hitboxColor.g,
                           style.hitboxColor.b, style.hitboxColor.a};
    root["rayColor"] = {style.rayColor.r, style.rayColor.g,
                        style.rayColor.b, style.rayColor.a};
    root["rayThicknessM"] = style.rayThicknessM;
    root["originSphereM"] = style.originSphereM;
    root["arrowSizeM"] = style.arrowSizeM;
    std::error_code ec;
    std::filesystem::create_directories("config/debug", ec);
    std::ofstream out("config/debug/rocket-league-debug.json");
    if (out.is_open()) out << root.dump(2) << '\n';
}

struct WheelTextureResolution {
    std::string requested;
    std::string resolved;
    unsigned int handle = 0;
    std::string status = "untextured";
};

// Per-wheel live texture resolution. Empty is an explicit untextured wheel;
// an invalid replacement keeps the last valid image for that wheel and logs
// the failure rather than silently selecting another asset.
WheelTextureResolution resolveWheelTexture(uint32_t vehicleId, int wheelIndex,
                                           const std::string& requested)
{
    struct Cached {
        std::string requested;
        std::string resolved;
        unsigned int handle = 0;
        std::string status;
    };
    static std::unordered_map<uint64_t, Cached> cache;
    static const char* kNames[4] = {"FL", "FR", "RL", "RR"};
    const uint64_t key =
        (static_cast<uint64_t>(vehicleId) << 8) |
        static_cast<uint64_t>(wheelIndex & 0xff);
    Cached& entry = cache[key];
    const auto log = [&](const std::string& status,
                         const std::string& resolved,
                         unsigned int handle) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "vehicle.wheel.texture", std::to_string(vehicleId),
            "wheel texture resolution changed", 0,
            {{"vehicle_id", vehicleId},
             {"wheel", wheelIndex >= 0 && wheelIndex < 4
                           ? kNames[wheelIndex] : "?"},
             {"requested_path", requested},
             {"resolved_path", resolved},
             {"texture_handle", handle},
             {"status", status}},
            __FILE__, __LINE__, __func__);
    };

    if (requested.empty()) {
        if (entry.requested != requested || entry.status != "untextured") {
            entry = Cached{requested, "", 0, "untextured"};
            log(entry.status, entry.resolved, entry.handle);
        }
        return {requested, entry.resolved, entry.handle, entry.status};
    }

    std::error_code ec;
    const bool exists = std::filesystem::is_regular_file(requested, ec);
    if (exists) {
        if (entry.requested != requested || entry.status != "valid") {
            const unsigned int texture = gTextures.getPath(requested);
            if (texture != 0) {
                entry = Cached{requested, requested, texture, "valid"};
            } else {
                entry.requested = requested;
                entry.status = "load_failed";
            }
            log(entry.status, entry.resolved, entry.handle);
        }
        return {requested, entry.resolved, entry.handle, entry.status};
    }

    const bool hadValid = !entry.resolved.empty() && entry.handle != 0;
    const std::string status =
        hadValid ? "invalid_kept_last_valid" : "invalid_untextured";
    if (entry.requested != requested || entry.status != status) {
        entry.requested = requested;
        entry.status = status;
        log(status, entry.resolved, entry.handle);
    }
    return {requested,
            hadValid ? entry.resolved : std::string{},
            hadValid ? entry.handle : 0u,
            status};
}

void drawDebugCircle(const Camera& camera, const glm::vec3& center,
                     const glm::vec3& axisA, const glm::vec3& axisB,
                     float radius, const glm::vec4& color, int segments = 16)
{
    glm::vec3 previous =
        center + axisA * radius;
    for (int i = 1; i <= segments; ++i)
    {
        const float angle =
            6.2831853f * static_cast<float>(i) / static_cast<float>(segments);
        const glm::vec3 point =
            center + (axisA * std::cos(angle) + axisB * std::sin(angle)) * radius;
        DebugVis::drawDiagnosticLine(camera, previous, point, color);
        previous = point;
    }
}

void drawDebugChassisBox(const Camera& camera,
                         const glm::vec3& localCenter,
                         const glm::vec3& localSize,
                         const glm::mat4& renderTransform)
{
    const glm::quat rotation =
        glm::normalize(glm::quat_cast(glm::mat3(renderTransform)));
    // Explicit effective native geometry. Never derive the gold hitbox from
    // MiMITA template triangles or wheel collision spheres.
    const glm::vec3 h = 0.5f * localSize;
    // Same interpolated pose as the wheel overlay: a raw 120 Hz box next to
    // interpolated rays disagreed by one tick.
    const glm::vec3 center =
        glm::vec3(renderTransform[3]) + rotation * localCenter;
    glm::vec3 corners[8];
    int index = 0;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                corners[index++] =
                    center + rotation * glm::vec3(h.x * sx, h.y * sy, h.z * sz);
    static const int edges[12][2] = {
        {0, 1}, {0, 2}, {0, 4}, {1, 3}, {1, 5}, {2, 3},
        {2, 6}, {3, 7}, {4, 5}, {4, 6}, {5, 7}, {6, 7}};
    const glm::vec4 color = vehicleDebugStyleState().hitboxColor;
    for (const auto& edge : edges)
        DebugVis::drawDiagnosticLine(
            camera, corners[edge[0]], corners[edge[1]], color);
}

void drawArrowHead(const Camera& camera, const glm::vec3& tip,
                   const glm::vec3& direction, float size,
                   const glm::vec4& color)
{
    const glm::vec3 d = safeNormalize(direction, glm::vec3(0.0f, 0.0f, -1.0f));
    const glm::vec3 hint =
        std::fabs(d.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f)
                              : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 side = safeNormalize(glm::cross(d, hint),
                                         glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 other = safeNormalize(glm::cross(d, side),
                                          glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 base = tip - d * size;
    const float spread = size * 0.5f;
    DebugVis::drawDiagnosticLine(camera, tip, base + side * spread, color);
    DebugVis::drawDiagnosticLine(camera, tip, base - side * spread, color);
    DebugVis::drawDiagnosticLine(camera, tip, base + other * spread, color);
    DebugVis::drawDiagnosticLine(camera, tip, base - other * spread, color);
}

// Misses use a dashed shaft so a query limit can never read as a contact.
void drawDashedLine(const Camera& camera, const glm::vec3& a,
                    const glm::vec3& b, const glm::vec4& color, int dashes = 7)
{
    for (int i = 0; i < dashes; ++i)
    {
        const float t0 = static_cast<float>(i) / static_cast<float>(dashes);
        const float t1 = t0 + 0.55f / static_cast<float>(dashes);
        DebugVis::drawDiagnosticLine(camera, glm::mix(a, b, t0),
                                     glm::mix(a, b, t1), color);
    }
}

// Bounded 1 Hz evidence for "the local car is invisible". The render path is
// the only place that knows both the chassis entity state and the camera pose,
// so this sample names the exact skip (disabled entity, missing triangles,
// wrong pose, or a first-person camera inside the box) instead of guessing.
void logLocalVehicleRender(const Camera& camera, const VehicleState& state,
                           const PhysicalEntity* entity)
{
    static double sLastLogMs = 0.0;
    const double nowMs =
        (double)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count();
    if (nowMs - sLastLogMs < 1000.0)
        return;
    sLastLogMs = nowMs;

    if (!entity)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "vehicle.render.local", std::to_string(state.id),
            "local seated car has no chassis entity in the render path", 0,
            {{"entity_found", false},
             {"third_person", camera.thirdPerson},
             {"camera_position", {camera.pos.x, camera.pos.y, camera.pos.z}}},
            __FILE__, __LINE__, __func__);
        return;
    }

    const glm::vec3 renderPosition =
        glm::vec3(physicalEntityRenderTransform(*entity)[3]);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        "vehicle.render.local", std::to_string(state.id),
        "local seated car visibility sample", 0,
        {{"entity_found", true},
         {"render_enabled", entity->renderEnabled},
         {"presentation_enabled", state.presentationEnabled},
         {"render_model", entity->renderModel},
         {"shape", static_cast<int>(entity->shape)},
         {"half_extents",
          {entity->halfExtents.x, entity->halfExtents.y, entity->halfExtents.z}},
         {"local_triangles", entity->localTriangles.size()},
         {"third_person", camera.thirdPerson},
         {"render_position",
          {renderPosition.x, renderPosition.y, renderPosition.z}},
         {"camera_position", {camera.pos.x, camera.pos.y, camera.pos.z}},
         {"camera_distance_m", glm::length(renderPosition - camera.pos)}},
        __FILE__, __LINE__, __func__);
}

} // namespace

void drawVehicleWheels(const Camera& camera)
{
    sVehiclePhysicsDebug = vehicleDebugStyleState().enabled;
    VehicleSystem& vehicles = VehicleSystem::instance();
    for (const VehicleState& state : vehicles.vehicles())
    {
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(state.templateId);
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);

        if (state.id == vehicles.localVehicleId())
            logLocalVehicleRender(camera, state, entity);

        if (!spec || !entity)
            continue;

        // Effective native geometry comes from the CarConfig actually applied
        // to the solver. Only when the native solver has not created the car
        // yet do we fall back to the configured template, and the label below
        // says so explicitly.
        rl_physics::NativeCarConfig appliedNative;
        uint64_t appliedNativeRevision = 0;
        const bool hasAppliedNative =
            RocketSimBackend::instance().appliedNativeCarConfig(
                state.id, appliedNative, appliedNativeRevision);
        glm::vec3 newSize = hasAppliedNative
            ? glm::vec3(appliedNative.hitboxSizeM.x,
                        appliedNative.hitboxSizeM.y,
                        appliedNative.hitboxSizeM.z)
            : glm::vec3(
                  spec->collisionHalfExtents.x > 0.0f
                      ? spec->collisionHalfExtents.x * 2.0f
                      : spec->halfExtents.x * 2.0f,
                  spec->collisionHalfExtents.y > 0.0f
                      ? spec->collisionHalfExtents.y * 2.0f
                      : spec->halfExtents.y * 2.0f,
                  spec->collisionHalfExtents.z > 0.0f
                      ? spec->collisionHalfExtents.z * 2.0f
                      : spec->halfExtents.z * 2.0f);
        glm::vec3 newCenter = hasAppliedNative
            ? glm::vec3(appliedNative.hitboxOffsetM.x,
                        appliedNative.hitboxOffsetM.y,
                        appliedNative.hitboxOffsetM.z)
            : spec->collisionCenter;
        glm::vec3 newHubs[4]{};
        float newRadii[4]{};
        for (int w = 0; w < 4; ++w) {
            if (hasAppliedNative) {
                const bool front = w < 2;
                const bool left = (w % 2) == 0;
                const rl_physics::Vec3& axle = front
                    ? appliedNative.frontWheelsOffsetM
                    : appliedNative.backWheelsOffsetM;
                newHubs[w] = glm::vec3(
                    axle.x, left ? -std::fabs(axle.y) : std::fabs(axle.y),
                    appliedNative.hitboxOffsetM.z);
                newRadii[w] = front ? appliedNative.frontWheelRadiusM
                                    : appliedNative.backWheelRadiusM;
            } else if (w < static_cast<int>(spec->wheels.size())) {
                newHubs[w] = spec->wheels[w].hub;
                newRadii[w] = spec->wheels[w].radius;
            }
        }

        struct InspectorCache {
            bool initialized = false;
            glm::vec3 size{0.0f};
            glm::vec3 center{0.0f};
            glm::vec3 hub[4]{};
            float radius[4]{};
            double flashUntil = 0.0;
            std::string change;
        };
        static std::unordered_map<uint32_t, InspectorCache> sInspectors;
        InspectorCache& sInspector = sInspectors[state.id];
        const auto nowSec = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (!sInspector.initialized) {
            sInspector = InspectorCache{};
            sInspector.initialized = true;
            sInspector.size = newSize;
            sInspector.center = newCenter;
            for (int w = 0; w < 4; ++w) {
                sInspector.hub[w] = newHubs[w];
                sInspector.radius[w] = newRadii[w];
            }
        }
        {
            char diff[256] = {};
            if (glm::distance(newSize, sInspector.size) > 1e-4f) {
                std::snprintf(diff, sizeof(diff),
                    "native hitbox %.3f,%.3f,%.3f -> %.3f,%.3f,%.3f",
                    sInspector.size.x, sInspector.size.y, sInspector.size.z,
                    newSize.x, newSize.y, newSize.z);
                sInspector.size = newSize;
            } else if (glm::distance(newCenter, sInspector.center) > 1e-4f) {
                const glm::vec3 old = sInspector.center;
                sInspector.center = newCenter;
                std::snprintf(diff, sizeof(diff),
                    "native hitbox offset %.3f,%.3f,%.3f -> %.3f,%.3f,%.3f",
                    old.x, old.y, old.z, sInspector.center.x,
                    sInspector.center.y, sInspector.center.z);
            } else {
                for (int w = 0; w < 4; ++w) {
                    if (glm::distance(newHubs[w], sInspector.hub[w]) > 1e-4f) {
                        const glm::vec3 old = sInspector.hub[w];
                        sInspector.hub[w] = newHubs[w];
                        std::snprintf(diff, sizeof(diff),
                            "native wheel %d axle %.3f,%.3f,%.3f -> %.3f,%.3f,%.3f",
                            w, old.x, old.y, old.z, sInspector.hub[w].x,
                            sInspector.hub[w].y, sInspector.hub[w].z);
                        break;
                    }
                    if (std::fabs(newRadii[w] - sInspector.radius[w]) > 1e-4f) {
                        const float old = sInspector.radius[w];
                        sInspector.radius[w] = newRadii[w];
                        std::snprintf(diff, sizeof(diff),
                            "native wheel %d radius %.3f -> %.3f", w, old,
                            sInspector.radius[w]);
                        break;
                    }
                }
            }
            if (diff[0] != '\0') {
                sInspector.change = diff;
                sInspector.flashUntil = nowSec + 2.5;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "vehicle.native_geometry.changed", std::to_string(state.id),
                    "effective native geometry changed; overlay updated", 0,
                    {{"vehicle_id", state.id},
                     {"effective_source",
                      hasAppliedNative ? "native_applied" : "template_unapplied"},
                     {"applied_revision", appliedNativeRevision},
                     {"change", sInspector.change},
                     {"hitbox_size", {newSize.x, newSize.y, newSize.z}},
                     {"hitbox_offset",
                      {newCenter.x, newCenter.y, newCenter.z}}},
                    __FILE__, __LINE__, __func__);
            }
        }

        // Same presentation pose as the car body: the wheels were drawn from the
        // raw 120 Hz transform while the body interpolated, so they visibly
        // led/jittered by one tick.
        const glm::mat4 renderTransform =
            physicalEntityRenderTransform(*entity);
        if (state.id == vehicles.localVehicleId())
            JitterProbe::sampleVehiclePose(
                state.id, glm::vec3(renderTransform[3]),
                glm::vec3(entity->transform[3]));
        const glm::quat chassisRotation =
            glm::normalize(glm::quat_cast(glm::mat3(renderTransform)));

        // Bounded layer trace for jitter diagnosis: records the authoritative
        // physics tick and render frame independently across solver, entity,
        // render, wheel, and camera transforms. Enabled only by env var.
        const bool traceLayers =
            state.id == vehicles.localVehicleId() &&
            std::getenv("MIMITA_RL_LAYER_TRACE") != nullptr;
        glm::vec3 traceWheelHub[4] = {};
        glm::vec3 traceWheelCenter[4] = {};
        float traceWheelRadius[4] = {};
        bool traceWheelHit[4] = {};

        // 2026-12-06: draw all three contact rays and the scaled wheel envelope;
        // the debug chassis box below is the actual collision AABB.
        for (size_t i = 0; i < spec->wheels.size() &&
                           i < state.wheels.size();
             ++i)
        {
            const VehicleWheelSpec& wheelSpec = spec->wheels[i];
            const VehicleWheelState& wheel = state.wheels[i];
            const float visualRadius =
                (wheelSpec.hasVisualTransform && wheelSpec.visualRadius > 0.0f)
                    ? wheelSpec.visualRadius
                    : (wheel.contactRadius > 0.001f ? wheel.contactRadius
                                                    : wheelSpec.radius);
            const float visualWidth =
                (wheelSpec.hasVisualTransform && wheelSpec.visualWidth > 0.0f)
                    ? wheelSpec.visualWidth
                    : (wheel.contactWidth > 0.001f ? wheel.contactWidth
                                                   : wheelSpec.width);
            const TexturedCylinderMesh& mesh = getTexturedCylinderMesh(
                visualRadius, visualWidth,
                std::max(spec->wheelSegments, 8));
            const std::string requestedTexture = wheelSpec.hasTexture
                ? wheelSpec.texture : spec->wheelTexture;
            const WheelTextureResolution textureResolution =
                resolveWheelTexture(state.id, static_cast<int>(i),
                                    requestedTexture);
            const unsigned int texture = textureResolution.handle;

            const glm::vec3 localHub = wheelSpec.hasVisualTransform
                ? wheelSpec.visualHub : wheelSpec.hub;
            const glm::vec3 hub = glm::vec3(
                renderTransform * glm::vec4(localHub, 1.0f));
            const glm::vec3 suspensionAxis = safeNormalize(
                chassisRotation * wheelSpec.suspensionAxis,
                glm::vec3(0.0f, 0.0f, -1.0f));
            float suspensionLength = wheelSpec.restLength;
            if (wheel.nativeGeometryResolved) {
                // Vehicle-system resolved this from the effective native
                // CarConfig (published rest - 12 uu, 14.5 uu travel) plus a
                // world ray query. It is already the dropped distance along
                // the native wheel ray; never re-interpret it as the published
                // rest value here.
                suspensionLength = wheel.suspensionLength;
            } else if (wheel.rayHit) {
                suspensionLength = std::clamp(wheel.suspensionLength,
                                              -wheelSpec.travel,
                                              wheelSpec.restLength);
            }
            const glm::vec3 center =
                hub + suspensionAxis * suspensionLength;
            if (traceLayers && i < 4) {
                traceWheelHub[i] = hub;
                traceWheelCenter[i] = center;
                traceWheelRadius[i] = visualRadius;
                traceWheelHit[i] = wheel.rayHit;
            }

            // Visual-vs-collider truth: the drawn wheel centre must sit one
            // collision radius above the ray contact. A sample away from that
            // is the "wheels above the car / inside the wall" bug.
            if (state.id == vehicles.localVehicleId())
            {
                static auto sLastVisualLog = std::chrono::steady_clock::now();
                const auto now = std::chrono::steady_clock::now();
                const glm::vec3 visualMinusContact =
                    wheel.rayHit ? center - wheel.contactPoint
                                 : glm::vec3(0.0f);
                const float visualSurfaceClearance =
                    wheel.rayHit
                        ? glm::dot(visualMinusContact, wheel.contactNormal) -
                              visualRadius
                        : 0.0f;
                if (std::chrono::duration<double>(now - sLastVisualLog)
                        .count() >= 1.0)
                {
                    sLastVisualLog = now;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.wheel.visual", std::to_string(state.id),
                        "visual wheel centre vs ray contact", 0,
                        {{"vehicle_id", state.id},
                         {"wheel_index", static_cast<int>(i)},
                         {"hub", {hub.x, hub.y, hub.z}},
                         {"ray_origin", {hub.x, hub.y, hub.z}},
                         {"ray_direction",
                          {suspensionAxis.x, suspensionAxis.y,
                           suspensionAxis.z}},
                         {"rest_length_m", wheelSpec.restLength},
                         {"travel_m", wheelSpec.travel},
                         {"collision_radius_m", visualRadius},
                         {"visual_radius_m", visualRadius},
                         {"wheel_width_m", visualWidth},
                         {"contact_ray_count",
                          VehicleWheelState::kContactRayCount},
                         {"contact_ray_hits",
                          {wheel.raySampleHit[0], wheel.raySampleHit[1],
                           wheel.raySampleHit[2]}},
                         {"suspension_length_m", suspensionLength},
                         {"ray_hit", wheel.rayHit},
                         {"contact_point",
                          {wheel.contactPoint.x, wheel.contactPoint.y,
                           wheel.contactPoint.z}},
                         {"visual_center",
                          {center.x, center.y, center.z}},
                         {"visual_minus_contact",
                          {visualMinusContact.x, visualMinusContact.y,
                           visualMinusContact.z}},
                         {"visual_center_distance_m",
                          wheel.rayHit ? glm::length(visualMinusContact)
                                       : 0.0f},
                         {"visual_clearance_m", visualSurfaceClearance},
                         {"chassis_half_extents",
                          {entity->halfExtents.x, entity->halfExtents.y,
                           entity->halfExtents.z}}},
                        __FILE__, __LINE__, __func__);
                }
            }

            const glm::vec3 spinAxis = safeNormalize(
                wheelSpec.spinAxis, glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::vec3 steerAxis = safeNormalize(
                wheelSpec.steerAxis, glm::vec3(0.0f, 0.0f, 1.0f));

            const glm::quat align =
                glm::rotation(glm::vec3(0.0f, 0.0f, 1.0f), spinAxis);
            const glm::quat steer =
                glm::angleAxis(wheel.steerAngle, steerAxis);
            const glm::quat camber = glm::angleAxis(
                glm::radians(wheelSpec.camberDeg), glm::vec3(1.0f, 0.0f, 0.0f));
            const glm::quat caster = glm::angleAxis(
                glm::radians(wheelSpec.casterDeg), glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::quat spin =
                glm::angleAxis(wheel.spinAngle, glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::quat rotation =
                chassisRotation * steer * caster * camber * align * spin;

            const glm::mat4 model =
                glm::translate(glm::mat4(1.0f), center) *
                glm::mat4_cast(rotation);
            drawTexturedCylinder(camera, model, mesh, texture,
                                 glm::vec3(0.55f, 0.55f, 0.58f),
                                 sVehiclePhysicsDebug ? 0.12f : 1.0f);

            if (sVehiclePhysicsDebug)
            {
                // R-RL-COLLISION-VISUAL-01: every sample is drawn from its own
                // stored origin along the exact physics direction. A hit arrow
                // ends at the recorded hit point; a miss is dashed, ends at the
                // query limit, and never draws a contact marker. Colors:
                // centre in-reach = bright cyan, lateral in-reach = blue,
                // extended reach = orange, swept = magenta, miss = grey.
                const VehicleDebugStyle& dbg = vehicleDebugStyleState();
                const glm::vec4 rayColor = dbg.rayColor;
                const glm::vec4 contactColor =
                    glm::vec4(dbg.hitboxColor.r, dbg.hitboxColor.g,
                              dbg.hitboxColor.b, 0.95f);
                const glm::vec4 radiusColor =
                    glm::vec4(dbg.rayColor.r, dbg.rayColor.g,
                              dbg.rayColor.b, 0.85f);
                const glm::vec3 rayDir =
                    safeNormalize(wheel.rayDirection, suspensionAxis);
                for (int ray = 0;
                     ray < VehicleWheelState::kContactRayCount; ++ray)
                {
                    const bool centreRay = (ray == 1);
                    const glm::vec3 origin = wheel.raySampleOrigin[ray];
                    const float maxDistance =
                        wheel.raySampleMaxDistance[ray] > 0.01f
                            ? wheel.raySampleMaxDistance[ray]
                            : wheel.rayMaxDistance;
                    const glm::vec3 limit = origin + rayDir * maxDistance;
                    const auto kind = wheel.raySampleKind[ray];
                    glm::vec4 color = rayColor;
                    if (kind == VehicleWheelState::ContactKind::Miss)
                        color.a *= 0.55f;
                    else if (kind !=
                             VehicleWheelState::ContactKind::PrimaryInReach)
                        color.a *= 0.75f;
                    if (centreRay && dbg.originSphereM > 0.001f)
                        DebugVis::drawFilledSphere(
                            camera, origin, dbg.originSphereM, rayColor);
                    if (kind == VehicleWheelState::ContactKind::Miss)
                    {
                        const int dashes = 7;
                        for (int d = 0; d < dashes; ++d) {
                            const float t0 = static_cast<float>(d) / dashes;
                            const float t1 = t0 + 0.55f / dashes;
                            DebugVis::drawFilledBeam(
                                camera, glm::mix(origin, limit, t0),
                                glm::mix(origin, limit, t1),
                                dbg.rayThicknessM, color);
                        }
                        drawArrowHead(camera, limit, rayDir,
                                      dbg.arrowSizeM, color);
                        if (state.id == vehicles.localVehicleId())
                            DebugVis::drawDiagnosticWorldLabel(
                                limit, "miss", color);
                        continue;
                    }
                    const glm::vec3 tip = wheel.raySampleHitPoint[ray];
                    DebugVis::drawFilledBeam(
                        camera, origin, tip, dbg.rayThicknessM, color);
                    drawArrowHead(camera, tip, rayDir, dbg.arrowSizeM, color);
                    if (state.id == vehicles.localVehicleId())
                    {
                        const char* label =
                            kind == VehicleWheelState::ContactKind::PrimaryInReach
                                ? (centreRay ? "ray" : "lateral")
                                : (kind == VehicleWheelState::ContactKind::PrimaryExtended
                                       ? "extended"
                                       : "swept");
                        DebugVis::drawDiagnosticWorldLabel(tip, label, color);
                    }
                    const float marker = 0.05f;
                    DebugVis::drawDiagnosticLine(
                        camera, tip - glm::vec3(marker, 0, 0),
                        tip + glm::vec3(marker, 0, 0), color);
                    DebugVis::drawDiagnosticLine(
                        camera, tip - glm::vec3(0, marker, 0),
                        tip + glm::vec3(0, marker, 0), color);
                    DebugVis::drawDiagnosticLine(
                        camera, tip - glm::vec3(0, 0, marker),
                        tip + glm::vec3(0, 0, marker), color);
                }
                DebugVis::drawDiagnosticLine(camera, hub, center, rayColor);
                if (sVehiclePhysicsDebug) {
                    static const char* kNames[4] = {"FL", "FR", "RL", "RR"};
                    const char* name = i < 4 ? kNames[i] : "W";
                    char wheelText[320];
                    const VehicleWheelSpec& wsp = spec->wheels[i];
                    const glm::vec3 vh = wsp.hasVisualTransform
                        ? wsp.visualHub : wsp.hub;
                    std::snprintf(wheelText, sizeof(wheelText),
                        "%s axle(%.3f,%.3f,%.3f) r%.3f | visual(%.3f,%.3f,%.3f) r%.3f | drop %.3f | %s | texture %s (%s) | %s%s",
                        name, newHubs[i].x, newHubs[i].y, newHubs[i].z,
                        newRadii[i], vh.x, vh.y, vh.z,
                        wsp.hasVisualTransform && wsp.visualRadius > 0.0f
                            ? wsp.visualRadius : newRadii[i],
                        suspensionLength,
                        wheel.nativeGeometryResolved
                            ? "presentation-derived" : "native-query-unavailable",
                        textureResolution.resolved.empty()
                            ? "<untextured>"
                            : textureResolution.resolved.c_str(),
                        textureResolution.status.c_str(),
                        wheel.grounded ? "contact" : "air",
                        hasAppliedNative
                            ? ""
                            : " [configured geometry; solver readback unavailable]");
                    const bool highlight = nowSec < sInspector.flashUntil;
                    DebugVis::drawDiagnosticWorldLabel(
                        hub + glm::vec3(0.0f, 0.0f, 0.12f), wheelText,
                        highlight
                            ? glm::vec4(1.0f, 0.95f, 0.2f, 1.0f)
                            : rayColor);
                }
                if (wheel.grounded)
                    DebugVis::drawDiagnosticLine(
                        camera, wheel.contactPoint, center, contactColor);
                const glm::vec3 axisX =
                    safeNormalize(chassisRotation * glm::vec3(1, 0, 0),
                                  glm::vec3(1, 0, 0));
                const glm::vec3 axisY =
                    safeNormalize(chassisRotation * glm::vec3(0, 1, 0),
                                  glm::vec3(0, 1, 0));
                const glm::vec3 axisZ =
                    safeNormalize(chassisRotation * glm::vec3(0, 0, 1),
                                  glm::vec3(0, 0, 1));
                drawDebugCircle(camera, center, axisX, axisY,
                                visualRadius, radiusColor);
                drawDebugCircle(camera, center, axisY, axisZ,
                                visualRadius, radiusColor);
                drawDebugCircle(camera, center, axisZ, axisX,
                                visualRadius, radiusColor);
            }
        }

        if (traceLayers) {
            static uint64_t sTraceFrame = 0;
            static uint64_t sTraceSamples = 0;
            ++sTraceFrame;
            if (sTraceSamples < 1200 && (sTraceFrame % 5) == 0) {
                ++sTraceSamples;
                rl_physics::StateSnapshot snapshot;
                rl_physics::Simulation* sim = rl_physics::activeRlSimulation();
                std::string backend = "none";
                if (sim) {
                    const rl_physics::BackendIdentity identity =
                        sim->getBackendIdentity();
                    backend = identity.name;
                    snapshot = sim->getState();
                }
                const rl_physics::CarSnapshot* car = nullptr;
                for (const rl_physics::CarSnapshot& candidate :
                     snapshot.cars) {
                    if (candidate.entityId == entity->id) {
                        car = &candidate;
                        break;
                    }
                }
                const glm::vec3 entityPosition(entity->transform[3]);
                const glm::vec3 previousEntityPosition(
                    entity->previousTransform[3]);
                const glm::vec3 renderPosition(renderTransform[3]);
                nlohmann::json wheels = nlohmann::json::array();
                for (int w = 0; w < 4; ++w) {
                    wheels.push_back(
                        {{"hub", {traceWheelHub[w].x, traceWheelHub[w].y,
                                  traceWheelHub[w].z}},
                         {"center", {traceWheelCenter[w].x,
                                     traceWheelCenter[w].y,
                                     traceWheelCenter[w].z}},
                         {"radius_m", traceWheelRadius[w]},
                         {"ray_hit", traceWheelHit[w]}});
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "vehicle.render.layer_trace", std::to_string(state.id),
                    "physics tick vs render frame layer trace", 0,
                    {{"vehicle_id", state.id},
                     {"entity_id", entity->id},
                     {"backend", backend},
                     {"physics_tick", snapshot.tick},
                     {"entity_simulation_tick",
                      PhysicalEntitySystem::instance().simulationTick()},
                     {"render_frame", sTraceFrame},
                     {"render_alpha",
                      PhysicalEntitySystem::instance().renderAlpha()},
                     {"native_position",
                      {car ? car->nativePosition.x : 0.0f,
                       car ? car->nativePosition.y : 0.0f,
                       car ? car->nativePosition.z : 0.0f}},
                     {"converted_position",
                      {car ? car->position.x : 0.0f,
                       car ? car->position.y : 0.0f,
                       car ? car->position.z : 0.0f}},
                     {"state_origin",
                      {state.origin.x, state.origin.y, state.origin.z}},
                     {"entity_position",
                      {entityPosition.x, entityPosition.y,
                       entityPosition.z}},
                     {"entity_previous_position",
                      {previousEntityPosition.x, previousEntityPosition.y,
                       previousEntityPosition.z}},
                     {"render_model_position",
                      {renderPosition.x, renderPosition.y, renderPosition.z}},
                     {"camera_position",
                      {camera.pos.x, camera.pos.y, camera.pos.z}},
                     {"wheel_transforms", wheels}},
                    __FILE__, __LINE__, __func__);
            }
        }

        if (sVehiclePhysicsDebug) {
            drawDebugChassisBox(camera, newCenter, newSize, renderTransform);
            {
                char info[384];
                std::snprintf(info, sizeof(info),
                    "%s | profile %s | nativeOverride=%s | source=%s | cfgRev=%llu | nativeAppliedRev=%llu | "
                    "hitbox %.3f x %.3f x %.3f @ %.3f,%.3f,%.3f | suspension=%s",
                    state.templateId.c_str(), state.profileId.c_str(),
                    spec->nativePhysicsOverride ? "true" : "false",
                    hasAppliedNative
                        ? "native-solver-applied"
                        : (spec->nativePhysicsOverride
                               ? "configured-native (solver readback unavailable)"
                               : "configured-template"),
                    (unsigned long long)
                        VehicleConfigRegistry::instance().revision(),
                    (unsigned long long)appliedNativeRevision,
                    newSize.x, newSize.y, newSize.z,
                    newCenter.x, newCenter.y, newCenter.z,
                    hasAppliedNative ? "presentation-derived/unavailable-native-compression"
                                     : "unavailable");
                const bool highlight = nowSec < sInspector.flashUntil;
                DebugVis::drawDiagnosticWorldLabel(
                    glm::vec3(renderTransform[3]) + glm::vec3(0.0f, 0.0f, 1.0f),
                    info, highlight
                        ? glm::vec4(1.0f, 0.95f, 0.2f, 1.0f)
                        : glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
                if (highlight && !sInspector.change.empty()) {
                    DebugVis::drawDiagnosticWorldLabel(
                        glm::vec3(renderTransform[3]) + glm::vec3(0.0f, 0.0f, 1.22f),
                        sInspector.change.c_str(),
                        glm::vec4(1.0f, 0.75f, 0.1f, 1.0f));
                }
            }
        }
    }
}

namespace {
bool sVehicleAxesEnabled = true;
} // namespace

void setVehicleAxesEnabled(bool enabled) { sVehicleAxesEnabled = enabled; }
bool vehicleAxesEnabled() { return sVehicleAxesEnabled; }

void setVehiclePhysicsDebugEnabled(bool enabled) {
    sVehiclePhysicsDebug = enabled;
    persistVehicleDebugEnabled(enabled);
}
bool vehiclePhysicsDebugEnabled() {
    return vehicleDebugStyleState().enabled;
}

void drawArenaBoostPads(const Camera& camera)
{
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    for (size_t i = 0; i < map.boostPads.size() && i < 64; ++i)
    {
        const BoostPadConfig& pad = map.boostPads[i];
        if (!pad.enabled)
            continue;
        // A real sphere, no label text. The sphere rests on the floor and the
        // HUD draws the countdown above it; the authored pickup radius is not
        // the visual radius (see vehicle-boost-pads.h).
        const float radius = boostPadVisualRadius(pad);
        const bool depleted = arenaBoostPadRemainingSeconds(i) > 0.01f;
        const glm::vec3 center = pad.position + glm::vec3(0.0f, 0.0f, radius);
        // R-RL-ARENA-BOOSTPAD-ALPHA-01: map-owned alpha, creator-selected 0.3.
        const float alpha = std::clamp(pad.alpha, 0.0f, 1.0f);
        const glm::vec4 color = depleted
            ? glm::vec4(0.42f, 0.42f, 0.44f, alpha)
            : glm::vec4(1.0f, 0.86f, 0.12f, alpha);
        DebugVis::drawFilledSphere(camera, center, radius, color);
    }
}
