#pragma once

#include <glm/glm.hpp>

// Presentation-only world occlusion for the Rocket League chase camera.
// This owner never changes camera positioning, collision, or simulation state.
// The renderer turns sightline tubes from the final camera pose to the car and
// ball into local screen-door transparency in the opaque world shader.
namespace CameraWorldOcclusion
{
struct FrameState
{
    bool enabled = false;
    float strength = 0.0f;
    float obstructionDistanceMeters = 0.45f;
    float proximityDistanceMeters = 0.75f;
    float minimumOpacity = 0.0f;
    float maximumOpacity = 1.0f;
    int categoryMask = 0;
    glm::vec3 camera{0.0f};
    glm::vec3 targets[2]{};
    int targetCount = 0;
};

// Called by the vehicle camera after its pose is final for this frame.
void setTargets(const glm::vec3& camera, const glm::vec3& car,
                const glm::vec3& ball, bool hasBall, bool active);
void clearTargets();

// Called once per rendered world frame. Loads the live JSON config and eases
// the presentation fade in/out. The returned values are shader inputs only.
void update(float dt);
const FrameState& frame();
const char* configPath();
}
