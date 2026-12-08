// C:\important\go away v5\s\mimita-v5\src\camera.h

#pragma once

#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>

struct World;

inline float CAMERA_SENS = 0.15f;

class Camera {
public:
    struct CameraSwayState {
        glm::vec2 offset{0.0f}; // pitch, roll in degrees
        glm::vec2 velocity{0.0f};
    };
// z is up dec 19 2025 
glm::vec3 pos{0, 0, 0};
glm::vec3 front{0, 1, 0};
// Mouse-controlled desired direction, kept separate when the rendered camera
// follows a physical head orientation.
glm::vec3 lookWishFront{0, 1, 0};
glm::vec3 lookWishUp{0, 0, 1};
glm::vec3 up{0, 0, 1};
glm::vec3 right{1, 0, 0};

float yaw = -90.0f;
float pitch = 10.0f;
float punchPitch = 0.0f;
float punchYaw = 0.0f;
float weaponRecoilPitch = 0.0f;
float weaponRecoilYaw = 0.0f;
float fov = 100.0f;
    float roll = 0.0f;
    CameraSwayState sway;
bool firstMouse = true;
bool ignoreHostMouse = false;
// dec 19 2025 make this work with main.cpp window dimensions 
double lastX = 400, lastY = 300;
double lastMouseInputTime = -1.0;

    bool thirdPerson = true;

    void updateVectors(); 
    void decayPunch(float dt, float decayRate = 12.0f);
    void addPunch(float pitchAmount, float yawAmount);
    void addWeaponRecoil(float pitchAmount, float yawAmount);
    void decayWeaponRecoil(float dt, float recoveryRate);
    void addCameraSwayImpulse(float pitchImpulse, float rollImpulse);
    void updateCameraSway(float dt, float stiffness, float damping,
                          float maxPitch, float maxRoll);
    void updateMouse(double xpos, double ypos);
    void follow(const glm::vec3& target, const glm::vec3& offset, float stiffness);
    // Vehicle chase camera: distance along the look-back tangent and height
    // along the support normal. On a wall the height pushes into the arena;
    // on a ceiling it pushes down away from the ceiling.
    void followSurface(const glm::vec3& target, const glm::vec3& surfaceUp,
                       float distance, float height);
    void smoothCollision(const glm::vec3& playerPos, const World& world, float dt, float stiffness, bool stiffnessEnabled, bool collisionEnabled, bool collisionPushEnabled = true, float collisionPushback = 0.3f);
    void applyBodycamPose(const glm::vec3& targetPosition,
                          const glm::vec3& targetFront,
                          const glm::vec3& targetUp,
                          const glm::vec3& collisionOrigin,
                          const World& world, float dt,
                          float positionResponseSeconds,
                          float rotationResponseSeconds,
                          float settleDeadbandDegrees,
                          float settlePositionMeters,
                          int settleHoldTicks,
                          bool allowSettle,
                          bool wallCollision, float probeRadiusMeters);
    void resetBodycamPose() {
        mBodycamPoseInitialized = false;
        mBodycamSettleTicks = 0;
        mBodycamSettled = false;
    }
    glm::mat4 getView() const;
    glm::mat4 getProj(float width, float height) const;

private:
    glm::vec3 mPrevCollisionPos{0.0f};
    glm::vec3 mDesiredPos{0.0f};
    bool mFirstFrame = true;
    glm::quat mBodycamRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool mBodycamPoseInitialized = false;
    int mBodycamSettleTicks = 0;
    bool mBodycamSettled = false;
};
