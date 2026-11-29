#pragma once

#include <glm/glm.hpp>

struct World;
class Player;
class Npc;
class NpcSystem;
class Camera;

namespace NpcCombat {

// Effective-unlimited firing range: NPCs never idle purely because a target is
// far away. The weapon hitscan/projectile still has its own range, so damage
// only lands within reach while the NPC always attempts to fire.
constexpr float kNpcFiringRangeCap = 999999.0f;
inline bool npcFiringRangeBlocked(float targetDistance)
{
    return targetDistance > kNpcFiringRangeCap;
}

// Single source of truth for the NPC eye/muzzle height above the body origin.
// LOS rays, hitscan origins, and broadcast fire origins all use this offset so
// "the NPC fires from where it looks" stays consistent everywhere.
inline glm::vec3 npcMuzzleOffset()
{
    return glm::vec3(0.0f, 0.0f, 0.8f);
}

bool tryFire(Npc& npc, const World& world, Player& player, float dt);

// Rocket-jump self-launch. Aiming at a point below and slightly behind the
// feet and marking the shot fired reuses the normal server projectile spawn:
// the explosion applies the existing self-damage and knockback. Returns false
// when the actor has no rocket weapon, no ammo, is reloading, has too little
// health, or is on cooldown.
bool trySelfLaunch(Npc& npc, const World& world, float dt);

glm::vec3 applyAimError(const Npc& npc, glm::vec3 aimDir, float errorDeg);

float aimErrorDegrees(float difficulty);
// Effective aim error for the actor: the role behavior profile override when
// present, otherwise the difficulty-derived value.
float effectiveAimErrorDegrees(const Npc& npc);
float maxAngularErrorForAccuracy(float acc);

bool rayCapsule(const glm::vec3& origin, const glm::vec3& dir,
                const glm::vec3& a, const glm::vec3& b, float radius,
                float& outDist, glm::vec3& outNormal);

} // namespace NpcCombat
