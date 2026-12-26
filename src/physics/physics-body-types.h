// 2026-12-26
// Rigid/body part physics data structures built on collision primitives.
#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "physics/collision-primitives.h"

struct TransformNode
{
    std::string name;
    int parent = -1;
    std::vector<int> children;
    glm::mat4 localTransform{1.0f};
    glm::mat4 worldTransform{1.0f};
};

struct Force
{
    glm::vec3 vector{0.0f};
    glm::vec3 point{0.0f};
    float strength = 0.0f;
};

struct Collider
{
    std::string name;
    std::vector<CollisionTriangle> triangles;
    std::vector<glm::vec3> samplePoints;
    glm::vec3 localMin{0.0f};
    glm::vec3 localMax{0.0f};
};

struct SpringState
{
    glm::vec3 value{0.0f};
    glm::vec3 velocity{0.0f};
};

struct ProceduralPose
{
    glm::vec3 translation{0.0f};
    glm::vec3 rotationEuler{0.0f};
    glm::vec3 scale{1.0f};
};

struct BodyPart
{
    std::string name;
    int nodeIndex = -1;
    Collider collider;
    ProceduralPose pose;
    SpringState translationSpring;
    SpringState rotationSpring;
};

struct PhysicsBody
{
    TransformNode transform;
    std::vector<Collider> colliders;
    std::vector<Force> forces;
    glm::vec3 velocity{0.0f};
    float mass = 1.0f;
};
