#pragma once

// Cosmetic attachment types owned by avatar.h. Kept header-light so Player.h
// can carry CosmeticSlot without pulling the full AvatarSystem and autosave
// headers into every Player translation unit.
#include <string>

#include <glm/glm.hpp>

struct CosmeticTexture {
    std::string image;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float rotation = 0.0f;
    glm::vec3 color{1.0f};
    float brightness = 1.0f;
    float opacity = 1.0f;
};

struct CosmeticSlot {
    // Legacy fields remain readable so existing avatar.json files keep working.
    std::string slot;        // e.g. "head", "torso", "arms", "legs" (UI category)
    std::string choice;      // e.g. "halo", "horns", "none" (GLB filename)
    std::string attachTo;    // body part to attach to: "root", "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"
    glm::vec3 offset{0.0f};  // position offset relative to attachment point
    glm::vec3 rotation{0.0f}; // euler angles in degrees
    glm::vec3 scale{1.0f};   // scale multiplier
    glm::vec3 color{1.0f};   // RGB tint

    // V3 instance fields: one avatar may contain any number of cosmetics.
    std::string id;
    std::string type;
    std::string glb;
    bool enabled = true;
    std::string anchorPart;
    CosmeticTexture texture;
};
