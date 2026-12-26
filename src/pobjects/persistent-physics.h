#pragma once

#include "physics/collision-primitives.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct World;
class Player;
class NpcSystem;
class Camera;
struct WeaponDefinition;
struct WeaponRuntime;

enum class PersistentShape : uint8_t {
    Sphere,
    Cylinder,
    Box,
    Capsule
};

struct PersistentPhysicsConfig {
    PersistentShape shape = PersistentShape::Sphere;
    float radius = 0.3f;
    float height = 0.6f;
    float mass = 1.0f;
    float gravity = 30.0f;
    float drag = 0.3f;
    float angularDrag = 0.5f;
    float restitution = 0.25f;
    float friction = 0.6f;
    float maxLinearVelocity = 50.0f;
    float maxAngularVelocity = 25.0f;
    float sleepVelocity = 0.05f;
    float sleepAngular = 0.03f;
    float sleepTime = 0.8f;
    float lifetime = 0.0f;
    bool explodeOnContact = false;
    bool collideWithPlayer = true;
    bool collideWithNpcs = true;
    bool collideWithWorld = true;
    float explosionRadius = 8.0f;
    float explosionDamage = 150.0f;
    // Negative keeps the legacy exponential curve; non-negative is the edge
    // damage used by center->edge interpolation (frag: 1000/25).
    float explosionEdgeDamage = -1.0f;
    float explosionKnockback = 160.0f;
    float explosionSelfKnockbackMul = 0.0f;
    float explosionSelfDamageMul = 1.0f;
    float splashExponent = 2.0f;
    float armingDistance = 0.0f;
    float armingTime = 0.0f;
    float minBounceSpeed = 0.1f;
    int maxBounceCount = 0;
    std::string explosionSound = "weapon/bomb/explosion2";
    std::string spawnSound;
    glm::vec4 renderColor{0.3f, 0.7f, 0.2f, 0.7f};
};

struct PersistentPhysicsObject {
    uint32_t id = 0;
    uint32_t ownerId = 0;
    std::string ownerName;
    PersistentPhysicsConfig cfg;

    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity{0.0f};

    float age = 0.0f;
    int bounceCount = 0;
    bool exploded = false;
    bool sleeping = false;
    float sleepTimer = 0.0f;
    bool alive = false;
    bool worldTouched = false;
    bool ownerIgnored = false;
    float distFromOwner = 0.0f;

    std::string weaponId;
};

class PersistentPhysicsSystem {
public:
    static PersistentPhysicsSystem& instance();

    uint32_t spawn(const PersistentPhysicsConfig& cfg,
                    const glm::vec3& position,
                    const glm::vec3& velocity,
                    const glm::vec3& angularVelocity,
                    uint32_t ownerId,
                    const std::string& ownerName,
                    const std::string& weaponId,
                    const glm::vec3& ownerPos = glm::vec3(0.0f));

    void update(float dt, const World& world, Player& player, NpcSystem& npcs, class Camera* camera = nullptr);
    void render(const Camera& camera) const;

    void clear();
    void destroy(uint32_t id);

    const std::vector<PersistentPhysicsObject>& objects() const { return mObjects; }
    std::vector<PersistentPhysicsObject>& objects() { return mObjects; }

private:
    PersistentPhysicsSystem() = default;

    void physicsStep(PersistentPhysicsObject& obj, float dt, const World& world,
                     uint64_t tick);
    void checkCollisions(PersistentPhysicsObject& obj, float dt, const World& world,
                         Player& player, NpcSystem& npcs, uint64_t tick);
    void doExplosion(PersistentPhysicsObject& obj, const World& world, Player& player, NpcSystem& npcs, class Camera* camera);
    void renderPrimitive(const PersistentPhysicsObject& obj, const Camera& camera) const;

    uint32_t mNextId = 1;
    std::vector<PersistentPhysicsObject> mObjects;
};
