// C:\important\quiet\n\mimita-public\mimita-public\src\debug\debug-visuals.h
// dec 24 2025
/**
 * purpose
 * header for debug visals file 
 */

// 08 17 2026, 13 30
/* purpose
* Declares debug geometry helpers used by gameplay and diagnostics.
* Provides oriented primitives so local shape dimensions can be rotated safely.
* Keeps rendering details behind the DebugVis API.
* Does NOT own gameplay effects, hit detection, or effect configuration.
*/
#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>

// forward declatrions so we can use them elsewhere i think idk 
// jan 30 2026 
class Player;
class Camera;
class World;   // forward declare
struct CollisionTriangle;
struct Capsule;

extern bool gDebugVisEnabled;

struct DebugColors {
    glm::vec3 playerCapsule   = {1.0f, 0.0f, 0.0f}; // red
    glm::vec3 collisionBox    = {1.0f, 1.0f, 0.0f}; // yellow
    glm::vec3 worldChunks     = {0.0f, 1.0f, 0.0f}; // green
    glm::vec3 lookVector      = {0.0f, 0.5f, 1.0f}; // blue
};

namespace DebugVis {
    void init(GLFWwindow* win);
    void loadConfig();
    void saveConfig();
    void setMasterEnabled(bool enabled);
    bool masterEnabled();
    void update();                 // applies wireframe mode from config
    bool enabled();
    bool physics();
    bool ui();
    bool render();
    bool collision();
    bool wireframe();
    bool normals();
    bool bounds();
    bool uvChecker();
    bool lightingOnly();
    bool texturesOnly();
    bool aoOnly();
    bool playerArchitecture();
    int shaderDebugView();

    const DebugColors& colors();

    struct CollisionEvent {
        enum class Type {
            Sweep,
            Hit,
            Contact,
            Depenetration,
            Movement,
            GroundNormal,
            Triangle,
            ChunkBounds
        };

        Type type = Type::Sweep;
        glm::vec3 a{0.0f};
        glm::vec3 b{0.0f};
        glm::vec3 c{0.0f};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
        float amount = 0.0f;
        int triangleIndex = -1;
        std::string label;
    };

    void beginCollisionFrame();
    void recordCollisionEvent(const CollisionEvent& event);
    void recordSweep(glm::vec3 from, glm::vec3 to, const char* label = "");
    void recordHit(glm::vec3 point, glm::vec3 normal, int triangleIndex = -1, const char* label = "");
    void recordContact(glm::vec3 point, glm::vec3 normal, float penetration, int triangleIndex = -1, const char* label = "");
    void recordDepenetration(glm::vec3 from, glm::vec3 push, const char* label = "");
    void recordMovement(glm::vec3 from, glm::vec3 move, const char* label = "");
    void recordGroundNormal(glm::vec3 point, glm::vec3 normal, const char* label = "");
    void recordTriangle(const CollisionTriangle& tri, int triangleIndex = -1, const char* label = "");

    struct NpcDebugInfo {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        glm::vec3 acceleration{0.0f};
        glm::vec3 targetPosition{0.0f};
        glm::vec3 moveDirection{0.0f};
        glm::vec3 pathTarget{0.0f};
        std::string action;
        float difficulty = 0.0f;
        float awarenessRadius = 0.0f;
        float finalSpeed = 0.0f;
        bool onFloor = false;
        bool hasTarget = false;
    };

    void drawNpcDebugStuff(const std::vector<NpcDebugInfo>& npcs,
                           const Camera& camera);

    // Debug drawing primitives (for dev tools)
    void drawWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color);
    void drawLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color);
    void drawWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color);
    void drawWorldLabelFaded(glm::vec3 worldPos, const char* text, glm::vec4 color,
                             float nearAlpha = 0.5f, float farDistance = 50.0f);
    void drawDiagnosticWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color);
    void drawDiagnosticLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color);
    void drawDiagnosticWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color);
    void drawPointCross(const Camera& camera, glm::vec3 p, float size, glm::vec4 color);
    void drawWireBox(const Camera& camera, glm::vec3 center, glm::vec3 halfSize, glm::vec4 color);

    // Solid filled decal (not gated behind masterEnabled — for production particles/blood)
    // Changed from debug-only wireframe to solid triangle decal, jun 6 2026
    void drawFilledDecal(const Camera& camera, glm::vec3 position, glm::vec3 normal, float radius, glm::vec4 color);
    void drawBloodDecal(const Camera& camera, glm::vec3 position, glm::vec3 normal,
                        float radius, float rotation, float stretch, glm::vec4 color);
    void drawFilledBillboard(const Camera& camera, glm::vec3 position, float size,
                             float rotation, float stretch, glm::vec4 color);
    
    // Camera-inside volume overlays. World volumes submit a tint when the
    // camera is inside their radius; volumes may also request the HUD layer.
    // Reset once per rendered frame, then draw the world overlay after world
    // geometry and the HUD overlay after the HUD pass.
    void resetCameraVolumeOverlays();
    void submitCameraVolumeOverlay(const Camera& camera, glm::vec3 center,
                                   float radius, glm::vec4 color,
                                   bool includeHud);
    bool cameraVolumeOverlay(bool hud, glm::vec4& out);

    // Solid filled sphere (for production particles — footsteps, dash)
    void drawFilledSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color, glm::vec3 scale = glm::vec3(1.0f));
    // Opaque world volume sphere: depth-tested AND depth-writing so it truly
    // occludes world/actors behind it (used by smoke).
    void drawSolidSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color, glm::vec3 scale = glm::vec3(1.0f));
    void drawFilledSphereOriented(const Camera& camera, glm::vec3 center, glm::vec3 direction,
                                  float radius, glm::vec4 color, glm::vec3 scale,
                                  const char* localAxis = "+Z");

    // World-space billboard crosshair (four arms + dot, camera-facing)
    void drawCrosshairBillboard(const Camera& camera, glm::vec3 position,
                                float size, float gap, float thickness,
                                bool showDot, glm::vec4 color);

    // Always-on-top overlay version (depth-test disabled)
    void drawCrosshairBillboardOverlay(const Camera& camera, glm::vec3 position,
                                       float size, float gap, float thickness,
                                       bool showDot, glm::vec4 color);
    void drawFilledCylinder(const Camera& camera, glm::vec3 center, glm::vec3 axis, float radius, float height, glm::vec4 color);
    // Always-on-top gizmo primitives (depth test disabled). Shared by the map,
    // actor, animation and camera manipulators so handles never disappear
    // behind the object they manipulate.
    void drawOverlayFilledSphere(const Camera& camera, glm::vec3 center,
                                 float radius, glm::vec4 color);
    void drawOverlayFilledBeam(const Camera& camera, glm::vec3 start,
                               glm::vec3 end, float thickness, glm::vec4 color);
    void drawFilledShockwave(const Camera& camera, glm::vec3 center, glm::vec3 normal,
                             float radius, float height, int points, float pointLength,
                             float rotationDegrees, glm::vec4 color);
    void drawFilledBeam(const Camera& camera, glm::vec3 start, glm::vec3 end, float thickness, glm::vec4 color);
    void drawFilledBox(const Camera& camera, glm::vec3 center, glm::vec3 halfSize, glm::vec4 color, glm::vec3 rotationEuler = glm::vec3(0.0f));
    
    // Weapon collision visuals: draw calls that bypass DEBUG_VISUALS_MASTER gate
    // so weapon_collision_visuals works independently of other debug flags.
    void drawWeaponWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color);
    void drawWeaponLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color);
    void drawWeaponCapsuleWire(const Camera& camera, const Capsule& c, glm::vec4 color);
    void drawWeaponWireBox(const Camera& camera, const glm::mat4& weaponTransform,
                           glm::vec3 center, glm::vec3 halfSize, glm::vec3 scale,
                           glm::vec3 rotationDegrees, glm::vec4 color);
    void flushWeaponLines(const Camera& camera);

    // Flush production VFX triangles (beams, blood, impacts, debris)
    // NOT gated behind debug flags — always renders
    void flushTris(const Camera& camera);

    // Flush overlay triangles (always-on-top, depth-test disabled)
    void flushOverlayTris(const Camera& camera);

    // World to screen projection
    bool projectToScreen(const Camera& camera, glm::vec3 worldPos, float& x, float& y);
    // Projection for interaction math where the point may be outside the
    // visible NDC range (for example a long gizmo axis endpoint).
    bool projectToScreenUnclamped(const Camera& camera, glm::vec3 worldPos,
                                  float& x, float& y);
}


// goes here or in world.h? idk jan 30 2026 
struct ChunkDebug {
    glm::vec3 min;
    glm::vec3 max;
};

void drawDebugStuff(const Player& player,
                    const Camera& camera,
                    const World& world);

// Camera axis debug visualization (red=right, green=up, blue=forward)
// Toggle with: cam_axis_debug 1|0
extern bool gCamAxisDebug;



