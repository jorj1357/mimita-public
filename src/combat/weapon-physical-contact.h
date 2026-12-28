// Physical-contact weapon execution types shared by server and client owners.
// Kept separate from hitscan tracing so server state does not pull pellet/hitscan headers.
#pragma once

#include <cstdint>

#include <glm/glm.hpp>

enum class ActorBodyPart : uint8_t;

namespace WeaponExecution {

enum class PhysicalShapeKind : uint8_t
{
    Sphere,
    Capsule
};

struct PhysicalContactShape
{
    PhysicalShapeKind kind = PhysicalShapeKind::Sphere;
    glm::vec3 previousA{0.0f};
    glm::vec3 previousB{0.0f};
    glm::vec3 currentA{0.0f};
    glm::vec3 currentB{0.0f};
    float radius = 0.5f;
};

struct PhysicalContactHit
{
    bool hit = false;
    uint32_t targetPlayerId = 0;
    uint32_t targetSpawnGeneration = 0;
    glm::vec3 hitPosition{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float distance = 0.0f;
};

struct PhysicalContactEpisode
{
    bool active = false;
    bool targetIsNpc = false;
    uint32_t targetPlayerId = 0;
    uint32_t targetSpawnGeneration = 0;
    uint32_t contactSerial = 0;
    uint32_t firstTick = 0;
    uint32_t lastSampleTick = 0;
    int accumulatedDamage = 0;
    int pendingConfirmationDamage = 0;
    int pendingHealthBefore = 0;
    int pendingHealthAfter = 0;
    bool pendingKilled = false;
    uint8_t samplesSinceConfirmation = 0;
    ActorBodyPart bodyPart = static_cast<ActorBodyPart>(0xFF);
    uint8_t partHealthAfter = 0;
    bool partDestroyed = false;
    glm::vec3 accumulatedKnockback{0.0f};
    glm::vec3 lastHitPosition{0.0f};
    glm::vec3 lastNormal{0.0f, 0.0f, 1.0f};
};

} // namespace WeaponExecution
