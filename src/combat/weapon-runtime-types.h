// 2026-12-26
// Per-player weapon runtime, damage context, and shot result types.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include <glm/glm.hpp>

struct WeaponDefinition;

struct WeaponRuntime {
    int currentAmmo = 0;
    int reserveAmmo = 0;
    int pendingReloadRounds = 0;

    float fireCooldown = 0.0f;
    float reloadTimer = 0.0f;
    float shootEffectTimer = 0.0f;
    float reloadBufferTimer = 0.0f;

    bool isReloading = false;
    bool isCharging = false;
    float chargeAmount = 0.0f;

    uint32_t authoritativeStateRevision = 0;
    uint32_t authoritativeSpawnGeneration = 0;

    struct GodballState {
        uint32_t ballEntityId = 0;
        glm::vec3 ballPosition{0.0f};
        glm::vec3 ballVelocity{0.0f};
        bool ballSpawned = false;
        float overlapDamageTimer = 0.0f;
        std::unordered_map<uint32_t, float> targetCooldowns;
    } godball;

    std::unordered_map<std::string, float> customFloats;
    std::unordered_map<std::string, glm::vec3> customVec3s;

    void reset(const WeaponDefinition& def);
};



struct DamageContext {
    float baseDamage;
    float distance;
    float angleFactor;
    std::string bodyPart;
    glm::vec3 hitPosition;
    glm::vec3 hitNormal;
    glm::vec3 shotDirection;
    uint32_t shooterId;
    std::string shooterName;
};

enum class AudioEventType {
    Shoot,
    Reload,
    DryFire,
    Equip,
    HitWorld,
    HitEntity
};

enum class WeaponFireBlockReason {
    None,
    EmptyClip,
    Reloading,
    Cooldown
};

// A client-local per-target hitscan result. The client sends this with the
// attack request so the server can validate and adopt the exact aggregate the
// shooter saw instead of re-simulating a different pellet result.
struct ShotClaim {
    uint32_t targetId = 0;
    glm::vec3 hitPosition{0.0f};
    int damage = 0;
    uint8_t pelletHits = 0;
    uint8_t bodyPart = 0; // 0=none 1=head 2=torso 3=leg
};

constexpr int MAX_SHOT_CLAIMS = 8;

struct RevolverShotResult {
    bool fired = false;
    WeaponFireBlockReason blockedReason = WeaponFireBlockReason::None;
    bool hitEntity = false;
    glm::vec3 start{0.0f};
    glm::vec3 end{0.0f};
    // The actual fired direction (aim.direction / camera forward in camforward
    // mode), kept separate from the hit geometry so network requests always
    // send the real aim direction instead of one derived from a contact point.
    glm::vec3 direction{0.0f};
    std::string bodyPart;
    float damage = 0.0f;
    uint32_t targetId = 0;
    bool targetIsRemotePlayer = false;
    bool targetIsRemoteNpc = false;
    bool hitWorld = false;
    glm::vec3 hitNormal{0.0f};
    glm::vec3 knockbackImpulse{0.0f};
    bool autoReloadTriggered = false;  // set when fire() starts auto-reload on empty
    // Per-target local claims, sent to the server for validated client-first
    // damage. Multi-pellet weapons record every target the blast touched.
    ShotClaim claimedHits[MAX_SHOT_CLAIMS];
    uint8_t claimedHitCount = 0;
};
