// 2026-12-26
// Per-player model/render/collision geometry state and geometry vocabulary.
// Kept out of player.h so model, mesh, collider, and physics-body types are
// included only by the translation units that actually use Player geometry.
#pragma once

#include <array>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>

#include "map/map-mesh-types.h"
#include "physics/collision-primitives.h"
#include "physics/physics-body-types.h"

struct PlayerOrigin {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
};

struct MovementCapsule {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f};
    float radius = 0.0f;
    float height = 0.0f;
};

struct PerfectPoseSkeleton {
    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
};

// Strip a Blender ".NNN" duplicate suffix (for example "torso.184",
// "leftLeg.001", "plrOrigin.091") so body parts are identified by base name.
std::string playerBodyPartBaseName(const std::string& name);

struct PhysicalBodyPart {
    std::string name;
    int nodeIndex = -1;
    Collider collider;
    ProceduralPose pose;
    ProceduralPose perfectPose;
    SpringState translationSpring;
    SpringState rotationSpring;
    glm::mat4 worldTransform{1.0f};
    glm::mat4 previousWorldTransform{1.0f};
    bool hasPreviousWorldTransform = false;
    // Procedural nested damage layers. Index 0 is the visible skin (the
    // original part mesh); 1 is meat and 2 is bone. Built at model-load time by
    // shrinking the source mesh toward the part center.
    std::array<Mesh, 3> layerMeshes{};
    // Recent local-space bullet tunnels used by the actor shader to punch
    // holes through the skin/meat/bone layers.
    static constexpr int kMaxDamageHoles = 4;
    std::array<glm::vec4, kMaxDamageHoles> damageHoles{}; // xyz local, w radius
    int damageHoleCount = 0;
    bool damageHoleThrough = false;
};

struct PhysicalBody {
    std::vector<PhysicalBodyPart> parts;
    std::vector<Mesh> partMeshes;
    // Additional animated body parts (rig extras, random-avatar meshes, and
    // monsters). They participate in world containment and hit validation when
    // they carry collision triangles.
    std::vector<PhysicalBodyPart> extraParts;
    std::vector<Mesh> extraPartMeshes;
};

// Mutable per-player geometry copied from the immutable CachedPlayerModel.
// Kept in one contiguous allocation so fixed-tick physics pays one indirection
// at the Player boundary, not one per body part or field.
struct PlayerGeometryState {
    Mesh renderMesh;
    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
    std::vector<Collider> bodyColliders;
    std::vector<BodyPart> bodyParts;
    std::vector<Mesh> bodyPartMeshes;
    PlayerOrigin origin;
    MovementCapsule movementCapsule;
    PerfectPoseSkeleton perfectPoseSkeleton;
    PhysicalBody physicalBody;
};
