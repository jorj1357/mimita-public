# Decals, beams, and shockwave effects

**Status:** DRAFT — desired behavior. No generic decal/beam runtime is
implemented.
**Purpose:** define reusable decal, beam, and shockwave presentation so disasters
and future weapons share one event-driven effect path.
**Audience:** effects, render, networking, disaster, weapon, and replay
contributors.
**Does not:** create a second effect system, a second damage path, or a
client-authoritative hit path.

## Scope / does not

This spec owns:

- generic surface decals;
- server-authoritative beam events;
- client-side bounded beam variation;
- shockwave model effects;
- asset fallback and replication rules.

It does not own:

- damage/knockback (weapons/damage owner);
- the existing blood/impact decal internals;
- replay capture policy;
- package download ([disaster packages](../gamemodes/disaster-packages.md)).

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Effects event system | `docs/specs/effects/effects.md`, `src/effects/*` |
| Surface decals | `src/effects/effect-part-particles.cpp`, `SurfaceDecal` |
| Blood decals | `src/effects/effect-part-blood.cpp` |
| World impact feedback | `docs/specs/effects/world-impact-feedback.md` |
| Replay effect events | `ReplayEffectEvent` in `src/replay/*` |
| Beam primitive | none; this spec is the owner |
| Generic decal asset | none; this spec is the owner |

## Generic decal

A decal is a presentation-only surface mark.

```json
{
  "asset": "scorch",
  "position": [10, 2, -4],
  "normal": [0, 1, 0],
  "size_m": 4,
  "rotation_degrees": 15,
  "lifetime_seconds": 30,
  "fade_seconds": 5,
  "color": [1, 1, 1, 1]
}
```

Rules:

- The server sends the decal id, transform, size, lifetime, and asset key.
- Clients render it from the asset cache.
- A missing asset uses the configured fallback decal.
- Decals never affect collision, damage, or navigation.
- Decals are capped per surface/world and fade/expire by tick time.
- Replay records the decal event, not the geometry.

## Beam

A beam is a server-authored line/volume with presentation and damage hooks.

```json
{
  "beam_id": "laser_face_1",
  "origin": [0, 2, -20],
  "direction": [0, 0, 1],
  "length_m": 80,
  "width_m": 2.5,
  "start_tick": 1200,
  "duration_ticks": 180,
  "damage_interval_ticks": 12,
  "damage": 500,
  "knockback_scale": 1.0,
  "asset": "laser_beam",
  "impact_decal": "scorch",
  "shockwave_model": "shockwave.glb",
  "hum_sound": "entity/laser/hum",
  "fire_sound": "entity/laser/fire",
  "client_jitter": {
    "alpha_min": 0.8,
    "alpha_max": 1.0,
    "color_scale_min": 0.9,
    "color_scale_max": 1.0,
    "rotation_degrees": 2.0,
    "scale_min": 0.95,
    "scale_max": 1.05
  }
}
```

Server:

- owns origin, direction, length, start/end tick, damage interval, damage,
  knockback, and hit results;
- performs bounded ray/sphere/box queries through the existing world query
  owners;
- applies damage/knockback through the shared damage owner;
- emits hit events and impact points for decals/shockwaves.

Client:

- renders the beam;
- may apply bounded per-tick variation from `client_jitter`;
- plays hum/fire sounds through the audio owner;
- renders shockwaves at the server-provided impact points;
- never changes hit results or damage.

### Laser face

A laser face is an authored model/texture with a beam emitter:

```json
{
  "id": "face_1",
  "model": "face.glb",
  "texture": "face.png",
  "emitter": [0, 0, 0],
  "rest_seconds": 5,
  "charge_sound": "entity/laser/charge",
  "fire_sound": "entity/laser/fire",
  "beam": { "target": "arena_center", "duration_seconds": 3 }
}
```

- The face is a normal authored model/entity, not a special disaster class.
- The charge/fire sequence is a primitive (`beam` with `start_delay_seconds`).
- The beam direction can be fixed, target a region, or follow a deterministic
  sweep.
- The face texture/GLB lives in the disaster package.

### Client variation

The jitter is intentionally local:

- each client randomizes within the authored bounds;
- no two clients need identical alpha/rotation/scale;
- the event, direction, duration, and damage remain identical;
- jitter is bounded and must not reveal a different hit volume.

This gives the “unstable energy” feel without desynchronizing gameplay.

### Gravity hold beam (2026-12-10)

A gravity-gun hold reuses this beam primitive with `damage = 0` and a lifetime
equal to the hold. The server owns the target and distance; the client draws
the beam from its own hand bone to the replicated target hit point. Required
data: holder actor id, target kind/id plus network generation, distance_m,
state, server tick, seed. Send on change and at 5 Hz, never per frame. The
client may vary width/alpha within the documented bounds but may not change the
target or imply a hit. A missing beam asset falls back to a thin white line. The
full contract is in
[`physics-playground-phase-review.md`](../moving-physical-objects/physics-playground-phase-review.md).

## Shockwave

A shockwave is a model/effect spawn at an event point.

```json
{
  "model": "shockwave.glb",
  "position": [0, 0, 0],
  "scale": [1, 8],
  "lifetime_seconds": 0.4,
  "fade": true
}
```

- Server emits the event; clients spawn the model.
- The same primitive is reusable for weapon impacts, explosions, and the laser.
- A shockwave deals no damage unless a separate `area_damage` primitive exists.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `effect.decal.spawn` | decal accepted | `asset`, `position`, `size`, `lifetime`, `source` | decal replicated |
| `effect.decal.expired` | lifetime end | `decal`, `age_ticks` | cleanup |
| `effect.beam.start` | beam begins | `beam`, `origin`, `direction`, `length`, `start_tick` | server beam |
| `effect.beam.hit` | damage interval hit | `beam`, `target`, `point`, `damage`, `knockback` | authoritative hit |
| `effect.beam.end` | beam ends | `beam`, `end_tick` | lifecycle |
| `effect.shockwave.spawn` | model spawned | `model`, `position`, `scale`, `source` | effect replicated |
| `effect.client_jitter.applied` | sampled | `beam`, `alpha`, `rotation`, `scale` | local variation only |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `effect.decal.asset_missing` | client lacks asset | `asset`, `fallback` | fallback used |
| `effect.beam.client_hit` | client claimed a hit | `beam`, `client` | authority violation |
| `effect.beam.desync` | server/client origin differ | `beam`, `server`, `client` | replication defect |
| `effect.decal.over_budget` | too many decals | `surface`, `count`, `cap` | budget failure |
| `effect.shockwave.orphan` | model survives lifetime | `effect`, `age` | cleanup failure |
| `effect.jitter.out_of_bounds` | client variation exceeds authored | `beam`, `field`, `value` | presentation bug |

## Accuracy indicators

- Beam hit results are identical for all clients and the server.
- Decals expire by tick time; no unbounded growth.
- Client jitter stays within authored bounds.
- Every accepted beam hit has one impact event.
- Shockwave models are removed within one tick of lifetime end.
- Missing assets never block a round.

## Acceptance

1. A laser fires from an authored face, damages/knocks back along its direction,
   and all clients see the beam.
2. Clients vary alpha/rotation/scale locally within bounds; damage is unchanged.
3. Impact decals appear at server hit points and expire.
4. A nearby client hears the hum; everyone hears the fire event.
5. Shockwave models spawn along the beam and clean up.
6. A missing decal asset uses the fallback.
7. A client cannot create a beam hit.

## Open decisions

- Beam volume shape (capsule/box/ray) per beam.
- Decal asset format and texture budget.
- Whether client jitter is seeded for replay parity.
- Whether shockwaves are instanced or per-event.
- How decals interact with the per-round map reset.

## Related specifications

- [Disaster primitives](../gamemodes/disaster-primitives.md)
- [Disaster packages](../gamemodes/disaster-packages.md)
- [Effects](effects.md)
- [World impact feedback](world-impact-feedback.md)
- [Replay](../replay/replay.md)
- [Survive the Disasters](../gamemodes/survive-the-disasters.md)

## Decision log

- 2026-12-03 — Decals, beams, and shockwaves are shared event-driven
  presentation primitives. The server owns hits; clients may vary only bounded
  visuals. Context `ctx-6914372d2adf`.

- 2026-12-10 — Gravity-gun hold reuses the shared beam primitive as a
  presentation-only beam (damage 0), driven by one compact replicated hold
  record; the client draws from its hand to the replicated target and may only
  vary bounded visuals. Context `ctx-b2ec594c8a99`, issue `issue-5534074d9309`.
