// 08 25 2026, 00 00
/* purpose
* Declares QuickHit client-side state and per-frame update for short physical
* contact weapons, including the one-tick Force Punch sphere.
* Owns input routing, attack state machine, sound restart, pose snap, and hand
* shape computation.
* Does NOT own server-authoritative damage, swept collision validation, or episode batching.
* Does NOT own packet transport, reliable gameplay events, or server rewind compensation.
* Does NOT render remote player capsules or replicate hit effects over the network.
*/

#pragma once

#include "combat/weapon-quick-hit-state.h"


struct WeaponDefinition;
struct WeaponRuntime;
class Player;
class NpcSystem;
class Camera;
struct World;

namespace WeaponQuickHit {

void startAttack(QuickHitState& state, const WeaponDefinition& def,
                 Player& owner, Camera& camera);

void update(QuickHitState& state, const WeaponDefinition& def,
            WeaponRuntime& runtime, Player& owner,
            NpcSystem& npcs, const Camera& camera,
            const World& world, float dt);

Capsule computeArmCapsule(const Player& owner, const WeaponDefinition& def);

} // namespace WeaponQuickHit
