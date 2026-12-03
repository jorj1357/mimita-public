# Surface traversal, flat slopes, and momentum-preserving step-up

**Status:** DRAFT — desired behavior. No movement change is authorized by this
document.
**Purpose:** define per-surface movement behavior and preserve horizontal
momentum when an actor walks up a step, ramp, or authored flat slope.
**Audience:** movement, collision, map editor, networking, and NPC contributors.
**Does not:** replace the global slope-launch rule for normal ramps, require a
new physics engine, or define swimming/ladders.

## Current state (facts)

- `config/collision.json` owns `walkableSlopeDot`; the runtime treats faces above
  that dot as walkable.
- `wedge` and `profile` authored blocks can make ramps.
- The triangle owner has a bounded step-up probe (`tryStepUpBlockedActor`) with a
  roughly 0.25 m limit.
- Down-dashing into a normal slope is intentionally allowed to launch the actor;
  do not remove that globally.
- There is no per-face surface behavior. A shallow ramp and a flat floor use the
  same movement response.
- The map editor does not expose surface behavior.
- Client and server must use the same collision semantics.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Triangle contact / step-up | `src/physics/movement/actor-triangle-solver.*` |
| Movement step / contact kind | `src/physics/movement/movement-step.*`, `movement-types.h` |
| Walkable slope threshold | `config/collision.json`, `src/config/collision-config.*` |
| Authored block geometry | `src/map/map-authored-geometry.*`, `src/gamemode/map-config.*` |
| Editor surface fields | `src/mapeditor/*`, `docs/specs/entity-editor/entity-editor.md` |
| Per-face movement surface | none; this spec is the owner |

## Terms

- **Flat surface:** visually sloped or stepped, but movement treats its support
  normal as up. No slope drag, no slope launch, no slope-specific response.
- **Momentum preservation:** a traversal correction may change the vertical
  position/velocity, but it must not silently delete the actor's horizontal
  speed.
- **Surface behavior:** authored movement metadata on a block face, independent
  of its render material.

## Design

### Authored field

Add to authored blocks and chunk parts:

```json
"movement_surface": "default"
```

Values:

| Value | Meaning |
|---|---|
| `default` | existing global slope/wall rules |
| `flat` | support normal is treated as up for movement; no slope drag/launch |
| `ramp` | normal slope behavior, including intentional slope launch |
| `climbable` | allow step-up/climb beyond the default limit |
| `wall` | force wall response even if the angle looks walkable |

Per-face override for box blocks and supported chunk parts:

```json
"movement_faces": {
  "+X": "default",
  "-X": "default",
  "+Y": "flat",
  "-Y": "default",
  "+Z": "default",
  "-Z": "default"
}
```

- Block-level `movement_surface` is the default.
- Per-face entry wins when present.
- Unknown values reject the block with a diagnostic; they never silently fall
  back to a different gameplay behavior.
- The same resolved value is used by client prediction and the server.

### Flat slope behavior

For a contact whose face is `flat`:

- treat the support normal as `(0, 0, 1)` for movement response;
- do not apply slope drag;
- do not trigger slope launch on down-dash or landing;
- keep the actor grounded when the contact is near the feet;
- preserve the incoming horizontal velocity through the contact;
- do not rewrite the rendered geometry or collision triangles.

This is exactly "this slope does not count as a slope; it is just flat."

### Momentum-preserving step-up / walk-up

When an actor is grounded and a traversal correction lifts the root over a low
lip or along a shallow surface:

- preserve the horizontal velocity vector;
- adjust only the vertical component needed to clear the surface;
- do not zero horizontal velocity when the contact is walkable;
- do not discard the remainder of the fixed tick; continue movement along the
  surface;
- apply the same rule on client prediction and server authority.

Normal non-flat ramps keep their current slope behavior, including intentional
launch.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `movement.surface.resolved` | actor contacts an authored face | `actor`, `face`, `surface`, `normal`, `speed_before` | the authored value was used |
| `movement.step_up` | step-up succeeds | `actor`, `height`, `speed_before`, `speed_after`, `normal` | momentum was preserved |
| `movement.flat_contact` | flat surface supports the actor | `actor`, `face`, `speed`, `grounded` | the flat override applied |
| `movement.flat_down_dash` | down-dash lands on flat | `actor`, `speed`, `launched=0` | no accidental slope launch |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `movement.momentum_lost` | horizontal speed drops >90% on a walkable traversal | `actor`, `before`, `after`, `face`, `surface` | step-up/slope is deleting speed |
| `movement.surface.unknown` | unknown authored value | `block`, `face`, `value` | content validation failed |
| `movement.surface.mismatch` | client/server resolve differently | `actor`, `face`, `client`, `server` | authority split |
| `collision.speed_collapse` | unexplained speed collapse | existing fields | regression or bad surface |
| `movement.flat_launch` | flat face launches the actor | `actor`, `face`, `speed` | override is not respected |

### Accuracy indicators

- Flat ramp: horizontal speed before/after within 2% when input is held.
- Normal ramp: slope launch remains available where intended.
- Step-up: no horizontal speed collapse; height within the authored limit.
- Client and server agree on the resolved surface for the same face.
- No per-frame allocation in the hot contact path.

## Map editor

The editor must expose:

- `movement_surface` on selected blocks/parts;
- per-face editing for box blocks;
- a visual overlay/color for `flat`, `ramp`, `climbable`, `wall`;
- a one-click "make this face flat" action;
- saved values through the normal map JSON/undo/autosave path;
- no separate gameplay collision mesh.

## Failure modes

- Unknown surface value: reject that block on load, report block id and face.
- Missing per-face entry: use block default.
- Client/server mismatch: server wins; report once; reload the map config.
- A flat override creates a speed explosion: record `collision.speed_collapse`
  and keep the global safety limits; do not silently change the global slope
  rule.
- A face marked flat but visually vertical: movement treats it as flat only if
  the authored value says so; the editor must warn.

## Acceptance

1. Author a shallow ramp as `flat`: running up/down it preserves horizontal
   speed and does not slope-launch on down-dash.
2. The same ramp as `ramp`: current slope launch still works.
3. Step onto a 0.2 m lip: actor clears it without horizontal speed collapse.
4. Client prediction and server agree on the contact and resulting position.
5. The editor saves and reloads the per-face values.
6. No global `walkableSlopeDot` change is required.

## Open decisions

- Exact flat-normal response for very steep faces.
- Whether `flat` should also suppress fall damage or only slope response.
- Per-face support for non-box primitives.
- The step-up height limit for `climbable`.
- Whether flat surfaces should preserve speed on NPC navigation identically.

## Related specifications

- [Movement](../movement/movement.md)
- [Collision](../../architecture/collision/collision.md)
- [Map entity editor](../entity-editor/entity-editor.md)
- [Ladders](ladders.md)
- [Swimming](swimming.md)
- [Survive arena](../gamemodes/survive-arena.md)

## Decision log

- 2026-12-03 — Add per-face movement surfaces; `flat` means no slope drag/launch;
  step-up and walk-up preserve horizontal momentum. Context
  `ctx-6914372d2adf`.
