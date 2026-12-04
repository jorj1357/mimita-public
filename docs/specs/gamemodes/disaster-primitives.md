# Disaster primitives

**Status:** DRAFT — desired behavior. No primitive runtime is implemented by
this document.
**Purpose:** define the reusable, compiled building blocks a JSON disaster can
compose: spawn, fuse, contact, damage, force, fog, beam, decal, shockwave,
sound, and cleanup.
**Audience:** disaster runtime, physics, damage, NPC, effects, audio, network,
map, and mode contributors.
**Does not:** create a second physics engine, a second damage path, or a Roblox
`.Touched`-style client event.

## Scope / does not

This spec owns:

- the primitive vocabulary and parameters;
- fixed-tick execution and ordering;
- the shared visible contact event;
- force/damage calculation for hazard bodies;
- primitive cleanup and budget rules;
- disaster environment overrides (fog, sky, music, announcement hooks).

It does not own:

- `PhysicalEntitySystem` integration or its contact solver;
- `applyActorDamage()` or death;
- NPC AI behavior;
- the decal/beam renderer internals;
- asset packaging and client download.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Dynamic bodies and transforms | `PhysicalEntitySystem` in `src/physics/physical-entity.*` |
| Body replication | `src/network/physical-entity-replication.cpp`, `multiplayer-physical-entities.cpp` |
| Actor damage/death | `applyActorDamage()` in `src/network/server-damage.cpp` |
| Actor/NPC spawn | `src/network/server-npcs.cpp`, `ServerNpc`, `NpcSystem` |
| NPC chase behavior | `config/behavior-profiles.json`, `vs_jason_chase` |
| Fog/weather mode gates | `GamemodeFeatures` in `src/gamemode/gamemode.h`; `DuelStatePacket` |
| Effects | `src/effects/*`, `docs/specs/effects/effects.md` |
| Decals | `src/effects/effect-part-particles.cpp` (current blood/impact decals) |
| Spatial audio | `src/audio/*`, `playEventSound` |
| Disaster state | `src/gamemode/disaster-runtime.*`, `DisasterStatePacket` |
| Primitive runtime | none; this spec is the owner |

## Execution model

All gameplay primitives run on the authoritative fixed 60 Hz tick.

```text
disaster begin
  -> instantiate primitive list (validated before the round)
  -> each fixed tick:
       update fuses
       spawn objects whose start/due tick arrived
       update contact episodes
       apply damage/force through shared owners
       emit presentation events
  -> disaster end:
       cleanup every runtime object
       restore environment
       emit cleanup evidence
```

- The server owns spawn, fuse, contact, damage, force, beam hits, and cleanup.
- Clients never decide a hit, fuse, damage, or lifetime.
- Clients may add bounded local presentation variation (for example laser
  jitter), but it never changes gameplay.
- Primitive order is declarative order, then stable id order for same-tick
  actions.

## Primitive vocabulary

### `spawn_physics_body`

Spawns one or more physical bodies.

```json
{
  "type": "spawn_physics_body",
  "shape": "sphere",
  "model": "",
  "count": 20,
  "radius_m": 2.5,
  "size_m": [1, 1, 1],
  "mass_kg": 1200,
  "density_kg_m3": 0,
  "friction": 0.6,
  "restitution": 0.25,
  "linear_damping": 0.15,
  "spawn_region": "hazard_bounds",
  "spawn_mode": "random_above",
  "velocity_mps": [0, 0, -30],
  "angular_velocity": [0, 0, 0],
  "lifetime_seconds": 20,
  "cleanup": "despawn"
}
```

- `mass_kg` wins; otherwise mass is derived from density and shape volume.
- The body is created through `PhysicalEntitySystem`; no parallel body model.
- `serverSimulated`, replication, and network id follow the existing physical
  entity rules.
- A missing model uses the authored primitive shape.
- A missing spawn region rejects the primitive with a diagnostic.

### `spawn_model`

Spawns a GLB/model visual with optional physics.

```json
{
  "type": "spawn_model",
  "model": "models/duck.glb",
  "count": 20,
  "physics": "dynamic",
  "shape": "sphere",
  "radius_m": 0.5,
  "mass_kg": 2,
  "spawn_region": "hazard_bounds",
  "velocity_mps": [0, 0, -10],
  "lifetime_seconds": 20,
  "cleanup": "despawn"
}
```

- `physics` can be `static`, `kinematic`, or `dynamic`.
- Dynamic models use the same `spawn_physics_body` body path and contact rules.
- A model without collision uses a presentation-only effect and cannot damage.
- A missing model uses the authored primitive shape or fallback.

### `spawn_npc`

```json
{
  "type": "spawn_npc",
  "role": "vs_jason_jason",
  "behavior_profile": "vs_jason_chase",
  "count": 1,
  "spawn_region": "arena_spawns",
  "target": "nearest_actor",
  "include_npcs": true,
  "despawn_on_end": true,
  "friendly_to_players": false
}
```

- Reuses the shared NPC spawn path; do not add a Jason-only body type.
- The NPC is a hostile team actor only when the disaster says so.
- It must be removed from participants, damage state, and navigation on cleanup.

### `timed_fuse`

Attaches a tick-based fuse to spawned objects.

```json
{
  "type": "timed_fuse",
  "source": "spawned_bodies",
  "fuse_seconds": 5.0,
  "tick_interval_start_seconds": 1.0,
  "tick_interval_end_seconds": 0.1,
  "tick_sound": "entity/duck/tick",
  "tick_pitch_start": 1.0,
  "tick_pitch_end": 2.0,
  "tick_volume_start": 0.8,
  "tick_volume_end": 1.0,
  "explode_at_zero": true
}
```

- Fuse countdown is server ticks, not wall time.
- Tick sound cadence accelerates from start to end interval.
- The final tick and explosion are server-authored events.
- Clients may predict the next tick sound between authoritative events, but the
  explosion waits for the server.
- The fuse belongs to the spawned object; destroying or removing the object
  cancels it.

### `contact_damage`

The shared visible touch event. This replaces ad-hoc `.Touched`-style logic.

```json
{
  "type": "contact_damage",
  "source": "spawned_bodies",
  "target": "actors",
  "damage_base": 0,
  "damage_scale": 0.01,
  "damage_cap": 1000000,
  "knockback_scale": 1.0,
  "minimum_speed_mps": 1.0,
  "damage_interval_seconds": 0.15,
  "contact_factor": {
    "flat_face": 1.0,
    "edge": 1.5,
    "corner": 2.0
  },
  "effect": "impact_spark",
  "sound": "world/impact/heavy"
}
```

Execution:

1. Query hazard body vs actor capsules on the fixed tick.
2. Classify the contact point as `flat_face`, `edge`, or `corner` when the shape
   provides that detail; otherwise use `flat_face`.
3. Compute relative velocity along the contact normal:
   `speed = max(0, dot(body_velocity - actor_velocity, normal))`.
4. Compute `momentum = body_mass_kg * speed`.
5. Compute
   `damage = damage_base + damage_scale * momentum * contact_factor`.
6. Clamp damage to `damage_cap`.
7. Apply damage and knockback through `applyActorDamage()`; the actor's ragdoll
   or body response is the normal damage path.
8. Emit one contact event and one visible effect at the contact point.
9. Deduplicate by `(body_id, actor_id, contact_episode)`; repeated tick damage
   uses `damage_interval_seconds`.
10. End the episode when the bodies separate.

The effect must appear for every accepted contact. The event is server-owned and
broadcast, so all clients see the same contact point/normal/effect.

Tuning target:

- a tiny feather (very low mass) does ~0–1 damage;
- a 5 m snowball at ~250 m/s does roughly 500 damage and huge knockback;
- a 50 m block at high speed is lethal;
- the exact coefficient is data, not a code constant.

For blocks, the same primitive is used; the block's contact factor and mass come
from its material/shape. See
[weldable block structures](../destructible-world/weldable-block-structures.md).

### `area_damage`

```json
{
  "type": "area_damage",
  "center": "spawned_bodies",
  "radius_m": 8,
  "damage": 80,
  "falloff": "linear",
  "knockback_scale": 1.0,
  "interval_seconds": 0.5,
  "effect": "explosion",
  "sound": "world/explosion"
}
```

Uses the shared damage owner. No per-frame area scan; use the existing spatial
query/broadphase.

### `fog`

Per-disaster environment override, applied to every client.

```json
{
  "type": "fog",
  "start_m": 2,
  "end_m": 10,
  "color": [0, 0, 0],
  "fade_in_seconds": 0.5,
  "fade_out_seconds": 1.0
}
```

- The server sends the environment state with the disaster; clients apply it.
- The mode's normal fog is restored at disaster end.
- Fog is presentation; it must not change collision or damage.

### `beam`

A server-authoritative beam with client presentation.

```json
{
  "type": "beam",
  "origin": "face_1",
  "target": "arena_center",
  "start_delay_seconds": 5,
  "duration_seconds": 3,
  "width_m": 2.5,
  "damage": 500,
  "knockback_scale": 1.0,
  "damage_interval_seconds": 0.2,
  "impact_decal": "scorch",
  "shockwave_model": "shockwave.glb",
  "hum_sound": "entity/laser/hum",
  "fire_sound": "entity/laser/fire",
  "client_jitter": {
    "alpha": [0.8, 1.0],
    "color_scale": [0.9, 1.0],
    "rotation_degrees": 2.0,
    "scale": [0.95, 1.05]
  }
}
```

- The server owns origin, direction, start tick, duration, hit test, damage, and
  knockback.
- Clients render the beam and may apply the bounded jitter per tick. Jitter never
  changes the hit result.
- A nearby client hears the hum; the firing event plays for everyone.
- Shockwave models spawn along the beam at authored intervals.
- The impact decal uses the generic decal contract.
- Do not add a mode-specific laser renderer; this is the shared beam primitive.

### `decal`

```json
{
  "type": "decal",
  "asset": "scorch",
  "at": "beam_impact",
  "size_m": 4,
  "lifetime_seconds": 30,
  "fade_seconds": 5
}
```

- Server sends the decal identity/transform/lifetime; clients render it.
- If the client lacks the asset, use the fallback decal and report once.
- Decals are presentation only; they do not change collision.

### `shockwave`

```json
{
  "type": "shockwave",
  "model": "shockwave.glb",
  "at": "impact_points",
  "count": 4,
  "scale": [1, 8],
  "lifetime_seconds": 0.4
}
```

Bounded model/effect spawn; no gameplay damage unless paired with
`area_damage`.

### `sound`

```json
{
  "type": "sound",
  "event": "entity/duck/explode",
  "at": "spawned_bodies",
  "volume": 1.0,
  "pitch": 1.0,
  "spatial": true
}
```

Reuse the spatial audio owner. Do not create a new audio file path or mixer.

### `cleanup`

Every primitive that creates runtime state declares cleanup:

```json
{ "type": "cleanup", "source": "spawned", "policy": "despawn" }
```

Policies: `despawn`, `reset_group`, `map_reset`. A missing cleanup is a
validation failure. Cleanup runs even when the disaster ends early.

## Disaster environment

A disaster may include one environment block:

```json
{
  "environment": {
    "fog": { "start_m": 2, "end_m": 10, "color": [0, 0, 0] },
    "music": "",
    "sky": "",
    "announce": "Jason is here."
  }
}
```

The server sends it with the disaster state; clients apply it. The previous
environment is restored at round end.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `disaster.primitive.spawn` | object/NPC created | `disaster_id`, `primitive`, `source`, `count`, `ids` | spawn happened |
| `disaster.fuse.tick` | sampled/edge | `disaster_id`, `object`, `ticks_left`, `interval_ms` | fuse cadence |
| `disaster.fuse.explode` | fuse reaches zero | `object`, `tick`, `damage`, `radius` | authoritative explosion |
| `disaster.contact.begin` | first contact | `body`, `actor`, `point`, `normal`, `speed`, `mass`, `damage`, `effect` | shared touch event |
| `disaster.contact.damage` | damage interval | `body`, `actor`, `damage`, `knockback` | force-based damage |
| `disaster.contact.end` | separation | `body`, `actor`, `duration_ticks` | episode closed |
| `disaster.environment.apply` | fog/sky/music | `disaster_id`, `field`, `value` | environment replicated |
| `disaster.beam.start` / `.hit` / `.end` | beam lifecycle | `beam`, `origin`, `target`, `damage`, `tick` | server-owned beam |
| `disaster.decal.spawn` | decal accepted | `asset`, `position`, `lifetime` | decal replicated |
| `disaster.cleanup.done` | end of round | `removed`, `orphans`, `ms` | cleanup complete |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `disaster.primitive.invalid` | unknown/bad params | `disaster_id`, `primitive`, `reason` | entry rejected |
| `disaster.contact.duplicate` | same episode re-applied | `body`, `actor`, `episode` | dedupe held |
| `disaster.contact.no_effect` | accepted contact without effect | `body`, `actor` | visible primitive missing |
| `disaster.fuse.orphan` | fuse outlives object | `object` | cleanup bug |
| `disaster.beam.client_authority` | client decided a hit | `beam`, `client` | authority violation |
| `disaster.decal.asset_missing` | asset unavailable | `asset`, `client` | fallback used |
| `disaster.primitive.orphan` | runtime object survives cleanup | `primitive`, `id` | cleanup failed |
| `disaster.budget.exceeded` | over cap | `disaster_id`, `budget`, `actual` | content rejected |
| `disaster.tick_overrun` | primitive phase over budget | `ms`, `budget_ms` | tick protected |

### Accuracy indicators

- One contact episode produces at most one damage application per damage interval.
- Contact effects are visible for every accepted contact.
- Damage is monotonic in mass and relative speed.
- Edge/corner contact factor is greater than or equal to flat-face factor.
- Fuse timing is within one fixed tick of the authored delay.
- Fog changes on all clients within one state broadcast.
- Cleanup removes every runtime object; zero orphans.
- Primitive phase p95 stays within the server tick budget.

## Failure modes

- Unknown primitive: reject the disaster, not the whole catalog.
- Bad spawn region: reject the primitive with the region id.
- Over-budget spawn: reject the disaster before it starts.
- Missing model/audio/decal: use the authored fallback; report once.
- Cleanup failure: force-remove by runtime id and report orphan.
- Client missing asset: render fallback; never block the round.
- Tick overrun: stop spawning new primitives for the round, keep existing ones
  bounded, report.

## Performance and authority

- 60 Hz fixed tick; no per-frame allocation in the primitive phase.
- Contact queries use the existing broadphase/cached candidate path.
- Damage/force application uses the shared damage owner.
- Physical bodies use `PhysicalEntitySystem`; no second simulation.
- Beam hit tests are bounded ray/sphere/box queries against the existing world.
- Client jitter is local and bounded; no extra network traffic.
- The primitive phase has a measured budget and a hard cap per disaster.

## Acceptance

1. A JSON disaster can spawn a sphere with mass/density/bounce and it replicates.
2. A fast, heavy sphere damages by mass × relative speed and produces knockback.
3. A flat face does less damage than an edge/corner contact.
4. Every accepted contact shows a visible effect on all clients.
5. A GLB with `timed_fuse` ticks faster near zero and explodes once.
6. Jason spawns, chases the nearest actor, and is removed at cleanup.
7. Fog applies to all clients and restores at round end.
8. A beam fires from an authored face, damages/knocks back in its direction,
   spawns shockwaves/decals, and clients add local visual jitter.
9. Cleanup leaves zero runtime objects.
10. An invalid primitive rejects only its disaster; the loop continues.

## Open decisions

- Exact contact-factor values for edge/corner.
- Whether contact damage uses momentum or kinetic energy as the canonical input.
- Whether `timed_fuse` tick sound is client-predicted or server-broadcast.
- How `beam` width/shape maps to hit volumes for non-spherical targets.
- Decal asset fallback and client caching.
- Whether environment overrides also change skybox/weather in the first slice.
- The per-disaster primitive budget.

## Canonical names

The vocabulary is fixed by
[`docs/architecture/naming/canonical-names.md`](../../architecture/naming/canonical-names.md).
In particular: the mode is `survive_disasters`, the lanes are `survive-core`
and `survive-disaster-primitives`, the catalog is `survive`, the first
disasters are `avalanche` and `jason_fog`, the primitive types are
`spawn_physics_body`, `spawn_npc`, `contact_damage`, `fog`, and `cleanup`, and
the packets are `PACKET_DISASTER_WORLD_EFFECT` and
`PACKET_DISASTER_ENVIRONMENT`. "Disaster ingredients" and bare `jason` are
deprecated aliases.

## Related specifications

- [Survive the Disasters](survive-the-disasters.md)
- [Mode packs](mode-packs.md)
- [Disaster packages](disaster-packages.md)
- [Celestial impact](disaster-celestial-impact.md)
- [Weldable block structures](../destructible-world/weldable-block-structures.md)
- [Decals and beams](../effects/decals-and-beams.md)
- [Effects](../effects/effects.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Weapons and damage](../weapons/weapons.md)

## Decision log

- 2026-12-03 — Disaster primitives are compiled, data-parameterized, fixed-tick
  blocks. Contact is a server-owned visible event, not a client `.Touched`-style
  callback. Context `ctx-6914372d2adf`.
- 2026-12-03 — Implementation decisions for the primitive lane (context
  `ctx-ee5324abe51d`, issue `issue-18d36b1868bd`):
  - The five hooks are amended to carry an explicit `DisasterPrimitiveContext`
    (players, npcs, world, npcSystem, npcIdsAlive, socket, packetsOut, tick).
    `begin`/`end` keep the `ServerGamemodeState&`; `tick`/`end` take the context
    because contact, NPC spawn, and cleanup need the authoritative windows.
  - The hook package type is the lane-owned `DisasterPackage` (v2 folder
    `config/disasters/<catalog>/<id>/config.json`). The core `DisasterDefinition`
    carries only the scheduling wrapper (`DisasterPrimitive`) and budget; the
    runtime resolves full parameters by disaster id.
  - A world hazard has no attacker actor, so contact damage uses the shared
    world-damage path (`applyServerDamage` with attacker 0 for players, direct
    authoritative health + knockback for NPCs). `applyActorDamage` is not used
    for hazards because it rejects unknown attackers by design.
  - Visible contact is a new server-owned `PACKET_DISASTER_WORLD_EFFECT`
    (effect id + point + normal + scale), broadcast reliably and deduped by the
    reliable event id. Zero-damage contacts still show the effect.
  - Per-disaster environment is a new `PACKET_DISASTER_ENVIRONMENT`
    (fog active/start/end/colour/fade). The client applies it as a render
    override and restores the map/mode fog when cleared. Core's
    `DisasterStatePacket` is unchanged.
  - Contact defaults are recorded as data: momentum input, flat/edge/corner
    factors 1.0/1.5/2.0, `damage_interval_seconds` 0.15, knockback cap 40 m/s.
  - Budget defaults when a package omits caps: 64 bodies, 16 NPCs, 2000
    particles, plus hard caps 256/64 in the loader.
  - Spawn regions are resolved from authored map spawn points plus the arena
    spec's 100 m target bounds (`arena_center`, `arena_bounds`,
    `hazard_bounds`, `arena_spawns`, `spawn_group`). No absolute world
    coordinate is hardcoded; a missing/unknown region rejects that primitive.
  - First-slice compiled primitive set is `spawn_physics_body`, `spawn_npc`,
    `contact_damage`, `fog`, `cleanup`. Other known types are rejected with an
    explicit "unsupported primitive type" diagnostic rather than silently
    doing nothing. `timed_fuse`, `area_damage`, beam/decal/shockwave follow in
    the next slice.
  - Test-startup workaround (2026-12-03): a shared server crash at tick 0
    (`0xc0000374` heap corruption after `npc.collision-world.phase
    collision_chunks complete`, all modes) blocks runtime proof. The
    `MIMITA_NPC_NAV_PREWARM=0/false` test env now skips both the async prewarm
    and the synchronous `RecastNavigationBackend::prepare` bake, and the skip
    event is `Important` so it is observable. Default behavior is unchanged.
    Tracked by `issue-0c119b52445f` and `issue-285dfe0720b5`; this is a
    test-only unblock, not the fix.
- 2026-12-04 — Canonical vocabulary is fixed in
  `docs/architecture/naming/canonical-names.md`: lowercase snake_case ids,
  Title Case display names, dot-separated `survive.*` / `disaster.*` events,
  `PACKET_DISASTER_*` packets, kebab-case source files, and hyphenated lane
  ids. Deprecated aliases: disaster ingredients, bare `jason`, `snowball`.
  Context `ctx-a80a35c0d0d4`, issue `issue-862af3eb9ad9`.
  - The core lane owns the hook call sites in `server-gamemode.cpp`: Begin at
    GO, Tick once per ACTIVE tick, and one RESULTS tick that runs cleanup. The
    runtime also self-arms from the replicated `disaster.active` flag as a
    safety net (Begin when active, End when the flag clears), and both paths are
    idempotent. The context carries players, NPCs, the world, `NpcSystem`,
    `npcIdsAlive`, socket, packet counter, and tick, so the runtime needs no
    second copy of match state.
