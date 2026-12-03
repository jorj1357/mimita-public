# Swimming and water volumes

**Status:** DRAFT — specification only. No swimming implementation is
authorized by this document.
**Purpose:** define Source/Quake-style swimming, water volumes, surface
interaction, and shared actor behavior for a later movement slice.
**Audience:** movement, collision, map editor, NPC navigation, networking,
animation, audio, and performance contributors.
**Does not:** require swimming for the first Survive the Disasters slice or
define boats/submarines.

## Desired feel

Swimming should feel like a fast arcade shooter, not a simulation:

- water has buoyancy and drag;
- the actor can swim up/down and look freely;
- the surface can be breached and the actor can jump out;
- diving is possible;
- exiting water returns to normal ground/air movement quickly;
- movement keeps the existing MiMITA momentum feel rather than replacing it.

Source and Quake are references for the *feel*, not code to copy.

## Current state (facts)

- `movement-types.h` declares `Water` as a contact kind and movement mode.
- There is no water volume, buoyancy, swim state, camera state, or animation
  state.
- There is no water authoring in the map editor.
- There is no NPC swim navigation.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Water contact kind | `Water` in `src/physics/movement/movement-types.h` |
| Swim animation names | avatar rig/animation state (`swim` in `src/entities/player-animation.cpp`) |
| Actor movement/collision | `src/physics/movement/*`, `src/entities/player.*` |
| NPC navigation/traversal | `src/npc/npc-navigator.*`, `npc-traversal.*` |
| Map authoring | `src/mapeditor/*`, `src/gamemode/map-config.*` |
| Water volume/runtime | none; this spec is the owner |

## Design

### Authoring

Add a water volume:

```json
{
  "id": "water_pool_1",
  "kind": "water",
  "position": [0, 0, 0],
  "size": [20, 4, 20],
  "surface_height": 2.0,
  "enabled": true,
  "tags": ["water"]
}
```

The volume owns:

- bounds;
- surface plane;
- density/drag profile;
- visual material;
- optional current/flow velocity;
- optional damage/oxygen policy (open decision).

The editor must place, resize, and visualize water volumes. Client and server
must resolve the same volume.

### Actor state

Add a `swimming` state with:

- water volume id;
- depth below surface;
- swim velocity;
- surface breach state;
- dive state;
- exit state;
- oxygen/stamina (open decision).

Transitions:

```text
ground/air -> enter water -> swimming
swimming -> surface -> breach/jump
swimming -> exit volume -> ground/air
```

### Movement

- Buoyancy moves the actor toward the surface when no input is held.
- Vertical input swims up/down.
- Horizontal input uses water-specific acceleration and drag.
- Look direction is free; the camera does not lock to the surface.
- Jump at the surface produces a breach jump.
- Falling into water removes or reduces fall impact according to the water
  profile.
- Leaving water restores normal movement without a long friction lock.
- Universal contact reset rules still apply to water contact where the movement
  spec says they do.

### Animation and presentation

- `swim` animation state from the actor animation set.
- Surface/dive transitions.
- Splash, bubbles, underwater fog/audio, and muffling.
- The movement owner selects state; presentation owners select clips/effects.

### NPCs

- NPC navigation gains a `Swim` capability.
- An NPC may enter water only if its role/traversal profile allows it.
- NPCs use the same swim state and collision rules.
- A route that requires swimming when the NPC cannot swim is invalid.

### Networking

- Server owns water volume membership, depth, swim velocity, and exit.
- Clients send movement intent.
- Replicated state is compact and bounded.
- Client prediction may swim locally but reconciles to the server.
- Stale volume ids are rejected.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `water.enter` | actor enters a volume | `actor`, `volume`, `depth`, `tick` | membership |
| `water.swim` | sampled swim state | `actor`, `volume`, `depth`, `speed`, `tick` | movement |
| `water.surface` | surface breach | `actor`, `volume`, `height`, `velocity` | surface behavior |
| `water.exit` | actor leaves | `actor`, `volume`, `reason` | clean exit |
| `water.npc.route` | NPC swims a route | `npc`, `volume`, `route` | shared actor behavior |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `water.membership_mismatch` | client/server disagree | `actor`, `client`, `server` | volume authority defect |
| `water.clip` | actor stuck in geometry | `actor`, `volume`, `position` | collision defect |
| `water.oscillation` | surface state flickers | `actor`, `volume`, `ticks` | transition hysteresis missing |
| `water.tick_overrun` | swim phase exceeds budget | `ms`, `budget_ms` | performance defect |
| `water.npc.unsupported` | route requires swim without capability | `npc`, `volume` | traversal profile mismatch |

## Accuracy indicators

- Enter/exit resolved within one server tick.
- No surface oscillation over a 10-second idle float.
- Climb-out success rate above the agreed threshold on authored exits.
- No actor permanently stuck in a water volume.
- Client/server position error within the normal movement reconciliation budget.
- Water volume tests do not add per-frame allocations.

## Acceptance

1. Author a pool; enter, swim, surface, dive, and exit.
2. Jump out at the surface.
3. A second client sees the same swim state.
4. An NPC with the swim capability crosses water.
5. An NPC without it rejects the route.
6. No fall-through, stuck state, or surface flicker in a 10-minute run.
7. The first Survive slice can ship without swimming.

## Open decisions

- Oxygen/drowning vs no oxygen.
- Water damage, currents, and temperature.
- Whether water extinguishes fire/ice hazards.
- Exact Source/Quake acceleration/drag targets.
- Whether the first slice supports NPC swimming.
- Camera and audio underwater treatment.

## Related specifications

- [Movement](../movement/movement.md)
- [Surface traversal](surface-traversal.md)
- [Ladders](ladders.md)
- [Map entity editor](../entity-editor/entity-editor.md)
- [NPC behavior](../npc-behavior/npc-behavior.md)
- [Performance](../performance/performance.md)

## Decision log

- 2026-12-03 — Swimming is spec-only for now; Source/Quake-style feel; water
  volumes are authored data. Context `ctx-6914372d2adf`.
