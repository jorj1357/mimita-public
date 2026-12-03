# Celestial and high-energy impact disasters

**Status:** DRAFT — future disaster physics. No implementation is authorized by
this document.
**Purpose:** define how a very large, very fast body can damage the world and
actors as a natural physical consequence, without a moon-specific branch or a
single scripted "wipe" rule.
**Audience:** disaster runtime, physics, damage, destruction, rendering, and
performance contributors.
**Does not:** approve dynamic simulation of a 1,737 km rigid body, real-world
destruction accuracy, or the final damage coefficient.

## Why this exists

The requested moon disaster is a stress test for the disaster system:

- real moon radius about `1,737.4 km`;
- start distance `100,000 km`;
- travel time `10 seconds`;
- disaster window up to `30 seconds`;
- it should kill every actor because it is enormous and fast, not because a
  rule says "moon = wipe".

The implementation target is a **generic high-energy impact body**. The moon is
one instance of that body. There is no `if disaster == "moon"` branch.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Damage and death | `applyActorDamage()` in `src/network/server-damage.cpp` |
| Physical bodies and contact | `PhysicalEntitySystem` in `src/physics/physical-entity.*` |
| Hazard dispatch | `src/gamemode/disaster-runtime.*`, `src/network/server-gamemode.cpp` |
| Map reset | `docs/specs/gamemodes/survive-arena.md` |
| Celestial body | none; this spec is the owner |

## Can we have a 1,737 km sphere?

Yes, as a **celestial representation**:

- one transform;
- one real radius and mass;
- one rendered sphere or impostor;
- analytic sphere-vs-bounds and sphere-vs-capsule queries;
- no triangle mesh for the whole body;
- no normal dynamic rigid body in the 100 m physics world.

No, as a normal `PhysicalEntity`:

- a 1,737 km radius body in a 100 m world is 34,000x wider than the map;
- 32-bit world precision and the broadphase are not sized for that;
- a triangle mesh would be pointless: the local surface is effectively a plane;
- the solver would spend all its time on a body that has already engulfed the
  map.

So the correct model is "celestial body + local impact query", not "spawn a
gigantic rigid body in the normal physics world". That still gives the real
size, mass, distance, travel time, and a physically derived impact.

## Model

```text
CelestialBody
    id
    display_name
    radius_m
    mass_kg
    start_position
    velocity_mps
    impact_tick
    visual_scale
    damage_scale
    block_force_scale
```

The body moves on a deterministic trajectory. The server computes its position
from the disaster start tick; clients receive the same body id, start tick,
trajectory, radius, and visual scale.

At each relevant tick, the server tests only the local region:

- does the body's surface overlap the arena bounds?
- does it overlap an actor capsule?
- does it overlap an authored block?

For a body much larger than the map, the local surface is approximated as a
plane at the body's leading surface. That is a bounded approximation, not a
global mesh.

## Damage model

Use a generic momentum/energy model with a data-owned coefficient:

```text
momentum = mass_kg * speed_mps
impact_damage = momentum * damage_scale
```

or, if the disaster wants energy:

```text
kinetic_energy = 0.5 * mass_kg * speed_mps^2
impact_damage = kinetic_energy * energy_damage_scale
```

Rules:

- `damage_scale` is disaster data, not a code constant.
- The result is a 64-bit-safe value, then clamped to the damage system's
  supported maximum.
- A body with enormous mass/speed produces millions or more HP of damage; every
  actor in the affected region dies through the normal damage path.
- A small body with the same speed produces proportionally less damage.
- No "kill all" flag is required. The round ends because zero actors remain.
- Damage events use the existing authoritative damage owner and normal death
  events.
- Block structures receive an impulse derived from the same momentum, scaled by
  `block_force_scale`; anchored blocks break only if their authored threshold is
  exceeded.

The exact coefficient is an open tuning decision. The model must be monotonic:
more mass or more speed always means more damage, never less.

## Presentation

- The body is rendered as one sphere or sky impostor sized by `radius_m`.
- The camera/far-plane path must support a very large distant object without
  clipping the local world.
- Approach: the sphere grows; sound and shake ramp; dust and lighting change.
- Impact: one bounded event, screen shake, debris impulses, and normal damage
  events.
- No per-frame allocation and no per-triangle collision.

## Round consequence

The disaster itself does not call `endRound()`. It applies damage and impulses.
The shared round rule ends the round when zero actors are alive. That is the
natural result.

If one actor somehow survives, the round continues until the timer or that actor
dies, exactly like any other disaster.

## Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `disaster.impact_body.spawn` | body created | `disaster_id`, `body_id`, `radius_m`, `mass_kg`, `speed_mps`, `impact_tick` | the physical inputs are explicit |
| `disaster.impact_body.approach` | 1 Hz sample | `body_id`, `distance_m`, `radius_m`, `tick` | the body is moving |
| `disaster.impact_body.hit` | local surface overlaps | `body_id`, `target_kind`, `target`, `momentum`, `damage` | the impact used the generic model |
| `actor.damage` / `actor.death` | normal damage path | existing fields plus `source=impact_body`, `body_id` | deaths came through the normal owner |
| `round.end` | zero actors | `reason=no_actors`, `survivors=0` | the round ended naturally |

## Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `disaster.impact_body.mesh_spawned` | a full collision mesh was created | `body_id`, `triangles` | performance contract violated |
| `disaster.impact_body.nonmonotonic_damage` | more mass/speed produced less damage | inputs, outputs | damage model is wrong |
| `disaster.impact_body.special_case` | a moon-specific branch ran | `disaster_id` | generic contract violated |
| `disaster.impact_body.tick_overrun` | impact phase exceeded budget | `ms`, `budget_ms` | the tick was not protected |
| `round.end.missing` | all actors dead but no round end | `tick`, `actors` | lifecycle defect |

## Accuracy indicators

- Damage is monotonic in mass and speed over the test corpus.
- A moon-scale body kills every actor in the overlap in one impact phase.
- A small body at the same speed does not kill a full-health actor unless its
  computed damage exceeds the actor's HP.
- Impact phase p95 stays within the server tick budget.
- Zero full-mesh collision bodies for celestial bodies.
- Zero moon-specific branches.

## Acceptance

1. A generic `impact_body` with moon-scale mass/radius/speed damages and kills all
   actors through the normal damage path.
2. A small impact body with the same speed does less damage.
3. The round ends because zero actors remain, not because a special rule fired.
4. A 1,737 km radius is represented without a 1,737 km collision mesh.
5. The server tick stays stable during approach and impact.
6. The same inputs produce the same result on server and clients.

## Open decisions

- Momentum or kinetic energy as the canonical damage input.
- The `damage_scale` and block-force coefficient.
- Whether the visual is a real sphere, a sky impostor, or both.
- How the body interacts with distant world streaming.
- Whether "millions of HP" is a display cap or a real damage value.
- How a physically derived impact interacts with the future destructible weld
  house.

## Related specifications

- [Survive the Disasters](../gamemodes/survive-the-disasters.md)
- [Mode packs](../gamemodes/mode-packs.md)
- [Weapons and damage](../weapons/weapons.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Performance](../performance/performance.md)

## Decision log

- 2026-12-03 — The moon is a generic high-energy impact body, not a special
  wipe rule. Real size/mass/speed are allowed as a celestial representation, but
  not as a normal 1,737 km rigid-body collision mesh. Context
  `ctx-6914372d2adf`.
