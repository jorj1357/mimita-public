// Shared 3D editor gizmo math. Header-only so every editor (map, actor,
// animation, camera, video world manipulation) uses the same drag/snap rules
// without depending on MapEditor or a renderer.
#pragma once

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace MimitaEditor
{
inline bool finiteVec3(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

inline float closestAxisParameter(const glm::vec3& rayOrigin,
                                  const glm::vec3& rayDir,
                                  const glm::vec3& axisOrigin,
                                  const glm::vec3& axisDir)
{
    // Closest point between the cursor ray and an infinite gizmo axis. This is
    // stable at grazing camera angles and avoids pixel-delta drift.
    const glm::vec3 w0 = axisOrigin - rayOrigin;
    const float a = glm::dot(rayDir, rayDir);
    const float b = glm::dot(rayDir, axisDir);
    const float c = glm::dot(axisDir, axisDir);
    const float d = glm::dot(rayDir, w0);
    const float e = glm::dot(axisDir, w0);
    const float denom = a * c - b * b;
    if (std::abs(denom) < 1e-6f)
        return c > 1e-8f ? -e / c : 0.0f;
    // w0 points from the ray origin to the axis origin.
    return (b * d - a * e) / denom;
}

inline float wrapAngleRadians(float angle)
{
    while (angle > 3.14159265358979323846f) angle -= 6.28318530717958647692f;
    while (angle < -3.14159265358979323846f) angle += 6.28318530717958647692f;
    return angle;
}

inline float screenAngle(glm::vec2 center, glm::vec2 point)
{
    return std::atan2(point.y - center.y, point.x - center.x);
}

inline glm::quat eulerXyzDegreesToQuat(const glm::vec3& degrees)
{
    // Matches blockTransform(): Rz * Ry * Rx.
    const glm::vec3 r = glm::radians(degrees);
    return glm::angleAxis(r.z, glm::vec3(0, 0, 1)) *
           glm::angleAxis(r.y, glm::vec3(0, 1, 0)) *
           glm::angleAxis(r.x, glm::vec3(1, 0, 0));
}

inline glm::vec3 quatToEulerXyzDegrees(const glm::quat& q)
{
    return glm::degrees(glm::eulerAngles(glm::normalize(q)));
}

inline glm::vec3 rotateVector(const glm::quat& q, const glm::vec3& v)
{
    return glm::normalize(q) * v;
}

inline bool rayPlane(const glm::vec3& origin, const glm::vec3& direction,
                     const glm::vec3& planePoint, const glm::vec3& planeNormal,
                     float& outT)
{
    const float denom = glm::dot(direction, planeNormal);
    if (std::abs(denom) < 1e-6f) return false;
    outT = glm::dot(planePoint - origin, planeNormal) / denom;
    return std::isfinite(outT);
}

inline float snapScalar(float value, float increment)
{
    if (!(increment > 0.0f)) return value;
    return std::round(value / increment) * increment;
}

// Positive and negative one-sided scale handles: the opposite face stays put.
inline void oneSidedScaleDelta(float axisDragDelta, int sign,
                               float& outSizeDelta, float& outCenterDelta)
{
    outSizeDelta = sign * axisDragDelta;
    outCenterDelta = sign * outSizeDelta * 0.5f;
}

inline void symmetricScaleDelta(float axisDragDelta, int sign,
                                float& outSizeDelta)
{
    outSizeDelta = 2.0f * sign * axisDragDelta;
}
}  // namespace MimitaEditor
