# Luau capability reference (generated)

Status: generated from `config/luau/capabilities.json`. Do not edit by
hand; run `python devscripts/luau-api-docs.py`. The registry is the
reviewed declaration behind the Luau dispatcher, editor completion, and
this reference. It does not claim runtime proof.

| API | Context | Owner | Authority | Proof event |
|---|---|---|---|---|
| `log.info` | server+client | `src/luau/luau-script-host.cpp` | diagnostic only | `luau.script.print` |
| `world.get_time` | server+client | `src/luau/luau-script-host.cpp` | read-only | `luau.api.call` |
| `world.find_actors` | server | `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc maps` | read-only | `luau.api.call` |
| `entity.spawn_part` | server | `src/physics/physical-entity.cpp spawnPart + ImpactSystem::initializeEntity` | server-authoritative; replicated by serverReplicatePhysicalEntities | `luau.world.part_spawned` |
| `entity.remove_part` | server | `PhysicalEntitySystem::remove` | server-authoritative | `luau.world.part_removed` |
| `part.set_physics` | server | `PhysicalEntitySystem + refreshEntityMassProperties` | server-authoritative | `luau.world.part_physics` |
| `part.impulse` | server | `applyPhysicalEntityImpulse` | server-authoritative | `luau.world.part_impulse` |
| `part.find_nearest` | server | `src/luau/luau-script-host.cpp -> PhysicalEntitySystem` | read-only | `luau.api.call` |
| `part.grab` | server | `PhysicalEntitySystem moveKinematic (ruleDriven)` | server-authoritative | `luau.world.part_grabbed` |
| `part.throw` | server | `PhysicalEntitySystem dynamic velocity + shared contact pass` | server-authoritative | `luau.world.part_thrown` |
| `actor.apply_damage` | server | `MimitaNet::applyActorDamage (shared damage owner)` | server-authoritative; confirmed event broadcast | `luau.world.actor_damaged` |
| `ui.notify` | client | `NotificationSystem::push` | local presentation only | `luau.client.presentation` |
| `sound.play` | client | `audio playSound` | local presentation only | `luau.client.presentation` |
| `on_tick` | server+client | `Luau script phase` | callback registration | `luau.script.started` |
| `on_interact` | server | `server input interact edge` | callback registration | `luau.trigger.fired` |
| `on_attack` | server | `server attack packet edge` | callback registration | `luau.api.call` |
| `world.get_aim_point` | server | `src/luau/luau-script-host.cpp -> rayTraverseGridCells` | read-only, server ray | `luau.api.call` |
| `npc.request_goal` | server | `NpcSystem::requestGoal -> NpcGoal/NpcNavigator` | server-only, bounded duration | `luau.world.npc_goal` |
| `npc.clear_goal` | server | `NpcSystem::clearGoal` | server-only | `luau.world.npc_goal_cleared` |

## Signatures

### `log.info` (v1)

`log.info(text: string) -> none`

- Context: server+client
- Failure: rate-limited print; never raises

### `world.get_time` (v1)

`world.get_time() -> seconds: number`

- Context: server+client
- Failure: returns 0 before a tick

### `world.find_actors` (v1)

`world.find_actors(filter: {kind?: 'npc'|'player'|'actor', name?: string}) -> array<actor_id: integer>`

- Context: server
- Failure: empty array; no scan allocation beyond the result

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

### `part.impulse` (v1)

`part.impulse(part_id: integer, ix: number, iy: number, iz: number) -> applied: boolean`

- Context: server
- Failure: no-op for non-dynamic or absent

### `part.find_nearest` (v1)

`part.find_nearest(player_id: integer, radius: number) -> part_id: integer (0 = none)`

- Context: server
- Failure: 0 when none

### `part.grab` (v1)

`part.grab(player_id: integer, part_id: integer) -> applied: boolean`

- Context: server
- Failure: false for absent/replicated parts

### `part.throw` (v1)

`part.throw(player_id: integer, part_id: integer, speed: number) -> applied: boolean`

- Context: server
- Failure: false for absent parts/player

### `actor.apply_damage` (v1)

`actor.apply_damage(actor_id: integer, amount: number, kx?: number, ky?: number, kz?: number) -> applied: boolean, health_after: integer`

- Context: server
- Failure: rejected result is returned; no client trust

### `ui.notify` (v1)

`ui.notify(text: string) -> none`

- Context: client
- Failure: server call is denied and journaled

### `sound.play` (v1)

`sound.play(name: string, volume?: number) -> none`

- Context: client
- Failure: unknown id resolves to no audio; server call denied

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

### `npc.request_goal` (v1)

`npc.request_goal(actor_id or array<actor_id>, goal: {kind, x?,y?,z?, actor_id?, tolerance?, desired_distance?, duration_seconds?}) -> applied: integer`

- Context: server
- Failure: unknown ids ignored; normal goal resumes after duration

### `npc.clear_goal` (v1)

`npc.clear_goal(actor_id or array<actor_id>) -> cleared: integer`

- Context: server
- Failure: unknown ids ignored

