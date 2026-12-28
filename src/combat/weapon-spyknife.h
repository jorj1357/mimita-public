// 08 31 2026, 00 00
/* purpose
* Declares SpyKnife client-side state with swept-OBB blade hitbox.
* Oriented box collision runs at 60Hz tick rate, not per-frame.
* Force-based damage: speed + angle + directness determine damage.
* Box is welded to the knife model orientation via weapon capsule axes.
* Does NOT own server-authoritative damage validation or packet transport.
*/

#pragma once

#include "combat/weapon-spyknife-state.h"


struct WeaponDefinition;
struct WeaponRuntime;
class Player;
class NpcSystem;
class Camera;
struct World;

namespace WeaponSpyKnife {

void startSwing(SpyKnifeState& state, const WeaponDefinition& def,
                Player& owner, Camera& camera);

void update(SpyKnifeState& state, const WeaponDefinition& def,
            WeaponRuntime& runtime, Player& owner,
            std::unordered_map<uint32_t, Player>* remotePlayers,
            std::unordered_map<uint32_t, Player>* remoteNpcs,
            const Camera& camera,
            const World& world, float dt);

std::vector<SpyKnifeHitResult> collectRemoteHits(SpyKnifeState& state);

} // namespace WeaponSpyKnife
