#include "physics/collision-primitives.h"
#include "video/video-presentation.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"

#include <chrono>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <glm/glm.hpp>

#include "camera.h"
#include "renderer/renderer.h"
#include "gui/ui-system.h"
#include "gui/font-stuff/font-loader.h"
#include "config.h"
#include "debug/entity-visibility.h"
#include "game/resident-state-module.h"
#include "physics/movement/physics-collision.h"
#include "world/world.h"

#include "world/world-collision.h"
extern Renderer* gRenderer;

struct DebugTextLabel
{
    glm::vec3 worldPos{0.0f};
    std::string text;
    glm::vec4 color{1.0f};
    float nearAlpha = 1.0f;
    float farDistance = 0.0f;
    bool depthTested = false;
};

extern std::vector<DebugTextLabel> gTextLabels;
extern GLFWwindow* gWindow;

// =====================================================
// Screen-space label rendering
// =====================================================

bool projectToScreen(const Camera& camera, glm::vec3 worldPos, float& x, float& y)
{
    if (!gRenderer)
        return false;

    glm::mat4 view = camera.getView();
    glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    glm::vec4 clip = proj * view * glm::vec4(worldPos, 1.0f);
    if (clip.w <= 0.001f)
        return false;

    glm::vec3 ndc = glm::vec3(clip) / clip.w;
    if (ndc.x < -1.2f || ndc.x > 1.2f || ndc.y < -1.2f || ndc.y > 1.2f)
        return false;

    const float screenWidth = (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneWidth : gRenderer->width);
    const float screenHeight = (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneHeight : gRenderer->height);
    x = (ndc.x * 0.5f + 0.5f) * screenWidth;
    y = (1.0f - (ndc.y * 0.5f + 0.5f)) * screenHeight;
    return true;
}

bool projectToScreenUnclamped(const Camera& camera, glm::vec3 worldPos,
                              float& x, float& y)
{
    if (!gRenderer)
        return false;

    const glm::mat4 view = camera.getView();
    const glm::mat4 proj = camera.getProj(
        (float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    const glm::vec4 clip = proj * view * glm::vec4(worldPos, 1.0f);
    if (clip.w <= 0.001f)
        return false;

    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    const float screenWidth = (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneWidth : gRenderer->width);
    const float screenHeight = (float)(videoStretchesWholeFrame()
        ? gRenderer->sceneHeight : gRenderer->height);
    x = (ndc.x * 0.5f + 0.5f) * screenWidth;
    y = (1.0f - (ndc.y * 0.5f + 0.5f)) * screenHeight;
    return true;
}

// Screen-space labels cannot read the post-FX depth buffer here; use the same
// world collision ray query as gameplay line of sight when the owning overlay
// category is depth-tested. Returns true only when scene geometry blocks the
// camera-to-label segment (clear near-camera and target margins).
static bool labelOccludedByWorld(const Camera& camera, glm::vec3 worldPos)
{
    const World* world = mimita::game::worldPtr();
    if (!world || world->collision().collisionMesh.triangles.empty()) return false;
    glm::vec3 dir = worldPos - camera.pos;
    const float maxDist = glm::length(dir);
    if (maxDist < 0.75f) return false;
    dir /= maxDist;
    AABB rayBounds;
    rayBounds.min = glm::min(camera.pos, worldPos);
    rayBounds.max = glm::max(camera.pos, worldPos);
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(*world, rayBounds, 0.1f, candidates,
                                "debugLabelOcclusion");
    const auto& triangles = world->collision().collisionMesh.triangles;
    for (int ti : candidates) {
        if (ti < 0 || ti >= (int)triangles.size()) continue;
        const CollisionTriangle& tri = triangles[ti];
        const glm::vec3 e1 = tri.b - tri.a;
        const glm::vec3 e2 = tri.c - tri.a;
        const glm::vec3 pVec = glm::cross(dir, e2);
        const float det = glm::dot(e1, pVec);
        if (std::fabs(det) < 0.0001f) continue;
        const float invDet = 1.0f / det;
        const glm::vec3 tVec = camera.pos - tri.a;
        const float u = glm::dot(tVec, pVec) * invDet;
        if (u < 0.0f || u > 1.0f) continue;
        const glm::vec3 qVec = glm::cross(tVec, e1);
        const float v = glm::dot(dir, qVec) * invDet;
        if (v < 0.0f || u + v > 1.0f) continue;
        const float t = glm::dot(e2, qVec) * invDet;
        if (t > 0.25f && t < maxDist - 0.5f)
            return true;
    }
    return false;
}

void drawWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color)
{
    if (!text || !*text)
        return;
    if (gTextLabels.size() >= 96)
        return;
    DebugTextLabel label;
    label.worldPos = worldPos;
    label.text = text;
    label.color = color;
    label.depthTested = EntityVisibility::activeOverlayDepthTested();
    gTextLabels.push_back(std::move(label));
}

void drawWorldLabelFaded(glm::vec3 worldPos, const char* text, glm::vec4 color,
                         float nearAlpha, float farDistance)
{
    if (!text || !*text)
        return;
    if (gTextLabels.size() >= 96)
        return;
    DebugTextLabel label{worldPos, text, color,
                         std::clamp(nearAlpha, 0.0f, 1.0f),
                         std::max(0.001f, farDistance),
                         EntityVisibility::activeOverlayDepthTested()};
    gTextLabels.push_back(std::move(label));
}

void drawDebugLabels(const Camera& camera)
{
    if (gTextLabels.empty() || !gWindow)
        return;

    uiBeginFrame(gWindow, "player-architecture-labels");
    static long long sLastOccludedLogMs = 0;
    for (const DebugTextLabel& label : gTextLabels)
    {
        float x = 0.0f;
        float y = 0.0f;
        if (projectToScreen(camera, label.worldPos, x, y)) {
            if (label.depthTested &&
                labelOccludedByWorld(camera, label.worldPos)) {
                const long long nowMs = std::chrono::duration_cast<
                    std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
                if (nowMs - sLastOccludedLogMs >= 2000) {
                    sLastOccludedLogMs = nowMs;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Rendering,
                        StructuredLevel::Important,
                        "overlay.label.occluded", label.text,
                        "depth-tested overlay label hidden behind world geometry",
                        0,
                        nlohmann::json{{"text", label.text},
                                       {"world_pos",
                                        {label.worldPos.x, label.worldPos.y,
                                         label.worldPos.z}},
                                       {"camera_pos",
                                        {camera.pos.x, camera.pos.y,
                                         camera.pos.z}}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                continue;
            }
            glm::vec4 color = label.color;
            if (label.farDistance > 0.0f) {
                const float distance = glm::distance(camera.pos, label.worldPos);
                color.a *= std::clamp(label.nearAlpha * (1.0f - distance / label.farDistance), 0.0f, 1.0f);
            }
            if (color.a > 0.0f)
                uiDrawText(label.text.c_str(), x + 4.0f, y - 4.0f, 0.24f, color);
        }
    }
    uiEndFrame();
    gTextLabels.clear();
}

// =====================================================
// DebugVis namespace wrappers (label-related)
// =====================================================

namespace DebugVis {

void drawDiagnosticWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color) {
    ::drawWorldLabel(worldPos, text, color);
}

void drawWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawWorldLabel(worldPos, text, color);
}

void drawWorldLabelFaded(glm::vec3 worldPos, const char* text, glm::vec4 color,
                         float nearAlpha, float farDistance) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawWorldLabelFaded(worldPos, text, color, nearAlpha, farDistance);
}

bool projectToScreen(const Camera& camera, glm::vec3 worldPos, float& x, float& y) {
    return ::projectToScreen(camera, worldPos, x, y);
}

bool projectToScreenUnclamped(const Camera& camera, glm::vec3 worldPos,
                              float& x, float& y) {
    return ::projectToScreenUnclamped(camera, worldPos, x, y);
}

} // namespace DebugVis

