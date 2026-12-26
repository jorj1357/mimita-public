// 2026-12-26
// Basic collision geometry primitives shared by physics, map, and actors.
#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

struct Capsule
{
    glm::vec3 a;
    glm::vec3 b;
    float r;
};

struct CollisionTriangle
{
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
    glm::vec3 c{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
};

struct SweepHit
{
    bool hit = false;
    float time = 1.0f;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    int triangleIndex = -1;
    uint32_t entityId = 0;
    glm::vec3 surfaceVelocity{0.0f};
    std::string colliderName;
};

struct Contact
{
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float penetration = 0.0f;
    int triangleIndex = -1;
};

struct AABB {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
};

// Conservative triangle-oriented prism used only for broadphase rejection.
// The original CollisionTriangle remains the authoritative collision shape.
struct CollisionTriangleOBB
{
    glm::vec3 origin{0.0f};
    glm::vec3 axisU{1.0f, 0.0f, 0.0f};
    glm::vec3 axisV{0.0f, 1.0f, 0.0f};
    glm::vec3 axisN{0.0f, 0.0f, 1.0f};
    glm::vec3 localMin{0.0f};
    glm::vec3 localMax{0.0f};
    bool valid = false;
};

struct CollisionSmoothEdge
{
    int triangleA = -1;
    int edgeA = -1;
    int triangleB = -1;
    int edgeB = -1;
    glm::vec3 normalA{0.0f};
    glm::vec3 normalB{0.0f};
};

struct CollisionSmoothVertex
{
    glm::vec3 normal{0.0f};
    float minAlignment = 1.0f;
};
