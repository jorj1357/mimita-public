// 08 17 2026, 14 20
/* purpose
* Declares local weapon-fire routing and hit-processing interfaces.
* Carries exact shot direction and surface normal into hit FX presentation.
* Does NOT implement collision, damage authority, or effect rendering.
*/
#pragma once

#include "combat/weapon-runtime-types.h"
#include "combat/weapon-definition.h"
#include "physics/collision-primitives.h"
#include <unordered_map>


class Camera;
class Player;
class Npc;
class NpcSystem;
struct World;

struct DamageContext;
struct WeaponRuntime;

namespace WeaponFire {

enum class AimHitKind {
    None,
    World,
    Npc,
    RemotePlayer,
    RemoteNpc
};

const char* aimHitKindName(AimHitKind kind);

struct AimTarget {
    glm::vec3 worldPoint;
    float cameraDistance;
    AimHitKind hitKind = AimHitKind::None;
    glm::vec3 worldNormal{0.0f, 0.0f, 1.0f};
};

struct AimSolution {
    glm::vec3 origin;
    glm::vec3 aimPoint;
    glm::vec3 direction;
    float cameraDistance;
    const char* modeName;
    AimHitKind cameraHitKind = AimHitKind::None;
    bool usesCameraTarget = false;
    glm::vec3 cameraWorldNormal{0.0f, 0.0f, 1.0f};
};

AimTarget computeAimTarget(
    const Camera& camera,
    const World& world,
    NpcSystem& npcs,
    const std::unordered_map<uint32_t, Player>* remotePlayers,
    std::unordered_map<uint32_t, Player>* remoteNpcs = nullptr
);

// Distance along the camera ray to the current crosshair/world target. The
// physical right arm converges the gun at this distance so the barrel line
// intersects what the camera sees instead of running parallel at a fixed far
// point. Local-player presentation state; set once per weapon update.
void setAimConvergenceDistance(float meters);
float aimConvergenceDistance();

AimSolution computeAim(
    const Camera& camera,
    const World& world,
    NpcSystem& npcs,
    const glm::vec3& muzzlePos,
    const glm::vec3& weaponForward,
    const std::unordered_map<uint32_t, Player>* remotePlayers,
    std::unordered_map<uint32_t, Player>* remoteNpcs = nullptr
);

void logAimDebug(const char* label, const Camera& camera, const AimSolution& aim);

RevolverShotResult tryFireHitscan(
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    const Camera& camera,
    Player& shooter,
    NpcSystem& npcs,
    const World& world,
    const glm::vec3& muzzlePos,
    const glm::vec3& muzzleDir,
    const std::unordered_map<uint32_t, Player>* remotePlayers = nullptr,
    std::unordered_map<uint32_t, Player>* remoteNpcs = nullptr
);

// Direction-based fire: NPCs provide aim direction directly instead of using a camera.
// Uses the same hit detection, damage, blood, debris, knockback pipeline.
// Scans world triangles + the target player (if provided).
RevolverShotResult tryFireHitscanDir(
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    Player& shooter,
    const World& world,
    const glm::vec3& muzzlePos,
    const glm::vec3& aimDir,
    const Player* targetPlayer = nullptr,
    float damageMultiplier = 1.0f,
    float beamThicknessOverride = -1.0f,
    bool playSound = true,
    bool skipSpread = false
);

void fireMultiPellet(
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    const Camera& camera,
    Player& shooter,
    NpcSystem& npcs,
    const World& world,
    const glm::vec3& muzzlePos,
    const glm::vec3& muzzleDir,
    const std::unordered_map<uint32_t, Player>* remotePlayers,
    RevolverShotResult& outResult,
    std::unordered_map<uint32_t, Player>* remoteNpcs = nullptr
);

void applyRecoil(
    Camera& camera,
    Player& shooter,
    const WeaponDefinition& def,
    const glm::vec3& shotDirection,
    float& inOutRecoil,
    float dt
);

glm::vec3 computeSpreadDirection(
    const glm::vec3& baseDir,
    float spreadDegrees,
    unsigned int& rngState
);

// Projectile spray helper: 0 blend = random spread, 1 blend = deterministic
// fixed pattern. The fixed pattern deliberately trends up-left for recoil tests.
glm::vec3 computeConfiguredProjectileDirection(
    const WeaponDefinition& def,
    WeaponRuntime& runtime,
    const glm::vec3& baseDir
);

int applyDamageToEntity(
    const DamageContext& ctx,
    Npc& victim,
    const WeaponDefinition& def,
    Player& shooter,
    NpcSystem& npcs,
    const glm::vec3& muzzlePos,
    const glm::vec3& shotDirection,
    bool spawnDamageNumber = true
);

struct BeamCollisionResult {
    float nearest;
    bool hitWorld;
    glm::vec3 worldNormal;
    Npc* victim;
    std::string hitPart;
    glm::vec3 hitNormal;
    float localHeight;
    uint32_t remoteTargetId;
    Player* remoteVictim;
    // Remote NPC replicas are hit-tested like remote players so the local
    // predicted tracer stops on the visible NPC instead of the wall behind it.
    uint32_t remoteNpcTargetId;
    Player* remoteNpcVictim;

    // Exact surface contact point (on the triangle/entity surface)
    glm::vec3 hitPosition{0.0f};
    // Center of the swept sphere at first contact
    glm::vec3 sweepCenterPosition{0.0f};
};

BeamCollisionResult collideBeam(
    const glm::vec3& origin,
    const glm::vec3& direction,
    float maxDistance,
    float beamThickness,
    const World& world,
    NpcSystem* npcs,
    const std::unordered_map<uint32_t, Player>* remotePlayers,
    const Player* targetPlayer,
    bool skipWorldCollision = false,
    std::unordered_map<uint32_t, Player>* remoteNpcs = nullptr,
    float beamWorldThickness = 0.0f
);

bool rayTriangle(const glm::vec3& origin, const glm::vec3& direction,
                 const CollisionTriangle& tri, float& distance);

bool rayAabb(const glm::vec3& origin, const glm::vec3& direction,
             const glm::vec3& mn, const glm::vec3& mx,
             float& distance, glm::vec3& normal);

void processNpcHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    Npc& victim,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& shotDirection,
    float nearest,
    Player& shooter,
    NpcSystem& npcs,
    const glm::vec3& muzzlePos,
    const glm::vec3& muzzleDir);

void processRemotePlayerHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& shotDirection,
    float nearest,
    Player& shooter,
    uint32_t remoteTargetId,
    Player* remoteVictim);

// Remote NPC hit feedback is locally predicted: the client shows the hitmarker,
// blood, and (on a lethal predicted hit) the death immediately. The server's
// NpcDamageEvent remains authoritative for real damage/kill and reconciles the
// prediction (suppressing duplicates and rolling back if the server disagrees).
void processRemoteNpcHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& shotDirection,
    float nearest,
    Player& shooter,
    uint32_t remoteNpcTargetId,
    Player* remoteNpc);

// Instant predicted hit feedback for a remote target hit by a locally-predicted
// explosion: hitmarker + hit sound + damage number + HP bar (+ predicted death
// when predict_deaths is on). The server's reliable DamageConfirmedEvent
// reconciles/rolls it back, exactly like a hitscan prediction.
void processRemoteBlastHitFeedback(
    const WeaponDefinition& def,
    const glm::vec3& hitEnd,
    const glm::vec3& blastDir,
    const std::string& shooterName,
    uint32_t targetId,
    bool isNpc,
    Player& target,
    int damage,
    uint32_t predictionSerial = 0);

void processPlayerHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& shotDirection,
    float nearest,
    Player& shooter,
    Player* targetPlayer,
    float damageMultiplier = 1.0f);

void processWorldHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const glm::vec3& hitEnd,
    const glm::vec3& worldNormal,
    const glm::vec3& shotDirection,
    const std::string& shooterName);

float computeFalloffDamage(
    const WeaponDefinition& def,
    const std::string& hitPart,
    float nearest,
    int& outDamage);

void processMultiPelletNpcHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    Npc& victim,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& pelletDir,
    float pelletNearest,
    Player& shooter,
    NpcSystem& npcs,
    const glm::vec3& muzzlePos,
    float& accumulatedDamage,
    bool& anyHitEntity,
    uint32_t& lastTargetId,
    glm::vec3& accumulatedKnockback,
    float& nearestPelletDist,
    glm::vec3& lastPelletEnd,
    glm::vec3& lastHitNormal);

void processMultiPelletRemoteHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& pelletDir,
    float pelletNearest,
    Player& shooter,
    uint32_t pelletRemoteTargetId,
    float& accumulatedDamage,
    bool& anyHitEntity,
    uint32_t& lastTargetId,
    glm::vec3& accumulatedKnockback,
    float& nearestPelletDist,
    glm::vec3& lastPelletEnd,
    glm::vec3& lastHitNormal,
    const std::string& victimName);
void processMultiPelletRemoteNpcHit(
    RevolverShotResult& result,
    const WeaponDefinition& def,
    const std::string& hitPart,
    const glm::vec3& hitNormal,
    const glm::vec3& hitEnd,
    const glm::vec3& pelletDir,
    float pelletNearest,
    Player& shooter,
    uint32_t pelletRemoteNpcTargetId,
    float& accumulatedDamage,
    bool& anyHitEntity,
    uint32_t& lastTargetId,
    glm::vec3& accumulatedKnockback,
    float& nearestPelletDist,
    glm::vec3& lastPelletEnd,
    glm::vec3& lastHitNormal);

void processMultiPelletWorldHit(
    const WeaponDefinition& def,
    const glm::vec3& hitEnd,
    const glm::vec3& worldNml,
    const glm::vec3& pelletDir,
    float pelletNearest,
    Player& shooter,
    bool& anyHitWorld,
    float& nearestPelletDist,
    glm::vec3& lastPelletEnd,
    glm::vec3& lastHitNormal);

void finalizeMultiPelletResult(
    RevolverShotResult& outResult,
    const glm::vec3& muzzlePos,
    const glm::vec3& lastPelletEnd,
    const glm::vec3& lastHitNormal,
    float accumulatedDamage,
    bool anyHitEntity,
    bool anyHitWorld,
    uint32_t lastTargetId,
    const glm::vec3& accumulatedKnockback,
    int totalPellets,
    const WeaponDefinition& def,
    Player& shooter);

void setWeaponDebug(bool enabled);
bool weaponDebugEnabled();

} // namespace WeaponFire
