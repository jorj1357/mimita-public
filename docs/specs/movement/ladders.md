# Ladders

**Status:** DRAFT — desired behavior. No ladder movement is implemented.
**Purpose:** define authored ladders, attach/detach, climb movement, and shared
actor behavior for players and NPCs.
**Audience:** movement, collision, map editor, NPC navigation, and networking
contributors.
**Does not:** define swimming, rope climbing, wall climbing, or arbitrary
scripted traversal.

## Current state (facts)

- `movement-types.h` declares `Ladder` as a contact kind and a movement mode,
  but no runtime ladder behavior exists.
- The map editor has no ladder shape or volume.
- NPC navigation has route/traversal abilities, but no ladder capability.
- There is no ladder packet, ladder state, or ladder animation contract.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Movement contact kind | `Ladder` in `src/physics/movement/movement-types.h` |
| Actor movement/collision | `src/physics/movement/*`, `src/entities/player.*` |
| NPC navigation/traversal | `src/npc/npc-navigator.*`, `npc-traversal.*` |
| Map authoring | `src/mapeditor/*`, `src/gamemode/map-config.*` |
| Ladder runtime | none; this spec is the owner |

## Terms

- **Ladder volume:** authored region that allows attachment.
- **Attach:** actor enters the ladder volume and begins climbing.
- **Detach:** actor leaves voluntarily, jumps, or exits the volume.
- **Climb speed:** vertical movement while attached.

## Design

### Authoring

Add a `ladder` authored block/volume:

```json
{
  "id": "ladder_house_1",
  "shape": "ladder",
  "position": [0, 0, 0],
  "size": [1.0, 4.0, 0.4],
  "rotationEuler": [0, 0, 0],
  "enabled": true,
  "tags": ["ladder"]
}
```

Or an entity/volume with `kind: "ladder"` and bounds. The editor must allow
placement, resizing, rotation, and a visible ladder marker. The ladder volume is
gameplay collision metadata, not a render-only prop.

### Attachment

- An actor may attach when moving into the ladder volume with climb input, or by
  the shared interaction/use action.
- Attach snaps the actor to the ladder's climb axis with a bounded tolerance.
- A ladder has a bottom and top exit point. The actor cannot attach below the
  bottom or above the top.
- Attachment is server-authoritative in multiplayer.

### Climb movement

While attached:

- gravity is suspended unless the actor detaches;
- up/down input moves at `climb_speed_mps`;
- horizontal input is limited to the ladder plane;
- the actor can jump off with the normal jump impulse plus outward direction;
- contact reset rules apply;
- the actor can detach by moving away or pressing the detach input;
- falling off or reaching the top exits cleanly.

The exact animation is selected by the actor animation owner (`climb` state).
The movement owner does not hardcode a clip name.

### NPCs

- NPC navigation gains a `Ladder` capability.
- An NPC may route through a ladder only if its role/traversal profile allows it.
- The NPC uses the same attach/climb/detach state as a player.
- A route that requires a ladder when the NPC cannot use one is invalid.
- A bounded stuck/failure report is emitted when an NPC cannot use a ladder.

### Networking

- The server owns attachment state, climb axis, and position.
- Clients send intent, not authoritative position.
- Replicated state: actor, ladder id, attach state, climb velocity, top/bottom
  exit, serial.
- A client joining mid-climb receives the attached state.
- Stale or duplicate attach events are rejected by serial.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `ladder.attach` | actor attaches | `actor`, `ladder`, `tick`, `entry` | attachment is authoritative |
| `ladder.climb` | sampled climb movement | `actor`, `ladder`, `speed`, `height`, `tick` | climbing works |
| `ladder.detach` | actor leaves | `actor`, `ladder`, `reason` | clean exit |
| `ladder.jump_off` | jump detach | `actor`, `ladder`, `velocity` | jump exit works |
| `ladder.npc.route` | NPC uses a ladder | `npc`, `ladder`, `route` | shared actor behavior |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `ladder.attach_rejected` | invalid entry/top/bottom | `actor`, `ladder`, `reason` | bounds or authority failed |
| `ladder.stuck` | no progress for a bounded time | `actor`, `ladder`, `ms` | climb state is wedged |
| `ladder.desync` | client/server disagree | `actor`, `ladder`, `client`, `server` | replication defect |
| `ladder.npc.unsupported` | NPC route requires a ladder it cannot use | `npc`, `ladder` | traversal profile mismatch |

## Accuracy indicators

- Attach/detach latency within one fixed tick on the server.
- Climb speed within the configured tolerance.
- No gravity drift while attached.
- No position snap larger than the reconciliation threshold on a healthy link.
- NPC ladder routes complete without looping.

## Acceptance

1. Author a ladder in the editor and load it on client and server.
2. Walk into it and climb up/down; jump off at the top and mid-height.
3. A second client sees the same attach/climb/detach.
4. An NPC with the ladder capability routes through it.
5. An NPC without the capability rejects the route.
6. A ladder removed from the map produces no stale attach state.

## Open decisions

- Volume vs block shape.
- Attach input: movement only, interact, or both.
- Climb speed and animation ownership.
- Whether ladders can be moving (vehicle/elevator).
- Whether combat is allowed while attached.
- Whether the first version supports NPC ladders or only player ladders.

## Related specifications

- [Movement](../movement/movement.md)
- [Surface traversal](surface-traversal.md)
- [Swimming](swimming.md)
- [Map entity editor](../entity-editor/entity-editor.md)
- [NPC behavior](../npc-behavior/npc-behavior.md)

## Decision log

- 2026-12-03 — Ladders get their own movement spec. Context
  `ctx-6914372d2adf`.
