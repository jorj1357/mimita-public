// 2026-10-27

#include "vehicles/vehicle-render.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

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
#include "vehicles/vehicle-boost-pads.h"
#include "vehicles/vehicle-config.h"
#include "vehicles/vehicle-system.h"
#include "world/texture-store.h"

namespace {

glm::vec3 safeNormalize(const glm::vec3& value, const glm::vec3& fallback)
{
    const float lengthSq = glm::dot(value, value);
    return lengthSq > 1e-8f ? value / std::sqrt(lengthSq) : fallback;
}

bool sVehiclePhysicsDebug = false;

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
        DebugVis::drawLine(camera, previous, point, color);
        previous = point;
    }
}

void drawDebugChassisBox(const Camera& camera, const PhysicalEntity& entity)
{
    const glm::quat rotation = glm::normalize(entity.orientation);
    // Draw the actual collision triangles' local AABB. The old box used
    // centerOfMass + halfExtents, which is not the authored collision box
    // (collisionCenter + collisionHalfExtents), so the overlay lied.
    glm::vec3 lo(std::numeric_limits<float>::max());
    glm::vec3 hi(-std::numeric_limits<float>::max());
    for (const CollisionTriangle& triangle : entity.localTriangles)
    {
        for (const glm::vec3& vertex :
             {triangle.a, triangle.b, triangle.c})
        {
            lo = glm::min(lo, vertex);
            hi = glm::max(hi, vertex);
        }
    }
    if (lo.x > hi.x)
    {
        lo = -entity.halfExtents;
        hi = entity.halfExtents;
    }
    const glm::vec3 localCenter = 0.5f * (lo + hi);
    const glm::vec3 h = 0.5f * (hi - lo);
    const glm::vec3 center =
        glm::vec3(entity.transform[3]) + rotation * localCenter;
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
    const glm::vec4 color(1.0f, 0.55f, 0.1f, 0.95f);
    for (const auto& edge : edges)
        DebugVis::drawLine(camera, corners[edge[0]], corners[edge[1]], color);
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
        const unsigned int texture = gTextures.getPath(
            spec->wheelTexture.empty() ? "assets/textureshq/dark1.png"
                                       : spec->wheelTexture);

        // 2026-12-06: draw all three contact rays and the scaled wheel envelope;
        // the debug chassis box below is the actual collision AABB.
        for (size_t i = 0; i < spec->wheels.size() &&
                           i < state.wheels.size();
             ++i)
        {
            const VehicleWheelSpec& wheelSpec = spec->wheels[i];
            const VehicleWheelState& wheel = state.wheels[i];
            const float visualRadius =
                wheel.contactRadius > 0.001f ? wheel.contactRadius
                                             : wheelSpec.radius;
            const float visualWidth =
                wheel.contactWidth > 0.001f ? wheel.contactWidth
                                            : wheelSpec.width;
            const TexturedCylinderMesh& mesh = getTexturedCylinderMesh(
                visualRadius, visualWidth,
                std::max(spec->wheelSegments, 8));

            const glm::vec3 hub = glm::vec3(
                renderTransform * glm::vec4(wheelSpec.hub, 1.0f));
            const glm::vec3 suspensionAxis = safeNormalize(
                chassisRotation * wheelSpec.suspensionAxis,
                glm::vec3(0.0f, 0.0f, -1.0f));
            float suspensionLength = wheelSpec.restLength;
            if (wheel.rayHit)
            {
                // The wheel sits on the surface: its centre moves up relative
                // to the hub as the suspension compresses, so the wheel can
                // never be drawn inside the ground. Clamping at zero (the old
                // behaviour) pushed the wheel through the floor whenever the
                // suspension compressed past the wheel radius.
                suspensionLength = std::clamp(wheel.suspensionLength,
                                              -wheelSpec.travel,
                                              wheelSpec.restLength);
            }
            const glm::vec3 center =
                hub + suspensionAxis * suspensionLength;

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
                                 glm::vec3(0.55f, 0.55f, 0.58f), 1.0f);

            if (sVehiclePhysicsDebug)
            {
                const glm::vec4 rayColor(0.2f, 0.8f, 1.0f, 1.0f);
                const glm::vec4 contactColor(1.0f, 0.3f, 0.1f, 1.0f);
                const glm::vec4 radiusColor(0.9f, 0.95f, 0.2f, 0.9f);
                const float debugRayLength =
                    wheel.rayMaxDistance > 0.01f
                        ? wheel.rayMaxDistance
                        : wheelSpec.restLength + wheelSpec.travel +
                              visualRadius;
                for (int ray = 0;
                     ray < VehicleWheelState::kContactRayCount; ++ray)
                {
                    const glm::vec3 origin = wheel.raySampleOrigin[ray];
                    DebugVis::drawLine(
                        camera, origin, origin + suspensionAxis * debugRayLength,
                        rayColor);
                    if (!wheel.raySampleHit[ray])
                        continue;
                    const glm::vec3 contact =
                        origin + suspensionAxis * wheel.raySampleDistance[ray];
                    const float marker = 0.06f;
                    DebugVis::drawLine(camera, contact - glm::vec3(marker, 0, 0),
                                       contact + glm::vec3(marker, 0, 0),
                                       contactColor);
                    DebugVis::drawLine(camera, contact - glm::vec3(0, marker, 0),
                                       contact + glm::vec3(0, marker, 0),
                                       contactColor);
                    DebugVis::drawLine(camera, contact - glm::vec3(0, 0, marker),
                                       contact + glm::vec3(0, 0, marker),
                                       contactColor);
                }
                DebugVis::drawLine(camera, hub, center, rayColor);
                if (wheel.rayHit)
                    DebugVis::drawLine(camera, wheel.contactPoint, center,
                                       contactColor);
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

        if (sVehiclePhysicsDebug)
            drawDebugChassisBox(camera, *entity);
    }
}

namespace {
bool sVehicleAxesEnabled = true;
} // namespace

void setVehicleAxesEnabled(bool enabled) { sVehicleAxesEnabled = enabled; }
bool vehicleAxesEnabled() { return sVehicleAxesEnabled; }

void setVehiclePhysicsDebugEnabled(bool enabled) { sVehiclePhysicsDebug = enabled; }
bool vehiclePhysicsDebugEnabled() { return sVehiclePhysicsDebug; }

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
