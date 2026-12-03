# Weldable block structures and destruction modes

**Status:** DRAFT — desired behavior. This is a later slice; it does not block
the core Survive loop.
**Purpose:** define Roblox-like anchored blocks, welds/constraints, force
thresholds, chain propagation, block impact damage, and per-round restoration.
**Audience:** destructible-world, physics, constraints, map editor, disaster,
vehicle, and rendering contributors.
**Does not:** replace the existing destructible-world cut system or add a second
physics engine.

## Scope / does not

This spec owns:

- destruction modes `0`, `1`, `2`;
- anchored blocks and weld/constraint graphs;
- force thresholds and chain propagation;
- block-vs-actor damage/knockback by contact surface;
- per-round structural reset;
- authoring fields for blocks and welds.

It does not own:

- the existing hole/cut destructible geometry (`destructible-world.md`);
- the physical body solver (`PhysicalEntitySystem`);
- the constraint solver (`ConstraintSystem`);
- the map editor UI itself;
- gravity-gun input/behavior.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Destructible world cuts and materials | `docs/specs/destructible-world/destructible-world.md`, `src/impact/*` |
| Physical bodies / contact | `src/physics/physical-entity.*` |
| Constraints/welds | `src/physics/constraints/*` |
| Map authored blocks | `src/gamemode/map-config.*`, `src/map/map-authored-geometry.*` |
| Per-round reset | `docs/specs/gamemodes/survive-arena.md` |
| Block impact damage | shared damage owner (`applyActorDamage`) |
| Weldable structures | none; this spec is the owner |

**Physics dependency:** this slice needs the shared physical-entity contact and
impulse path to be strong. Coordinate with the Rocket League physics owner and
do not fork `PhysicalEntitySystem` or the contact solver. A block that is
unanchored must behave like every other physical body; the weld system only
changes anchored/weld state and injects impulses.

## Destruction modes

The mode config selects an integer:

```json
"features": {
  "destruction_mode": 0
}
```

| Mode | Name | Behavior |
|---|---|---|
| `0` | static | current behavior; no structural destruction |
| `1` | holes | existing destructible cut/hole system; not ready for this mode |
| `2` | welded blocks | anchored block graph; strong force unanchors/breaks welds and throws blocks |

Mode `0` is the first-playable default. Mode `1` remains opt-in and is not
required for the first loop. Mode `2` is a later slice.

## Authored block structure

```json
{
  "id": "house_wall_01",
  "shape": "box",
  "position": [0, 0, 0],
  "size": [4, 3, 0.4],
  "material": "concrete",
  "anchored": true,
  "reset_group": "house_group",
  "mass_kg": 800,
  "weld_group": "house",
  "break_threshold_n": 250000,
  "block_damage": 80
}
```

Welds/constraints are authored between blocks:

```json
{
  "id": "weld_house_01",
  "type": "weld",
  "a": "house_wall_01",
  "b": "house_wall_02",
  "break_threshold_n": 250000,
  "reset": true
}
```

- `anchored: true` blocks are static until their weld fails.
- A weld is a normal constraint with a break threshold.
- A block can belong to one reset group and one weld group.
- The structure graph is authoritative on the server.

## Force and break

On an impact:

```text
contact_point, normal, impulse
  -> find the block/weld at or near the contact
  -> compare impulse magnitude to weld/material threshold
  -> if below: normal collision/impulse
  -> if above: break weld(s), set anchored=false, apply impulse
  -> propagate residual force to connected blocks
```

Accepted force sources include hitscan, projectile, explosion, actor body,
vehicle, beam/laser, falling object, and celestial impact. They all enter through
the shared contact/damage/force path; no block-specific source branch.

- Direct hit block gets maximum force/knockback.
- A `force_radius_m` finds nearby blocks/welds; connected blocks receive a
  fraction of the force by graph distance.
- A chain reaction stops when force falls below the threshold or the graph is
  exhausted.
- Break order is deterministic for the same input.
- The force direction follows the impact; left hit throws right, top hit throws
  down.

```json
"force": {
  "impact_radius_m": 1.0,
  "chain_radius_m": 6.0,
  "per_hop_falloff": 0.6,
  "max_depth": 6
}
```

## Block vs actor damage

A thrown block can damage an actor when the mode allows it.

```text
damage = base_damage * relative_speed * mass_factor * contact_factor
```

- `contact_factor` is higher for an edge/corner than a flat face:
  - flat face: 1.0
  - edge: 1.5
  - corner: 2.0
- Damage and knockback use the shared damage owner.
- The actor's normal ragdoll/body response applies.
- A mode may disable block damage to players with
  `features.block_damage_to_players: false`; damage to hostile NPCs can remain
  enabled independently.
- A block that becomes debris and later hits an actor uses the same contact
  event as any hazard body.

## Reset

At the end of the disaster:

- remove debris/fragments from the reset group;
- restore every block transform, visibility, material, and enabled state;
- restore `anchored` and every weld/constraint;
- restore the authored graph revision;
- clear any runtime force/pending break state;
- broadcast the reset state.

The reset owner is the arena/reset owner; this system exposes the baseline and
restore operation. Do not reload the map from disk unless the baseline is
invalid.

## Gravity gun and other reuse

A welded block is a normal physical entity once unanchored. Existing or future
tools such as the gravity gun, explosions, projectiles, vehicles, actor impacts,
and the celestial impact all use the same body and contact path. No
block-specific damage path.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `structure.weld.broken` | force over threshold | `weld`, `a`, `b`, `force`, `source`, `tick` | weld broke |
| `structure.block.unanchored` | block becomes dynamic | `block`, `impulse`, `tick` | anchored state changed |
| `structure.force.propagate` | residual force passed | `from`, `to`, `force`, `depth` | chain propagation |
| `structure.block.hit` | block hits actor/world | `block`, `target`, `speed`, `contact`, `damage` | shared contact path |
| `structure.reset` | round restore | `group`, `blocks`, `welds`, `orphans` | map restored |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `structure.weld.orphan` | weld references missing block | `weld`, `block` | authoring error |
| `structure.force.runaway` | chain exceeds budget | `group`, `depth`, `count` | propagation cap |
| `structure.reset.failed` | baseline missing | `group`, `reason` | fallback required |
| `structure.block.nonphysical` | unanchored block not in physics | `block` | ownership defect |
| `structure.block.damage_client` | client decided damage | `block`, `client` | authority violation |
| `structure.budget.exceeded` | too many dynamic blocks | `group`, `active`, `cap` | performance guard |

## Accuracy indicators

- A force below threshold does not break the weld.
- A force above threshold breaks exactly the expected weld set.
- Chain propagation is deterministic for the same input.
- Edge/corner damage is >= flat-face damage for the same speed.
- A restored block matches its baseline transform and weld state.
- Zero orphan welds/debris after reset.
- Active dynamic block count stays within the cap.

## Acceptance

1. Mode `0`: the house is static.
2. Mode `2`: a rocket hit breaks the hit weld and unanchors the block.
3. Force from the left throws blocks right; force from above throws them down.
4. A thrown block damages an actor; an edge hit does more than a flat face.
5. A chain reaction stops at the configured budget.
6. Round reset restores every block and weld.
7. The same block can be moved by a future gravity gun after unanchoring.
8. The first Survive playable does not depend on this slice.

## Open decisions

- Whether mode `1` holes and mode `2` welds can coexist on one map.
- The weld graph authoring UI.
- Material force thresholds and block damage scale.
- Whether blocks fracture into smaller pieces or only detach.
- The dynamic block cap.
- How weld breakage interacts with the destructible cut system.
- Whether actors can stand on a block that is about to unanchor.

## Related specifications

- [Destructible world](destructible-world.md)
- [Survive the Disasters](../gamemodes/survive-the-disasters.md)
- [Survive arena](../gamemodes/survive-arena.md)
- [Disaster primitives](../gamemodes/disaster-primitives.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Map entity editor](../entity-editor/entity-editor.md)

## Decision log

- 2026-12-03 — Destruction modes are `0` static, `1` holes, `2` welded blocks.
  Mode `2` is anchored blocks + welds, force thresholds, chain propagation,
  surface-area block damage, and per-round restore. Context
  `ctx-6914372d2adf`.
