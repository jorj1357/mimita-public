// 2026-12-26
// Weapon collision debug/runtime configuration shapes. Kept out of player.h so
// Player only needs an opaque handle with deep-copy value semantics.
#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "combat/weapon-bounce-mode.h"

struct WeaponColliderDebugSphere {
    enum class SourceType {
        JsonSphere,
        CapsuleSample,
        GeneratedProbe
    };

    std::string name;
    glm::vec3 currentCenter;
    glm::vec3 previousCenter;
    glm::vec3 sweepDelta;  // currentCenter - previousCenter, for collision solver
    float radius = 0.0f;
    bool collidesWithWorld = true;
    SourceType sourceType = SourceType::JsonSphere;
};

struct WeaponColliderDebugCapsule {
    glm::vec3 currentStart;
    glm::vec3 currentEnd;
    glm::vec3 previousStart;
    glm::vec3 previousEnd;
    float radius = 0.0f;
    bool enabled = false;
};

struct WeaponColliderDebugBox {
    std::string name;
    glm::vec3 center{0.0f};
    glm::vec3 halfSize{0.0f};
    glm::vec3 scale{1.0f};
    glm::vec3 rotationDegrees{0.0f};
    bool enabled = false;
};

struct WeaponCollisionRuntimeDebug {
    std::vector<WeaponColliderDebugSphere> spheres;
    WeaponColliderDebugCapsule capsule;                  // primary capsule (backward compat)
    std::vector<WeaponColliderDebugCapsule> capsules;    // all capsules from JSON config
    std::vector<WeaponColliderDebugBox> boxes;            // all boxes from JSON config
    std::string weaponId;
    bool valid = false;
    bool visibleFromConfig = false;  // from weaponcollisions.json "visible" field
    bool fromJsonConfig = false; // true when JSON config drives this data
    bool capsuleMode = false;    // true = smooth capsule collision (default), false = JSON spheres
    bool usesJsonMesh = false;   // true = weaponColliderMesh is generated from weaponcollisions.json
    float collisionSkin = 0.04f; // per-weapon skin from config, defaults to 0.04
    // Weapon collision response mode from weaponcollisions.json.
    WeaponBounceMode bounceMode = WeaponBounceMode::InheritActor;
    // Used only when bounceMode == WeaponBounceMode::Custom.
    float playerBounce = 0.0f;
};
