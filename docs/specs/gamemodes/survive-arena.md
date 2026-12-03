# Survive the Disasters arena and per-round reset

**Status:** DRAFT — desired behavior. The arena, shop pads, and reset groups are
not implemented.
**Purpose:** define the dedicated map and the per-round restoration contract for
the infinite Survive the Disasters loop.
**Audience:** map editor, entity editor, destructible world, physics, gamemode,
and persistence contributors.
**Does not:** enable the global destructible world, define the final art, or
approve arbitrary scripts.

## Scope / does not

This spec owns:

- the dedicated arena layout targets;
- authored shop pads and tool links;
- reset groups and the per-round baseline restore;
- the map-side data needed by disasters (spawn, hazard bounds, safe areas).

It does not own:

- the disaster catalog or selection
  ([Survive the Disasters](../gamemodes/survive-the-disasters.md),
  [mode packs](../gamemodes/mode-packs.md));
- the hazard behavior itself;
- destructible-weld physics (future);
- player points ([mode points ledger](../data-saving/mode-points-ledger.md)).

## Current state (facts)

- The map editor can author `box`, `profile`, `cylinder`, `cone`, `sphere`, and
  `wedge` blocks. `wedge` and `profile` can make ramps.
- `config/maps/<map>.json` holds authored blocks, entities, interactions,
  vehicles, and GLB overrides.
- The map editor has no surface-behavior field, no ladder shape, no water volume,
  no `reset_group`, and no shop-pad template.
- The global destructible world is disabled by default.
- There is no per-round map reset owner for a mode.
- `PhysicalEntitySystem` can hold dynamic bodies and replicated entities.
- `AuthoredInteraction` already has `id`, `action`, `target_kind`, `target_id`,
  `range`, `mode`, `hold_ticks`, and `enabled`.
- `AuthoredEntity` already has `interactionId` and `pickupId`.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Map JSON / authored blocks / interactions | `src/gamemode/map-config.*` (`AuthoredBlock`, `AuthoredInteraction`, `MapConfigRegistry`) |
| Map editor authoring | `src/mapeditor/*`, `docs/specs/entity-editor/entity-editor.md` |
| Dynamic hazards/props | `PhysicalEntitySystem` in `src/physics/physical-entity.*` |
| Interaction activation | `src/interaction/interaction-system.*` |
| Physical entity replication | `src/network/physical-entity-replication.cpp`, `multiplayer-physical-entities.cpp` |
| Destructible reset | `docs/specs/destructible-world/destructible-world.md` |
| Weldable block house | `docs/specs/destructible-world/weldable-block-structures.md` |
| Per-round reset groups | none; this spec is the owner |

## Arena targets

Initial greybox:

```text
100 m x 100 m playable square
20 m house footprint
20 m shop footprint
10 player/bot spawn points
open sky above the central play area
clear hazard bounds above the arena
safe-zone volume(s) for disasters that need one
```

The map is deliberately small. A moon-scale disaster is represented by a
sky/analytic body, not by a 1,737 km collision mesh.

### Required authored regions

| Region | Purpose |
|---|---|
| `arena_center` | center point for radial spawn/impact selection |
| `arena_bounds` | player movement and hazard XZ bounds |
| `hazard_bounds` | volume above the arena where falling objects spawn |
| `safe_zone` | optional authored safe area for specific disasters |
| `shop_floor` | shop block-out area |
| `house_group` | resettable house pieces |
| `spawn_group` | 10 spawn points |

Regions may be authored as tagged blocks, entities, or map metadata. The mode
must not hardcode world coordinates.

## Shop pads

The shop is a set of authored touch pads. Each pad is linked to one tool/unlock
entry.

```json
{
  "id": "shop_pad_skateboard",
  "action": "tool.unlock",
  "target_kind": "tool",
  "target_id": "skateboard",
  "mode": "touch",
  "range": 1.5,
  "required_survival_points": 500,
  "prompt": "Unlock Skateboard (500 points)",
  "enabled": true
}
```

Rules:

- Touch means actor overlap with the pad volume, not an `F` hold. Add `touch` to
  the shared interaction owner; do not add a shop-only input path.
- The server checks the player's authoritative survival points. Points are never
  subtracted.
- The server returns `unlocked`, `already_owned`, `insufficient_points`, or
  `invalid_tool`.
- The pad is idempotent. Standing on it does not spam the result; use a
  per-player cooldown and an edge trigger.
- Bots do not use shop pads. Their tools come from their actor preset/role.
- The pad result uses the shared server notification or chat path.

This does not require Lua. Lua is only for arbitrary creator-authored trigger
logic, which is a separate sandbox project.

## Reset groups

A reset group is a named set of authored blocks, entities, constraints, and
effects that must return to the authored baseline after each disaster.

Examples:

- `house_group`
- `shop_group`
- `decor_group`
- `hazard_group` (runtime-created objects only)

Proposed authored fields:

```json
{
  "id": "house_wall_01",
  "shape": "box",
  "reset_group": "house_group",
  "anchored": true
}
```

### Baseline

At map load, the server records a baseline for each reset group:

- transform (position, rotation, scale)
- enabled/visible state
- material and color
- health/durability state
- constraint/weld links
- interaction enabled state
- any authored dynamic state

### Per-round reset

At the start of every intermission, or at the end of the disaster before
results, the reset owner:

1. despawns all runtime hazard bodies;
2. removes runtime NPCs that belong to the disaster;
3. restores every reset-group block to its baseline transform and state;
4. restores broken welds/connections;
5. clears decals, particles, and transient lights;
6. resets water/lava/safe-zone runtime state;
7. re-enables shop pads;
8. broadcasts the reset state to clients.

The reset must not reload the map from disk. It must be bounded and must not
stall the fixed tick. If the baseline is missing or invalid, the mode falls back
to a full map reload and reports the reason.

The global destructible-world reset is not required for this. If destructible
weld structures are enabled later, the reset group restores them through that
owner.

## House blocks and destruction modes

The house is authored from engine blocks, not one monolithic GLB, once the
destruction slice begins.

- Destruction mode `0`: static blockout (first playable).
- Destruction mode `1`: imported-map holes; opt-in later.
- Destruction mode `2`: anchored blocks + welds; strong force detaches blocks.

The mode selects `features.destruction_mode` in data. The block/weld/force rules
are owned by
[`weldable-block-structures.md`](../destructible-world/weldable-block-structures.md).
This arena spec only owns placement, reset groups, and the per-round restore.

A block can be:
- static while anchored;
- dynamic after its weld breaks;
- thrown by a projectile/explosion/actor/vehicle/celestial impact;
- picked up by a future gravity gun;
- damageable to actors through the shared contact/damage path.

The first playable uses mode `0`; do not block the loop on mode `2`.

## Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `survive.arena.loaded` | map baseline captured | `map_id`, `groups`, `blocks`, `spawn_points` | the arena is ready |
| `survive.shop.pad` | pad edge triggers | `pad`, `tool`, `player`, `required`, `total`, `result` | the shop gate ran |
| `survive.reset.begin` | per-round reset starts | `round`, `groups`, `runtime_entities` | reset is observable |
| `survive.reset.done` | reset completes | `round`, `blocks_restored`, `entities_removed`, `constraints_restored`, `duration_ms` | the map is back to baseline |
| `survive.reset.broadcast` | clients receive the reset | `round`, `state_version` | clients agree |

## Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `survive.arena.missing_region` | required region absent | `map_id`, `region` | the map is invalid for this mode |
| `survive.reset.orphan` | runtime object survives reset | `round`, `kind`, `id` | cleanup failed |
| `survive.reset.failed` | baseline restore failed | `round`, `reason` | fallback or abort |
| `survive.shop.invalid_tool` | pad links unknown tool | `pad`, `tool` | content error |
| `survive.shop.spam` | repeated touch without edge | `pad`, `player` | edge/cooldown missing |

## Accuracy indicators

- 10 spawn points available and distinct.
- Zero runtime hazards/NPCs after reset.
- Every reset-group block returns to its baseline within tolerance.
- Shop pad result is exactly one per touch edge per cooldown.
- Reset time stays within the map-reset budget and never blocks the 60 Hz tick
  for more than the measured allowance.
- Client and server block transforms agree after reset.

## Acceptance

1. Load the arena: all required regions and 10 spawns are found.
2. Run a disaster that moves/destroys reset-group props; after the round the
   house/shop/decor match the baseline.
3. Touch a shop pad with insufficient points: exact remainder is shown and the
   pad does not retrigger every tick.
4. Touch with enough points: tool unlocks once, points unchanged.
5. Runtime hazards and disaster NPCs are gone before the next intermission.
6. No global destructible-world setting is required for this reset.
7. Clients see the same reset state.

## Open decisions

- Exact house/shop dimensions and final art.
- Whether reset groups restore destructible geometry or only transforms/state in
  the first slice.
- Whether the arena uses authored blocks for the house or a GLB with reset
  groups.
- The tool catalog and point thresholds.
- The reset time budget.

## Related specifications

- [Survive the Disasters](../gamemodes/survive-the-disasters.md)
- [Mode packs](../gamemodes/mode-packs.md)
- [Map entity editor](../entity-editor/entity-editor.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Destructible world](../destructible-world/destructible-world.md)
- [Weldable block structures](../destructible-world/weldable-block-structures.md)
- [Interaction system](../interact-system/interact-system.md)
- [Mode points ledger](../data-saving/mode-points-ledger.md)
- [Tools](../tools/tools.md)

## Decision log

- 2026-12-03 — Dedicated 100 m arena with a 20 m house and 20 m shop; shop pads
  are touch triggers; per-round reset restores the whole map; destruction is a
  later milestone. Context `ctx-6914372d2adf`.
