# Luau capability reference (generated)

Status: generated from `config/luau/capabilities.json`. Do not edit by
hand; run `python devscripts/luau-api-docs.py`. The registry is the
reviewed declaration behind the Luau dispatcher, editor completion, and
this reference. It does not claim runtime proof.

| API | Context | Owner | Authority | Proof event |
|---|---|---|---|---|
| `log.info` | server+client | `src/luau/luau-script-host.cpp` | diagnostic only | `luau.script.print` |
| `log.warn` | server+client | `src/luau/luau-script-host.cpp -> StructuredLogger` | diagnostic only | `luau.script.log` |
| `log.error` | server+client | `src/luau/luau-script-host.cpp -> StructuredLogger` | diagnostic only | `luau.script.log` |
| `world.get_time` | server+client | `src/luau/luau-script-host.cpp` | read-only | `luau.api.call` |
| `world.find_actors` | server | `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc maps` | read-only | `luau.api.call` |
| `player.input` | server | `src/luau/luau-script-host.cpp -> ServerPlayer input state` | read-only, server input state | `luau.api.call` |
| `entity.spawn_part` | server | `src/physics/physical-entity.cpp spawnPart + ImpactSystem::initializeEntity` | server-authoritative; replicated by serverReplicatePhysicalEntities | `luau.world.part_spawned` |
| `entity.remove_part` | server | `PhysicalEntitySystem::remove` | server-authoritative | `luau.world.part_removed` |
| `part.set_physics` | server | `PhysicalEntitySystem + refreshEntityMassProperties` | server-authoritative | `luau.world.part_physics` |
| `part.apply_force` | server | `src/luau/luau-script-host.cpp -> PhysicalEntitySystem` | server-authoritative force; one sampled proof event per second | `luau.world.part_force` |
| `part.get_state` | server | `src/luau/luau-script-host.cpp -> PhysicalEntitySystem` | read-only | `luau.api.call` |
| `part.impulse` | server | `applyPhysicalEntityImpulse` | server-authoritative | `luau.world.part_impulse` |
| `part.find_nearest` | server | `src/luau/luau-script-host.cpp -> PhysicalEntitySystem` | read-only | `luau.api.call` |
| `part.grab` | server | `src/luau/luau-script-host.cpp -> ConstraintSystem Spring (world anchor)` | server-authoritative | `luau.world.part_grabbed` |
| `part.set_grab_distance` | server | `src/luau/luau-script-host.cpp -> HeldPart` | server-authoritative | `luau.world.part_grab_distance` |
| `part.release` | server | `src/luau/luau-script-host.cpp -> ConstraintSystem remove` | server-authoritative | `luau.world.part_released` |
| `part.throw` | server | `ConstraintSystem release + PhysicalEntitySystem dynamic velocity + shared contact pass` | server-authoritative | `luau.world.part_thrown` |
| `actor.get_state` | server | `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc maps` | read-only | `luau.api.call` |
| `actor.apply_damage` | server | `MimitaNet::applyActorDamage (shared damage owner)` | server-authoritative; confirmed event broadcast | `luau.world.actor_damaged` |
| `ui.notify` | client | `NotificationSystem::push` | local presentation only | `luau.client.presentation` |
| `sound.broadcast` | server | `src/luau/luau-script-host.cpp -> ImpactSoundPacket -> AudioManager` | server sends presentation event; clients own playback | `luau.sound.broadcast / luau.sound.received` |
| `sound.play` | client | `audio playSound` | local presentation only | `luau.client.presentation` |
| `game.round` | server | `src/luau/luau-script-host.cpp -> server gamemode phase` | read-only, server | `luau.round.phase` |
| `game.on_round_phase` | server | `Luau script phase` | callback registration; native loop owns phase timing | `luau.round.phase.dispatch` |
| `on_tick` | server+client | `Luau script phase` | callback registration | `luau.script.started` |
| `on_interact` | server | `server input interact edge` | callback registration | `luau.trigger.fired` |
| `on_attack` | server | `server attack packet edge` | callback registration | `luau.api.call` |
| `world.get_aim_point` | server | `src/luau/luau-script-host.cpp -> rayTraverseGridCells` | read-only, server ray | `luau.api.call` |
| `world.raycast` | server | `src/luau/luau-script-host.cpp -> rayTraverseGridCells + PhysicalEntity OBB + actor capsule` | read-only, server ray | `luau.world.raycast` |
| `npc.request_goal` | server | `NpcSystem::requestGoal -> NpcGoal/NpcNavigator` | server-only, bounded duration | `luau.world.npc_goal` |
| `npc.clear_goal` | server | `NpcSystem::clearGoal` | server-only | `luau.world.npc_goal_cleared` |
| `profile.get` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles` | server-only read of the server-accepted session profile | `luau.profile.read` |
| `profile.grant` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::storeSessionProfile` | server-only audited reward grant; positive deltas and a reason/source event are required | `luau.profile.grant` |
| `profile.save` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::enqueueSessionSave` | server-only; queues an atomic profiles-server save of the accepted session profile on the store worker | `luau.profile.save.complete` |
| `profile.load` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::enqueueSessionLoad` | server-only; queues an accepted-profile load that applies one complete monotonic revision to the bound session | `luau.profile.load.complete` |
| `reward.on_kill` | server | `src/luau/luau-script-host.cpp -> src/network/server-gamemode.cpp pendingKillRewards` | server-only callback; read-only projection of the authoritative reward decision | `luau.reward.kill` |
| `reward.get_share` | server | `src/luau/luau-script-host.cpp -> serverNpcRewardShare (server-gamemode.cpp npcDamageShare)` | server-only read of the existing R-REWARD-SHARE-01 damage ledger | `luau.reward.share` |
| `shop.offers` | server | `src/luau/luau-script-host.cpp -> rpg/rpg-shop.h` | server-only read of the authored shop catalog | `luau.shop.offers` |
| `shop.purchase` | server | `src/luau/luau-script-host.cpp -> MimitaNet::handleShopRequest` | server-only request through the existing shop transaction owner; no second transaction path | `luau.shop.purchase` |
| `combat.on_hit` | server | `src/luau/luau-script-host.cpp -> src/network/server-gamemode.cpp pendingConfirmedHits` | server-only callback; read-only projection of server-confirmed damage | `luau.combat.hit` |
| `effect.spawn` | client | `src/luau/luau-script-host.cpp -> EffectPartSystem` | client presentation only; reuses the one effect owner | `luau.effect.spawn` |
| `ui.damage_number` | client | `src/luau/luau-script-host.cpp -> EffectPartSystem::spawnDamage` | client presentation only; never changes damage state | `luau.client.presentation` |
| `camera.shake` | client | `src/luau/luau-script-host.cpp -> Camera::addPunch` | client presentation only; clamped by the camera owner | `luau.client.presentation` |
| `actor.spawn` | server | `src/luau/luau-script-host.cpp -> NpcSystem::spawnNpc + finalizeServerNpcSpawn` | server-authoritative NPC spawn through the existing NPC owner | `luau.actor.spawn` |
| `actor.remove` | server | `src/luau/luau-script-host.cpp -> NpcSystem::destroySelected` | server-authoritative NPC removal through the existing NPC owner | `luau.actor.remove` |
| `actor.heal` | server | `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc health owners` | server-authoritative heal clamped to the actor's maximum health | `luau.actor.heal` |
| `npc.set_behavior` | server | `src/luau/luau-script-host.cpp -> resolveNpcBehavior + npcApplyBehaviorDifficulty` | server-authoritative behavior through the existing NPC behavior owner | `luau.npc.behavior` |
| `npc.set_loadout` | server | `src/luau/luau-script-host.cpp -> npcApplyLoadout` | server-authoritative loadout through the existing NPC owner | `luau.npc.loadout` |
| `interaction.add` | server | `src/luau/luau-script-host.cpp script-owned interaction target` | server-only runtime target; activation fires on the shared interact input edge | `luau.interaction.add` |
| `interaction.on_activate` | server | `src/luau/luau-script-host.cpp -> interact input edge` | server-only callback; receives {player, target, tag} | `luau.interaction.activate` |
| `trigger.add` | server | `src/luau/luau-script-host.cpp script-owned trigger volume` | server-only runtime volume evaluated on the fixed tick | `luau.trigger.add` |
| `trigger.on_touch` | server | `src/luau/luau-script-host.cpp -> fixed-tick volume poll` | server-only callback; receives {trigger, tag, actor, actor_type} | `luau.trigger.touch` |
| `trigger.on_leave` | server | `src/luau/luau-script-host.cpp -> fixed-tick volume poll` | server-only callback; receives {trigger, tag, actor, actor_type} | `luau.trigger.leave` |
| `environment.set` | server | `src/luau/luau-script-host.cpp -> MapConfigRegistry::environmentMutable + serverBroadcastMapConfigSnapshot` | server-authoritative authored environment; clients render through the existing environment owner | `luau.environment.set` |
| `world.set_spawn` | server | `src/luau/luau-script-host.cpp -> MimitaNet::serverGameOverrides` | server-authoritative spawn override consumed by the existing spawn owner | `luau.world.spawn` |
| `world.return_to_spawn` | server | `src/luau/luau-script-host.cpp -> serverPickSafeSpawn + beginAuthoritativeTeleport` | server-authoritative teleport through the existing spawn owner | `luau.world.return_to_spawn` |
| `entity.spawn_item` | server | `src/network/server-rpg-drops.cpp serverRpgSpawnWorldItem (R-LUAU-ITEM-01 drops owner)` | server-authoritative script-placed world item; one copy in the world until pickup/despawn | `luau.item.spawned` |
| `entity.remove_item` | server | `src/network/server-rpg-drops.cpp serverRpgRemoveWorldItem` | server-authoritative; removes the world copy without granting | `luau.item.removed` |
| `item.pickup` | server | `src/network/server-rpg-drops.cpp serverRpgPickupWorldItem + RpgProfileStore::addSessionItem` | server-authoritative atomic entity->profile move; idempotent per instance | `luau.item.pickup` |
| `item.drop` | server | `src/network/server-rpg-drops.cpp serverRpgDropItemEx + RpgProfileStore::removeSessionItem` | server-authoritative atomic profile->world move; same transaction as the Backspace item_drop path | `luau.item.dropped` |
| `profile.has_item` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles` | server-only read of the accepted session profile | `luau.api.call` |
| `profile.items` | server | `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles` | server-only read of the accepted session profile | `luau.api.call` |
| `player.grant_weapon` | server | `src/luau/luau-script-host.cpp -> ServerPlayer.ownedWeaponIds/weaponRuntimes (R-LUAU-WEAPON-01)` | server-authoritative weapon runtime through the existing weapon owner; survives respawn via ownedWeaponIds | `luau.player.weapon_grant` |
| `player.equip_weapon` | server | `src/luau/luau-script-host.cpp -> ServerPlayer.equippedWeaponId/equippedSlot; native attack owner consumes it` | server-authoritative equip through the same fields native input equip writes; no second damage path | `luau.player.weapon_equip` |
| `player.unequip_weapon` | server | `src/luau/luau-script-host.cpp -> ServerPlayer.equippedWeaponId/equippedSlot` | server-authoritative; clears the equipped weapon (empty hands) | `luau.player.weapon_unequip` |
| `player.weapon_state` | server | `src/luau/luau-script-host.cpp -> ServerPlayer weapon fields` | server-only read | `luau.api.call` |
| `actor.grab` | server | `src/luau/luau-script-host.cpp HeldActor server pin (R-LUAU-GRAB-01)` | server-authoritative hold; actor stays server-owned, holder cannot teleport the target | `luau.actor.grabbed` |
| `actor.release` | server | `src/luau/luau-script-host.cpp HeldActor release` | server-authoritative; release velocity continues under native movement/contact | `luau.actor.released` |
| `actor.throw` | server | `src/luau/luau-script-host.cpp HeldActor throw + native movement` | server-authoritative throw velocity; landing outcomes stay with native movement (no second damage formula) | `luau.actor.thrown` |

## Signatures

### `log.info` (v1)

`log.info(text: string) -> none`

- Context: server+client
- Failure: verbose journal line only; use log.warn/log.error for persisted errors

### `log.warn` (v1)

`log.warn(text: string) -> none`

- Context: server+client
- Failure: persisted at Important; rate-limited by the script phase budget

### `log.error` (v1)

`log.error(text: string) -> none`

- Context: server+client
- Failure: persisted at Important; rate-limited by the script phase budget

### `world.get_time` (v1)

`world.get_time() -> seconds: number`

- Context: server+client
- Failure: returns 0 before a tick

### `world.find_actors` (v1)

`world.find_actors(filter: {kind?: 'npc'|'player'|'actor', name?: string}) -> array<actor_id: integer>`

- Context: server
- Failure: empty array; no scan allocation beyond the result

### `player.input` (v1)

`player.input(player_id: integer) -> {attack_held,grab_held,interact_held,attack_pressed,scroll}`

- Context: server
- Failure: zeroed table when the player is absent; scroll is consumed at the end of the tick

### `entity.spawn_part` (v1)

`entity.spawn_part(spec: {x,y,z | player,distance, hx,hy,hz, shape?, density?, friction?, restitution?, damping?, angular_damping?, gravity?, material?, vx?,vy?,vz?, anchored?, replicate?}) -> part_id: integer`

- Context: server
- Failure: invalid values reach the owner; non-finite body is contained by the owner

### `entity.remove_part` (v1)

`entity.remove_part(part_id: integer) -> removed: boolean`

- Context: server
- Failure: false when absent

### `part.set_physics` (v1)

`part.set_physics(part_id: integer, props: {density?, friction?, restitution?, gravity?, damping?, angular_damping?}) -> applied: boolean`

- Context: server
- Failure: false when the part is absent

### `part.apply_force` (v1)

`part.apply_force(part_id: integer, fx: number, fy: number, fz: number) -> boolean`

- Context: server
- Failure: absent part returns false; non-finite force is contained by the physics owner

### `part.get_state` (v1)

`part.get_state(part_id: integer) -> {id, x, y, z, vx, vy, vz, mass, alive}`

- Context: server
- Failure: returns nothing when the part is absent

### `part.impulse` (v1)

`part.impulse(part_id: integer, ix: number, iy: number, iz: number) -> applied: boolean`

- Context: server
- Failure: no-op for non-dynamic or absent

### `part.find_nearest` (v1)

`part.find_nearest(player_id: integer, radius: number) -> part_id: integer (0 = none)`

- Context: server
- Failure: 0 when none

### `part.grab` (v1)

`part.grab(player_id: integer, part_id: integer, options?: {distance?: number, strength?: number, damping?: number, max_force?: number}) -> applied: boolean`

- Context: server
- Failure: false for absent/replicated/non-dynamic parts; hold breaks above max_force*4

### `part.set_grab_distance` (v1)

`part.set_grab_distance(player_id: integer, distance_m: number) -> distance_m: number`

- Context: server
- Failure: returns 0 when the player is not holding a part; clamps to 0.01..999999 m

### `part.release` (v1)

`part.release(player_id: integer, options?: {throw_speed?: number}) -> applied: boolean`

- Context: server
- Failure: false/no-op when the player is not holding a part

### `part.throw` (v1)

`part.throw(player_id: integer, part_id: integer, speed: number) -> applied: boolean`

- Context: server
- Failure: false for absent parts/player

### `actor.get_state` (v1)

`actor.get_state(actor_id: integer) -> {id, kind, x, y, z, alive, health, max_health, team, name?}`

- Context: server
- Failure: returns nothing when the actor is absent

### `actor.apply_damage` (v1)

`actor.apply_damage(actor_id: integer, amount: number, kx?: number, ky?: number, kz?: number) -> applied: boolean, health_after: integer`

- Context: server
- Failure: rejected result is returned; no client trust

### `ui.notify` (v1)

`ui.notify(text: string) -> none`

- Context: client
- Failure: server call is denied and journaled

### `sound.broadcast` (v1)

`sound.broadcast(name: string, position: {x,y,z}, volume?: number) -> clients: integer`

- Context: server
- Failure: unknown sound resolves to no audio; no server-side audio work

### `sound.play` (v1)

`sound.play(name: string, volume?: number) -> none`

- Context: client
- Failure: unknown id resolves to no audio; server call denied

### `game.round` (v1)

`game.round() -> {phase, round, disaster_id, tick, duration_ticks, seed}`

- Context: server
- Failure: empty phase before the first native transition

### `game.on_round_phase` (v1)

`game.on_round_phase(fn: function(phase_ctx)) -> none`

- Context: server
- Failure: runtime error disables only that script

### `on_tick` (v1)

`on_tick(fn: function) -> none`

- Context: server+client
- Failure: runtime error disables only that script

### `on_interact` (v1)

`on_interact(fn: function(player_id)) -> none`

- Context: server
- Failure: runtime error disables only that script

### `on_attack` (v1)

`on_attack(fn: function(player_id)) -> none`

- Context: server
- Failure: runtime error disables only that script

### `world.get_aim_point` (v1)

`world.get_aim_point(player_id: integer) -> {x,y,z} or nil`

- Context: server
- Failure: nil when no world hit

### `world.raycast` (v1)

`world.raycast(player_id: integer, max_distance_m?: number) -> {kind,id,point,normal,distance} or nil`

- Context: server
- Failure: nil when nothing is hit inside the literal metric range

### `npc.request_goal` (v1)

`npc.request_goal(actor_id or array<actor_id>, goal: {kind, x?,y?,z?, actor_id?, tolerance?, desired_distance?, duration_seconds?}) -> applied: integer`

- Context: server
- Failure: unknown ids ignored; normal goal resumes after duration

### `npc.clear_goal` (v1)

`npc.clear_goal(actor_id or array<actor_id>) -> cleared: integer`

- Context: server
- Failure: unknown ids ignored

### `profile.get` (v1)

`profile.get(player_id: integer) -> table|nil`

- Context: server
- Failure: nil when the player session profile is not loaded

### `profile.grant` (v1)

`profile.grant(player_id: integer, gold: integer, xp: integer, reason: string, source_event_id: integer) -> applied: boolean`

- Context: server
- Failure: returns false and emits luau.profile.grant.rejected on missing profile or invalid arguments

### `profile.save` (v1)

`profile.save(player_id: integer) -> operation_id: integer (0 when rejected)`

- Context: server
- Failure: returns 0 and emits luau.profile.save.rejected (invalid-player, identity-not-bound, profile-not-loaded, queue-full)

### `profile.load` (v1)

`profile.load(player_id: integer) -> operation_id: integer (0 when rejected)`

- Context: server
- Failure: returns 0 and emits luau.profile.load.rejected (invalid-player, identity-not-bound, queue-full); completion emits luau.profile.load.failed when superseded or unreadable

### `reward.on_kill` (v1)

`reward.on_kill(fn: function) -> none`

- Context: server
- Failure: callback errors disable only that script

### `reward.get_share` (v1)

`reward.get_share(kill_id: integer, player_id: integer) -> {found, paid, damage, total_damage, fraction}`

- Context: server
- Failure: nil when either id is not positive

### `shop.offers` (v1)

`shop.offers() -> array<{id, name, description, item, kind, cost, starter}>`

- Context: server
- Failure: empty array when the catalog cannot load

### `shop.purchase` (v1)

`shop.purchase(player_id: integer, offer_id: string) -> boolean request accepted for processing`

- Context: server
- Failure: false when the player is not present

### `combat.on_hit` (v1)

`combat.on_hit(fn: function) -> none`

- Context: server
- Failure: callback errors disable only that script

### `effect.spawn` (v1)

`effect.spawn(spec: table {position|{x,y,z}, color, end_color, velocity, normal, half_size, lifetime, max_lifetime, scale, alpha, thickness, gravity, drag, label, replay_type, texture, model, material, beam, box}) -> none`

- Context: client
- Failure: invalid or non-finite values are contained at the effect

### `ui.damage_number` (v1)

`ui.damage_number(spec: table {position|{x,y,z}, victim, damage, percent}) -> none`

- Context: client
- Failure: invalid victim text is truncated; non-finite position is ignored

### `camera.shake` (v1)

`camera.shake(pitch: number, yaw: number) -> none`

- Context: client
- Failure: missing camera is a no-op

### `actor.spawn` (v1)

`actor.spawn(spec: table {name, position|{x,y,z}, behavior, hp, difficulty, loadout, weapon}) -> integer actor id, 0 when rejected`

- Context: server
- Failure: 0 when the NPC system is unavailable

### `actor.remove` (v1)

`actor.remove(actor: integer) -> boolean`

- Context: server
- Failure: false when the actor is unknown

### `actor.heal` (v1)

`actor.heal(actor: integer, amount: integer) -> boolean, health_after`

- Context: server
- Failure: false for an unknown or dead actor

### `npc.set_behavior` (v1)

`npc.set_behavior(npc: integer, preset: string) -> boolean`

- Context: server
- Failure: false when the NPC or preset is unknown

### `npc.set_loadout` (v1)

`npc.set_loadout(npc: integer, weapon_ids: table, starting_weapon: string?) -> boolean`

- Context: server
- Failure: false when the NPC is unknown

### `interaction.add` (v1)

`interaction.add(spec: table {position|{x,y,z}, radius, half_size, tag, label}) -> integer target id`

- Context: server
- Failure: invalid volume is contained to a 1 m default box

### `interaction.on_activate` (v1)

`interaction.on_activate(fn: function) -> none`

- Context: server
- Failure: callback errors disable only that script

### `trigger.add` (v1)

`trigger.add(spec: table {position|{x,y,z}, radius, half_size, tag}) -> integer trigger id`

- Context: server
- Failure: invalid volume is contained to a 1 m default box

### `trigger.on_touch` (v1)

`trigger.on_touch(fn: function) -> none`

- Context: server
- Failure: callback errors disable only that script

### `trigger.on_leave` (v1)

`trigger.on_leave(fn: function) -> none`

- Context: server
- Failure: callback errors disable only that script

### `environment.set` (v1)

`environment.set(spec: table {present, fog, fog_color, fog_start, fog_end, fog_density, rain, ambient_color, ambient_intensity, day_night, start_hour, cycle_seconds}) -> boolean`

- Context: server
- Failure: absent fields keep their authored value

### `world.set_spawn` (v1)

`world.set_spawn(position: table {x,y,z} | x, y, z) -> boolean`

- Context: server
- Failure: false when the override cannot be stored

### `world.return_to_spawn` (v1)

`world.return_to_spawn(player_id: integer) -> boolean`

- Context: server
- Failure: false when no safe spawn is available

### `entity.spawn_item` (v1)

`entity.spawn_item(spec: {item_id: string, position|{x,y,z} | player,distance,height, velocity?|{x,y,z}, vx?,vy?,vz?, lifetime_seconds?}) -> instance_id: integer (0 when rejected)`

- Context: server
- Failure: 0 for invalid item id or the owner drop limit (64)

### `entity.remove_item` (v1)

`entity.remove_item(instance_id: integer) -> removed: boolean`

- Context: server
- Failure: false when the instance is unknown or already picked up

### `item.pickup` (v1)

`item.pickup(player_id: integer, instance_id: integer) -> applied: boolean`

- Context: server
- Failure: false with luau.item.pickup.rejected (not-found, invalid-player, player-not-active, profile-rejected)

### `item.drop` (v1)

`item.drop(player_id: integer, item_id: string, options?: {position|{x,y,z}}) -> instance_id: integer (0 when rejected)`

- Context: server
- Failure: 0 with luau.item.dropped rejected event fields when the item is not owned or the player is invalid

### `profile.has_item` (v1)

`profile.has_item(player_id: integer, item_id: string) -> count: integer`

- Context: server
- Failure: 0 when the profile is not loaded

### `profile.items` (v1)

`profile.items(player_id: integer) -> table item_id->count or nil`

- Context: server
- Failure: nil when the profile is not loaded

### `player.grant_weapon` (v1)

`player.grant_weapon(player_id: integer, weapon_id: string, options?: {ammo?: integer, reserve_ammo?: integer}) -> applied: boolean`

- Context: server
- Failure: false with luau.player.weapon_rejected for unknown weapon, weapon-set disallowed, or invalid player

### `player.equip_weapon` (v1)

`player.equip_weapon(player_id: integer, weapon_id: string) -> applied: boolean`

- Context: server
- Failure: false with luau.player.weapon_rejected when not granted/initialized or weapon-set disallowed

### `player.unequip_weapon` (v1)

`player.unequip_weapon(player_id: integer) -> applied: boolean`

- Context: server
- Failure: false for an invalid player

### `player.weapon_state` (v1)

`player.weapon_state(player_id: integer) -> {equipped, slot, owned[], runtimes{weapon={magazine,reserve,initialized}}} or nil`

- Context: server
- Failure: nil for an invalid player

### `actor.grab` (v1)

`actor.grab(player_id: integer, actor_id: integer, options?: {distance?: number, strength?: number}) -> applied: boolean`

- Context: server
- Failure: false for self-grab, unknown/dead actor, or invalid player

### `actor.release` (v1)

`actor.release(player_id: integer, options?: {throw_speed?: number}) -> applied: boolean`

- Context: server
- Failure: false when the player holds no actor

### `actor.throw` (v1)

`actor.throw(player_id: integer, speed: number) -> applied: boolean`

- Context: server
- Failure: false when the player holds no actor

