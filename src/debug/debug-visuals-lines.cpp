#include "entities/player-geometry.h"
#include "debug/debug-visuals.h"
#include "debug/entity-visibility.h"
#include "game/gl-resource-bridge-module.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "camera.h"
#include "physics/config.h"
#include "entities/player.h"
#include "renderer/renderer.h"
#include "debug/debug-log.h"
#include "debug/gl-debug.h"
#include "debug/debug-diag.h"
#include "config.h"
#include "render/render-command.h"
#include "render/world-shader.h"

namespace r = mimita::game::render;

extern Renderer* gRenderer;

struct DebugLineVertex
{
    glm::vec3 pos;
    glm::vec4 color;
};

struct DebugTriVertex
{
    glm::vec3 pos;
    glm::vec4 color;
};

extern std::vector<DebugLineVertex> gLineVerts;
extern std::vector<DebugLineVertex> gLineVertsNoDepth;
extern std::vector<DebugTriVertex> gTriVerts;
extern std::vector<DebugVis::CollisionEvent> gCollisionEvents;
extern GLFWwindow* gWindow;

// Separate line buffer for weapon collision visuals (flushed unconditionally,
// not gated behind DEBUG_VISUALS_MASTER so weapon_collision_visuals works
// independently of other debug flags).
static std::vector<DebugLineVertex> gWeaponLineVerts;

// Forward declaration: defined in debug-visuals-labels.cpp
void drawWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color);
bool projectToScreen(const Camera& camera, glm::vec3 worldPos, float& x, float& y);

namespace {
std::uint32_t gLineVao = 0;
std::uint32_t gLineVbo = 0;

void setLineState(const Camera& camera, glm::vec4 color)
{
    if (!gRenderer || !r::worldShader().ensureLoaded()) {
        Debug::warn(Debug::Category::Render, "[DEBUG WARNING] Cannot draw line: renderer/shader missing\n");
        return;
    }

    r::useProgram(r::worldShader().program());
    glm::mat4 model(1.0f);
    glm::mat4 view = camera.getView();
    glm::mat4 proj = camera.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1, &model[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    r::uniform1i(r::worldShader().uniform("uUseColor"), 1);
    r::uniform4f(r::worldShader().uniform("uColor"), color.x, color.y, color.z, color.w);
}
} // anonymous namespace

void flushDebugLines(const Camera& camera)
{
    if (gLineVerts.empty() && gLineVertsNoDepth.empty())
        return;
    if (!gRenderer || !r::worldShader().ensureLoaded()) {
        gLineVerts.clear();
        gLineVertsNoDepth.clear();
        return;
    }

    if (!gLineVao)
    {
        MIMITA_GL_CLEAR_STAGE("flushDebugLines init");
        gLineVao = mimita::game::genVertexArray();
        gLineVbo = mimita::game::genBuffer();
    }

    auto flushBuffer = [&](std::vector<DebugLineVertex>& verts, bool depthTested)
    {
        if (verts.empty()) return;
        MIMITA_GL_CLEAR_STAGE("flushDebugLines");
        r::pushState();
        if (depthTested)
            r::enable(r::Capability::DepthTest);
        else
            r::disable(r::Capability::DepthTest);
        r::depthMask(false);
        r::enable(r::Capability::Blend);
        r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);

        r::useProgram(r::worldShader().program());

        glm::mat4 model(1.0f);
        glm::mat4 view = camera.getView();
        glm::mat4 proj = camera.getProj(
            (float)gRenderer->sceneWidth,
            (float)gRenderer->sceneHeight
        );

        r::uniformMatrix4fv(r::worldShader().uniform("model"), 1, &model[0][0]);
        r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
        r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
        r::uniform1i(r::worldShader().uniform("uUseColor"), 2);

        r::bindVertexArray(gLineVao);
        r::bindBuffer(r::BufferTarget::Array, gLineVbo);
        r::bufferData(r::BufferTarget::Array, gLineVbo, verts.data(),
                      static_cast<std::uint32_t>(verts.size() * sizeof(DebugLineVertex)),
                      r::BufferUsage::Dynamic);

        r::vertexAttribPointer(0, 3, r::VertexType::Float, false,
                               sizeof(DebugLineVertex),
                               static_cast<std::uint32_t>(offsetof(DebugLineVertex, pos)));
        r::enableVertexAttribArray(0);
        r::vertexAttribPointer(3, 4, r::VertexType::Float, false,
                               sizeof(DebugLineVertex),
                               static_cast<std::uint32_t>(offsetof(DebugLineVertex, color)));
        r::enableVertexAttribArray(3);
        r::disableVertexAttribArray(1);
        r::disableVertexAttribArray(2);

        r::drawArrays(r::Primitive::Lines, 0,
                      static_cast<std::int32_t>(verts.size()));

        r::popState();
        verts.clear();
    };

    // Depth-tested category overlays first, then explicit through-wall lines.
    flushBuffer(gLineVerts, true);
    flushBuffer(gLineVertsNoDepth, false);
}

// =====================================================
// Line/point rendering primitives
// =====================================================

void drawLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color)
{
    (void)camera;
    auto& verts = EntityVisibility::activeOverlayDepthTested()
        ? gLineVerts : gLineVertsNoDepth;
    verts.push_back({ a, color });
    verts.push_back({ b, color });
}

void drawPointCross(const Camera& camera, glm::vec3 p, float size, glm::vec4 color)
{
    drawLine(camera, p + glm::vec3(-size, 0, 0), p + glm::vec3(size, 0, 0), color);
    drawLine(camera, p + glm::vec3(0, -size, 0), p + glm::vec3(0, size, 0), color);
    drawLine(camera, p + glm::vec3(0, 0, -size), p + glm::vec3(0, 0, size), color);
}

void drawTransformAxes(const Camera& camera, const glm::mat4& transform, float scale)
{
    glm::vec3 origin = glm::vec3(transform[3]);
    glm::vec3 xAxis = glm::vec3(transform[0]);
    glm::vec3 yAxis = glm::vec3(transform[1]);
    glm::vec3 zAxis = glm::vec3(transform[2]);
    if (glm::length(xAxis) > 0.0001f) xAxis = glm::normalize(xAxis) * scale;
    if (glm::length(yAxis) > 0.0001f) yAxis = glm::normalize(yAxis) * scale;
    if (glm::length(zAxis) > 0.0001f) zAxis = glm::normalize(zAxis) * scale;
    drawLine(camera, origin, origin + xAxis, {1.0f, 0.1f, 0.1f, 1.0f});
    drawLine(camera, origin, origin + yAxis, {0.1f, 1.0f, 0.1f, 1.0f});
    drawLine(camera, origin, origin + zAxis, {0.1f, 0.45f, 1.0f, 1.0f});
}

void drawWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color)
{
    constexpr int segments = 18;
    constexpr float pi = 3.1415926535f;
    for (int i = 0; i < segments; ++i)
    {
        float a0 = (float)i / (float)segments * pi * 2.0f;
        float a1 = (float)(i + 1) / (float)segments * pi * 2.0f;
        drawLine(camera, center + glm::vec3(std::cos(a0), std::sin(a0), 0.0f) * radius,
                 center + glm::vec3(std::cos(a1), std::sin(a1), 0.0f) * radius, color);
        drawLine(camera, center + glm::vec3(std::cos(a0), 0.0f, std::sin(a0)) * radius,
                 center + glm::vec3(std::cos(a1), 0.0f, std::sin(a1)) * radius, color);
        drawLine(camera, center + glm::vec3(0.0f, std::cos(a0), std::sin(a0)) * radius,
                 center + glm::vec3(0.0f, std::cos(a1), std::sin(a1)) * radius, color);
    }
}

// =====================================================
// Collision events visualization
// =====================================================

void drawCollisionEvents(const Camera& camera)
{
    if (!DebugConfig::DEBUG_COLLISION_VISUALS)
        return;

    constexpr int MAX_EVENTS = 512;
    int drawn = 0;
    for (const DebugVis::CollisionEvent& event : gCollisionEvents)
    {
        if (drawn++ >= MAX_EVENTS)
            break;

        switch (event.type)
        {
            case DebugVis::CollisionEvent::Type::Sweep:
                drawLine(camera, event.a, event.b, {1.0f, 0.0f, 1.0f, 0.95f});
                break;
            case DebugVis::CollisionEvent::Type::Hit:
                drawPointCross(camera, event.a, 0.06f, {1.0f, 0.0f, 0.0f, 1.0f});
                drawLine(camera, event.a, event.a + event.normal * 0.45f, {1.0f, 1.0f, 0.0f, 1.0f});
                break;
            case DebugVis::CollisionEvent::Type::Contact:
                drawPointCross(camera, event.a, 0.045f, {1.0f, 0.0f, 0.0f, 0.95f});
                drawLine(camera, event.a, event.a + event.normal * (0.25f + event.amount), {1.0f, 1.0f, 0.0f, 0.95f});
                break;
            case DebugVis::CollisionEvent::Type::Depenetration:
                drawLine(camera, event.a, event.a + event.b, {1.0f, 0.5f, 0.0f, 1.0f});
                drawPointCross(camera, event.a + event.b, 0.045f, {1.0f, 0.5f, 0.0f, 1.0f});
                break;
            case DebugVis::CollisionEvent::Type::Movement:
                drawLine(camera, event.a, event.a + event.b, {0.9f, 0.2f, 1.0f, 1.0f});
                break;
            case DebugVis::CollisionEvent::Type::GroundNormal:
                drawLine(camera, event.a, event.a + event.normal * 0.65f, {0.0f, 1.0f, 0.2f, 1.0f});
                break;
            case DebugVis::CollisionEvent::Type::Triangle:
                drawLine(camera, event.a, event.b, {1.0f, 0.85f, 0.0f, 0.65f});
                drawLine(camera, event.b, event.c, {1.0f, 0.85f, 0.0f, 0.65f});
                drawLine(camera, event.c, event.a, {1.0f, 0.85f, 0.0f, 0.65f});
                break;
            case DebugVis::CollisionEvent::Type::ChunkBounds:
                break;
        }
    }
}

// =====================================================
// Box/capsule wireframe rendering
// =====================================================

void drawBox(const Camera& camera, glm::vec3 center, glm::vec3 half, glm::vec4 color)
{
    glm::vec3 v[8] = {
        center + glm::vec3(-half.x,-half.y,-half.z),
        center + glm::vec3( half.x,-half.y,-half.z),
        center + glm::vec3( half.x, half.y,-half.z),
        center + glm::vec3(-half.x, half.y,-half.z),
        center + glm::vec3(-half.x,-half.y, half.z),
        center + glm::vec3( half.x,-half.y, half.z),
        center + glm::vec3( half.x, half.y, half.z),
        center + glm::vec3(-half.x, half.y, half.z)
    };
    int e[12][2] = {
        {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
    };
    for (auto& edgePair : e)
        drawLine(camera, v[edgePair[0]], v[edgePair[1]], color);
}

void drawOrientedBounds(
    const Camera& camera,
    const glm::mat4& transform,
    glm::vec3 localMin,
    glm::vec3 localMax,
    glm::vec4 color
) {
    glm::vec3 p[8] = {
        {localMin.x, localMin.y, localMin.z},
        {localMax.x, localMin.y, localMin.z},
        {localMax.x, localMax.y, localMin.z},
        {localMin.x, localMax.y, localMin.z},
        {localMin.x, localMin.y, localMax.z},
        {localMax.x, localMin.y, localMax.z},
        {localMax.x, localMax.y, localMax.z},
        {localMin.x, localMax.y, localMax.z}
    };
    glm::vec3 v[8];
    for (int i = 0; i < 8; ++i)
        v[i] = glm::vec3(transform * glm::vec4(p[i], 1.0f));
    int e[12][2] = {
        {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
    };
    for (auto& edgePair : e)
        drawLine(camera, v[edgePair[0]], v[edgePair[1]], color);
}

void drawCapsuleWire(const Camera& camera, const Capsule& c, glm::vec4 color)
{
    constexpr int segments = 20;
    constexpr float pi = 3.1415926535f;
    drawLine(camera, c.a, c.b, color);

    glm::vec3 axis = c.b - c.a;
    float len = glm::length(axis);
    if (len < 1e-6f) return;
    axis /= len;

    glm::vec3 up = (std::abs(axis.z) < 0.999f)
        ? glm::vec3(0.0f, 0.0f, 1.0f)
        : glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 tangent  = glm::normalize(glm::cross(axis, up));
    glm::vec3 bitangent = glm::cross(axis, tangent);

    for (int i = 0; i < segments; ++i)
    {
        float a0 = (float)i / (float)segments * pi * 2.0f;
        float a1 = (float)(i + 1) / (float)segments * pi * 2.0f;
        glm::vec3 r0 = tangent * std::cos(a0) * c.r + bitangent * std::sin(a0) * c.r;
        glm::vec3 r1 = tangent * std::cos(a1) * c.r + bitangent * std::sin(a1) * c.r;
        drawLine(camera, c.a + r0, c.a + r1, color);
        drawLine(camera, c.b + r0, c.b + r1, color);
        if (i % 5 == 0)
            drawLine(camera, c.a + r0, c.b + r0, color);
    }
}

void drawCapsuleApprox(const Player& player, const Camera& camera)
{
    Capsule c = player.getCapsule();
    glm::vec3 z(0,0,1);
    glm::vec4 cyan{0.0f, 1.0f, 1.0f, 1.0f};
    drawLine(camera, c.a, c.b, cyan);
    drawLine(camera, c.a + glm::vec3(c.r,0,0), c.b + glm::vec3(c.r,0,0), cyan);
    drawLine(camera, c.a - glm::vec3(c.r,0,0), c.b - glm::vec3(c.r,0,0), cyan);
    drawLine(camera, c.a + glm::vec3(0,c.r,0), c.b + glm::vec3(0,c.r,0), cyan);
    drawLine(camera, c.a - glm::vec3(0,c.r,0), c.b - glm::vec3(0,c.r,0), cyan);
    drawLine(camera, c.a - z * c.r, c.a + z * c.r, cyan);
    drawLine(camera, c.b - z * c.r, c.b + z * c.r, cyan);
}

void drawPlayerArchitectureDebug(const Player& player, const Camera& camera)
{
    const glm::vec4 green{0.0f, 1.0f, 0.2f, 1.0f};
    const glm::vec4 cyan{0.0f, 1.0f, 1.0f, 1.0f};
    const glm::vec4 blue{0.15f, 0.35f, 1.0f, 1.0f};
    const glm::vec4 red{1.0f, 0.05f, 0.05f, 1.0f};
    const glm::vec4 yellow{1.0f, 0.9f, 0.0f, 1.0f};
    const glm::vec4 white{1.0f, 1.0f, 1.0f, 1.0f};
    const glm::vec4 magenta{1.0f, 0.0f, 1.0f, 1.0f};

    glm::mat4 originTransform =
        glm::translate(glm::mat4(1.0f), player.geometry().origin.position) *
        glm::mat4_cast(player.geometry().origin.rotation);
    drawWireSphere(camera, player.geometry().origin.position, 0.12f, green);
    drawTransformAxes(camera, originTransform, 0.55f);
    drawWorldLabel(player.geometry().origin.position + glm::vec3(0.0f, 0.0f, 0.35f), "PlayerOrigin", green);

    Capsule capsule = player.getCapsule();
    drawCapsuleWire(camera, capsule, cyan);
    drawLine(camera, player.geometry().movementCapsule.position,
             player.geometry().movementCapsule.position + player.geometry().movementCapsule.velocity * 0.25f,
             {0.0f, 1.0f, 1.0f, 0.85f});
    drawWorldLabel(player.geometry().movementCapsule.position + glm::vec3(0.0f, 0.0f, -0.35f), "MovementCapsule", cyan);

    for (int i = 0; i < (int)player.geometry().perfectPoseSkeleton.nodes.size(); ++i)
    {
        const TransformNode& node = player.geometry().perfectPoseSkeleton.nodes[i];
        glm::vec3 nodePos = glm::vec3(node.worldTransform[3]);
        drawWireSphere(camera, nodePos, 0.055f, blue);
        drawTransformAxes(camera, node.worldTransform, 0.22f);

        if (node.parent >= 0 && node.parent < (int)player.geometry().perfectPoseSkeleton.nodes.size())
        {
            glm::vec3 parentPos = glm::vec3(player.geometry().perfectPoseSkeleton.nodes[node.parent].worldTransform[3]);
            drawLine(camera, parentPos, nodePos, blue);
        }

        if (!node.name.empty() && i < 32)
            drawWorldLabel(nodePos + glm::vec3(0.0f, 0.0f, 0.12f), node.name.c_str(), blue);
    }

    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts)
    {
        glm::vec3 partOrigin = glm::vec3(part.worldTransform[3]);
        drawPointCross(camera, partOrigin, 0.08f, yellow);
        drawTransformAxes(camera, part.worldTransform, 0.28f);
        drawOrientedBounds(camera, part.worldTransform, part.collider.localMin, part.collider.localMax, red);
        drawWorldLabel(partOrigin + glm::vec3(0.0f, 0.0f, 0.22f), part.name.c_str(), red);

        if (part.nodeIndex >= 0 && part.nodeIndex < (int)player.geometry().perfectPoseSkeleton.nodes.size())
        {
            glm::vec3 target = glm::vec3(player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].worldTransform[3]);
            if (glm::length(target - partOrigin) > 0.001f)
                drawLine(camera, target, partOrigin, magenta);
        }
    }

    drawLine(camera, player.geometry().origin.position, player.geometry().movementCapsule.position, white);
}

// Live body-socket rig editor overlay (2026-11-27). Point = socket, line =
// torso→part parent link, axes + quad = socket orientation/face. Drawn only
// while rig_editor is active; ungated so it works without debug visuals.
void drawRigEditorOverlay(const Player& player, const Camera& camera)
{
    const glm::vec4 socketColor{1.0f, 0.85f, 0.1f, 1.0f};
    const glm::vec4 selectedColor{0.25f, 1.0f, 0.35f, 1.0f};
    const glm::vec4 lineColor{1.0f, 0.45f, 0.1f, 0.95f};
    const glm::vec4 faceColor{0.2f, 0.65f, 1.0f, 0.9f};
    const char* partNames[] = {"head", "leftArm", "rightArm", "leftLeg", "rightLeg"};

    auto findNode = [&](const char* base) {
        for (int i = 0; i < (int)player.geometry().perfectPoseSkeleton.nodes.size(); ++i)
            if (playerBodyPartBaseName(player.geometry().perfectPoseSkeleton.nodes[i].name) == base)
                return i;
        return -1;
    };

    const int torso = findNode("torso");
    if (torso < 0)
        return;
    const glm::vec3 torsoPos =
        glm::vec3(player.geometry().perfectPoseSkeleton.nodes[torso].worldTransform[3]);
    drawPointCross(camera, torsoPos, 0.07f, socketColor);
    drawWireSphere(camera, torsoPos, 0.05f, socketColor);
    drawWorldLabel(torsoPos + glm::vec3(0.0f, 0.0f, 0.16f), "torso(socket root)",
                   socketColor);

    const std::string& selected = playerRigEditorSelected();
    for (const char* partName : partNames) {
        const int idx = findNode(partName);
        if (idx < 0)
            continue;
        const glm::mat4& world = player.geometry().perfectPoseSkeleton.nodes[idx].worldTransform;
        const glm::vec3 p = glm::vec3(world[3]);
        const bool isSelected = selected == partName;
        const glm::vec4 color = isSelected ? selectedColor : socketColor;
        drawPointCross(camera, p, isSelected ? 0.1f : 0.06f, color);
        drawWireSphere(camera, p, isSelected ? 0.07f : 0.045f, color);
        drawLine(camera, torsoPos, p, lineColor);
        drawTransformAxes(camera, world, isSelected ? 0.28f : 0.16f);
        // Orientation face: a small quad in the socket's local XY plane.
        const glm::vec3 ax = glm::vec3(world[0]) * 0.045f;
        const glm::vec3 ay = glm::vec3(world[1]) * 0.045f;
        drawLine(camera, p, p + ax, faceColor);
        drawLine(camera, p + ax, p + ax + ay, faceColor);
        drawLine(camera, p + ax + ay, p + ay, faceColor);
        drawLine(camera, p + ay, p, faceColor);
        drawWorldLabel(p + glm::vec3(0.0f, 0.0f, 0.12f),
                       isSelected ? (std::string(partName) + " <").c_str()
                                  : partName,
                       color);
    }
}

// =====================================================
// DebugVis namespace wrappers (line/point primitives)
// =====================================================

namespace DebugVis {

void drawDiagnosticWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color) {
    ::drawWireSphere(camera, center, radius, color);
}

void drawDiagnosticLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color) {
    ::drawLine(camera, a, b, color);
}

// Flush immediately for diagnostic overlays produced outside drawDebugStuff
// (for example the Physics Lab world layer). Call sites declare this in their
// own translation unit so the wide debug-visuals header stays unchanged.
void flushDiagnosticLines(const Camera& camera) {
    flushDebugLines(camera);
}

void drawWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawWireSphere(camera, center, radius, color);
}

void drawLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawLine(camera, a, b, color);
}

void drawWireBox(const Camera& camera, glm::vec3 center, glm::vec3 halfSize, glm::vec4 color) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawBox(camera, center, halfSize, color);
}

void drawPointCross(const Camera& camera, glm::vec3 p, float size, glm::vec4 color) {
    if (!DebugConfig::DEBUG_VISUALS_MASTER) return;
    ::drawPointCross(camera, p, size, color);
}

// =====================================================
// Weapon collision visuals (ungated — works without DEBUG_VISUALS_MASTER)
// =====================================================

static void addWeaponLine(glm::vec3 a, glm::vec3 b, glm::vec4 color)
{
    gWeaponLineVerts.push_back({a, color});
    gWeaponLineVerts.push_back({b, color});
}

void drawWeaponWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color)
{
    (void)camera;
    constexpr int segments = 18;
    constexpr float pi = 3.1415926535f;
    for (int i = 0; i < segments; ++i)
    {
        float a0 = (float)i / (float)segments * pi * 2.0f;
        float a1 = (float)(i + 1) / (float)segments * pi * 2.0f;
        addWeaponLine(center + glm::vec3(std::cos(a0), std::sin(a0), 0.0f) * radius,
                      center + glm::vec3(std::cos(a1), std::sin(a1), 0.0f) * radius, color);
        addWeaponLine(center + glm::vec3(std::cos(a0), 0.0f, std::sin(a0)) * radius,
                      center + glm::vec3(std::cos(a1), 0.0f, std::sin(a1)) * radius, color);
        addWeaponLine(center + glm::vec3(0.0f, std::cos(a0), std::sin(a0)) * radius,
                      center + glm::vec3(0.0f, std::cos(a1), std::sin(a1)) * radius, color);
    }
}

void drawWeaponLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color)
{
    (void)camera;
    addWeaponLine(a, b, color);
}

void drawWeaponCapsuleWire(const Camera& camera, const Capsule& c, glm::vec4 color)
{
    (void)camera;
    // Fewer segments than before: overlapping alpha-blended wire lines
    // accumulated coverage and made low-alpha capsules flicker toward opaque.
    constexpr int segments = 8;
    constexpr float pi = 3.1415926535f;
    addWeaponLine(c.a, c.b, color);

    glm::vec3 axis = c.b - c.a;
    float len = glm::length(axis);
    if (len < 1e-6f) return;
    axis /= len;

    glm::vec3 up = (std::abs(axis.z) < 0.999f)
        ? glm::vec3(0.0f, 0.0f, 1.0f)
        : glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 tangent  = glm::normalize(glm::cross(axis, up));
    glm::vec3 bitangent = glm::cross(axis, tangent);

    for (int i = 0; i < segments; ++i)
    {
        float a0 = (float)i / (float)segments * pi * 2.0f;
        float a1 = (float)(i + 1) / (float)segments * pi * 2.0f;
        glm::vec3 r0 = tangent * std::cos(a0) * c.r + bitangent * std::sin(a0) * c.r;
        glm::vec3 r1 = tangent * std::cos(a1) * c.r + bitangent * std::sin(a1) * c.r;
        addWeaponLine(c.a + r0, c.a + r1, color);
        addWeaponLine(c.b + r0, c.b + r1, color);
        if (i % 5 == 0)
            addWeaponLine(c.a + r0, c.b + r0, color);
    }
}

void drawWeaponWireBox(const Camera& camera, const glm::mat4& weaponTransform,
                       glm::vec3 center, glm::vec3 halfSize, glm::vec3 scale,
                       glm::vec3 rotationDegrees, glm::vec4 color)
{
    (void)camera;
    glm::mat4 local(1.0f);
    local = glm::translate(local, center);
    local = glm::rotate(local, glm::radians(rotationDegrees.x), glm::vec3(1, 0, 0));
    local = glm::rotate(local, glm::radians(rotationDegrees.y), glm::vec3(0, 1, 0));
    local = glm::rotate(local, glm::radians(rotationDegrees.z), glm::vec3(0, 0, 1));
    local = glm::scale(local, scale);

    const glm::mat4 transform = weaponTransform * local;
    const glm::vec3 corners[8] = {
        {-halfSize.x, -halfSize.y, -halfSize.z},
        { halfSize.x, -halfSize.y, -halfSize.z},
        { halfSize.x,  halfSize.y, -halfSize.z},
        {-halfSize.x,  halfSize.y, -halfSize.z},
        {-halfSize.x, -halfSize.y,  halfSize.z},
        { halfSize.x, -halfSize.y,  halfSize.z},
        { halfSize.x,  halfSize.y,  halfSize.z},
        {-halfSize.x,  halfSize.y,  halfSize.z}
    };
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    glm::vec3 worldCorners[8];
    for (int i = 0; i < 8; ++i)
        worldCorners[i] = glm::vec3(transform * glm::vec4(corners[i], 1.0f));
    for (const auto& edge : edges)
        addWeaponLine(worldCorners[edge[0]], worldCorners[edge[1]], color);
}

// Reuse the same line VAO/VBO for the weapon line buffer.
static std::uint32_t gWeaponLineVao = 0;
static std::uint32_t gWeaponLineVbo = 0;

void flushWeaponLines(const Camera& camera)
{
    if (gWeaponLineVerts.empty())
        return;
    if (!gRenderer || !r::worldShader().ensureLoaded()) {
        gWeaponLineVerts.clear();
        return;
    }

    if (!gWeaponLineVao)
    {
        MIMITA_GL_CLEAR_STAGE("flushWeaponLines init");
        gWeaponLineVao = mimita::game::genVertexArray();
        gWeaponLineVbo = mimita::game::genBuffer();
    }

    MIMITA_GL_CLEAR_STAGE("flushWeaponLines");
    r::disable(r::Capability::DepthTest);

    r::useProgram(r::worldShader().program());

    glm::mat4 model(1.0f);
    glm::mat4 view = camera.getView();
    glm::mat4 proj = camera.getProj(
        (float)gRenderer->sceneWidth,
        (float)gRenderer->sceneHeight
    );

    r::uniformMatrix4fv(
        r::worldShader().uniform("model"),
        1, &model[0][0]);
    r::uniformMatrix4fv(
        r::worldShader().uniform("view"),
        1, &view[0][0]);
    r::uniformMatrix4fv(
        r::worldShader().uniform("projection"),
        1, &proj[0][0]);
    r::uniform1i(
        r::worldShader().uniform("uUseColor"),
        2);

    r::bindVertexArray(gWeaponLineVao);
    r::bindBuffer(r::BufferTarget::Array, gWeaponLineVbo);
    r::bufferData(r::BufferTarget::Array, gWeaponLineVbo, gWeaponLineVerts.data(),
                  static_cast<std::uint32_t>(gWeaponLineVerts.size() * sizeof(DebugLineVertex)),
                  r::BufferUsage::Dynamic);

    r::vertexAttribPointer(0, 3, r::VertexType::Float, false,
                           sizeof(DebugLineVertex),
                           static_cast<std::uint32_t>(offsetof(DebugLineVertex, pos)));
    r::enableVertexAttribArray(0);

    r::vertexAttribPointer(3, 4, r::VertexType::Float, false,
                           sizeof(DebugLineVertex),
                           static_cast<std::uint32_t>(offsetof(DebugLineVertex, color)));
    r::enableVertexAttribArray(3);
    r::disableVertexAttribArray(1);
    r::disableVertexAttribArray(2);

    r::drawArrays(r::Primitive::Lines, 0,
                  static_cast<std::int32_t>(gWeaponLineVerts.size()));

    r::enable(r::Capability::DepthTest);

    gWeaponLineVerts.clear();
}

} // namespace DebugVis
