# Ladders

**Status:** IMPLEMENTED (2026-12-31) — authoring, shared player/NPC runtime,
removal, and two-client observation are proven; explicit ladder wire state and
mid-climb join remain open.
**Purpose:** define authored ladders, attach/detach, climb movement, and shared
actor behavior for players and NPCs.
**Audience:** movement, collision, map editor, NPC navigation, and networking
contributors.
**Does not:** define swimming, rope climbing, wall climbing, or arbitrary
scripted traversal.

## Current state (facts)

- 2026-12-31: the first authoring slice exists. A ladder is an anchored,
  non-solid authored block with `shape="ladder"`; Map Editor Add Object →
  Create → Ladder and `world.create`/`world.shape` create it with dimensions
  `[width, thickness, height]` in metres, centered at `position`, with
  `rotationEuler` applied. Its blue marker box is rendered, it saves/reopens,
  and `collision=false` keeps the volume passable. Shape cycling includes
  `ladder`; switching to ladder anchors it and disables solid collision.
- 2026-12-31: the shared player runtime exists in
  `src/physics/movement/movement-step.cpp` (`R-LADDER-01`). Forward/inward
  input attaches and climbs at the default 4 m/s, outward input climbs down,
  lateral input or jump detaches, top/bottom exits detach, and a removed
  ladder detaches as `removed`. Ladder state persists per player
  (`MovementLadderState`). Input is projected onto the ladder tangent/inward
  normal, so behavior does not depend on camera yaw. Attachment uses a 1.15 m
  face offset to clear the local collision capsule and feet at
  `position.z - 1.75`.
- Player Play Test run `20261231_051347` (climb/exit/removal, PASS 12/12) and
  `20261231_051421` (jump-off, PASS 6/6) proved the single-client behavior on
  generation 1743. Two-client isolated run `20261231_051107` on generation
  1743 proved server/client-01 climb agreement (16 matched ticks, 0.0 m diff,
  4.0 m/s) and client-02 remote-player samples rising 2.356→10.028 m at a
  median 3.998 m/s with ≤0.0701 m horizontal deviation and ≤0.266 m residual
  against the server climb interpolation.
- 2026-12-31: NPC ladder routing is implemented (generation 1747). The local
  planner adds `NavCapability::Ladder` links from a floor surface near a ladder
  bottom to a top surface across the ladder plane only when the actor preset's
  navigation block sets `allow_ladders: true` (default false;
  `counter_strike` enables it for the proof). The route includes a climb
  waypoint at the ladder center/top-exit height, emits `ladder.npc.route`, and
  uses `TraversalType::Ladder` with vertical progress. `npc.cpp` suppresses
  ledge guard, obstacle/wall-avoid, obstacle jumps and air strafe on ladder
  segments so the shared kernel owns attach/climb/detach. Actors without the
  capability emit bounded `ladder.npc.unsupported` and never attach.
- Top exit mounts across the ladder plane to the inward side by
  `thickness/2 + 1.15 + 0.85 m`; `teleport` clears ladder attachment state.
- 2026-12-31 (top reattachment + late-join wire state): new attachment
  requires positive approach to the ladder face (`approach > 0.15`); moving
  away or acting from the far side after the inward top exit produces
  `ladder.attach_rejected` (`wrong_side`) on a fresh press instead of a reverse
  reattach. The snapshot wire carries `ladderIdHash`, an 8-bit per-actor attach
  serial, and a state byte (attached + detach reason) in both `SnapshotEntity`
  and the 193-byte `CompactEntityData` (6-entity chunk 1190 bytes < 1200-byte
  datagram budget); climb velocity is replicated as the snapshot velocity while
  attached. The client applies the replicated ladder state to remote actors so
  a late joiner gets the attached state and presents
  `ladder.client.attach(joined_mid_climb=true)`/`ladder.client.detach`.
- `movement-types.h` declares `Ladder` as a contact kind and a movement mode;
  the runtime uses `MovementLadderState` and existing player snapshot
  replication.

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

- Volume vs block shape. **Decided 2026-12-31 (issue-85972a461f00): authored
  block shape `ladder`; `size.x` width, `size.y` thickness, `size.z` height,
  centered at position with block rotation; non-solid gameplay volume.**
- Attach input: movement only, interact, or both. **Decided: climb input
  (forward/up while overlapping the volume) or shared interact/use action.**
- Climb speed and animation ownership. **Decided: default 4 m/s, configurable
  per ladder/actor; animation state is `climb` owned by the actor animation
  owner, no clip name in movement code.**
- Whether ladders can be moving (vehicle/elevator). **Decided: first runtime
  slice supports static world ladders only; moving ladders need a later
  spec decision.**
- Whether combat is allowed while attached. **Decided: first slice suspends
  weapon fire/attack intent while attached; detach before combat.**
- Whether the first version supports NPC ladders or only player ladders.
  **Decided: player runtime and replication first, then shared NPC capability
  using the same attach/climb/detach state; the NPC slice landed 2026-12-31
  with supported and unsupported route proof in run `20261231_060108`.**

## Authoring slice evidence (2026-12-31)

Implemented in `MapEditor::createAuthoredBlock` / `setSelectedBlockShape`,
Add Object → Create → Ladder, and `editor.request world.create/world.shape`.
Acceptance for this slice: create ladder through real Add Object and through
`editor.request`, verify shape `ladder`, anchored true, collision false, save
and reopen, and screenshot the visible marker. Climb/NPC/network evidence is
not claimed by this slice.

## Player runtime slice evidence (2026-12-31)

- Generation **1743** (`build-request-590acdf13e48`), DLL SHA-256
  `ad7f20d62df5fde31faee4c2e9331712a1dc9ef1c8d827d45c19cd51a11ca42a`.
- Play Test runs `20261231_051347` (`authored_ladder_climb_v1`, PASS 12/12) and
  `20261231_051421` (`authored_ladder_jump_v1`, PASS 6/6) cover attach,
  climb samples, top/bottom detach, jump-off, removal mid-climb (`removed`),
  screenshots, and no-crash assertions.
- Two-client isolated run `20261231_051107` on map fixture
  `config/maps/authored_ladder_mp_proof.json` covers server authority,
  client-01 prediction agreement, and client-02 observation of the remote
  climbing player. Numeric report:
  `docs/evidence/authored-ladders/20261231_051107-two-client-measure.json`.
  Evidence: `docs/evidence/authored-ladders/20261231_051107-runtime-and-two-client.md`.
- Acceptance items 1–3 and 6 (single-client attach/climb/detach/jump,
  two-client observation, and removed ladder leaves no stale attach) are proven
  in runs `20261231_060200`, `20261231_060254`, and `20261231_061029`.
- Acceptance items 4–5 (NPC capability/routing and unsupported-route
  rejection) are proven in Play Test run `20261231_060108` on generation 1747:
  `counter_strike` NPC `ladder.npc.route` → `ladder.attach` → `ladder.climb`
  3.97 m/s → `ladder.detach(top)` → `npc.goal.outcome(reached)` at
  `[11.98, -8.14, 7.31]`; unsupported `bloodtest_npc` emitted
  `ladder.npc.unsupported` (`capability_disabled`) with no attach/climb.
  Evidence: `docs/evidence/authored-ladders/20261231_060108-final-ladders-proof.md`.
- Human visual acceptance is separate and not claimed.

## Related specifications

- [Movement](../movement/movement.md)
- [Surface traversal](surface-traversal.md)
- [Swimming](swimming.md)
- [Map entity editor](../entity-editor/entity-editor.md)
- [NPC behavior](../npc-behavior/npc-behavior.md)

## Decision log

- 2026-12-03 — Ladders get their own movement spec. Context
  `ctx-6914372d2adf`.
- 2026-12-31 — Shared player runtime uses ladder-frame input projection: climb
  is the inward-normal component (`-dot(moveAxes, outward)`), lateral tangent
  input above 0.6 detaches, and attachment requires normal approach with
  lateral below 0.6. Rationale: the first dedicated two-client run
  (`20261231_044936`) showed world-axis input caused camera-east traversal to
  attach and immediately `left_volume`-detach; relative projection fixed the
  cause and kept single-client behavior. Context: `issue-85972a461f00`.
- 2026-12-31 — Attachment face offset is 1.15 m from the ladder plane and
  ladder state stores the authored ladder id so removal produces
  `ladder.detach(removed)`. Context: `issue-85972a461f00`.
- 2026-12-31 — Top exit crosses the ladder plane to the inward side
  (`thickness/2 + 1.15 + 0.85 m`) with a small upward velocity instead of
  pushing back down the approach side. Rationale: a ladder is mounted on the
  face of its top platform; the outward push fell back down the approach side
  and blocked an NPC from landing at the top. `teleport` also clears ladder
  attachment. Context: `issue-85972a461f00`.
- 2026-12-31 — NPC ladder routing is gated by the actor preset navigation
  `allow_ladders` boolean (default false), with `NavCapability::Ladder` and
  `TraversalType::Ladder`; unsupported actors emit bounded
  `ladder.npc.unsupported`. The shared movement kernel still owns
  attach/climb/detach. Context: `issue-85972a461f00`.
- 2026-12-31 — Top reattachment fix and late-join contract: new attachment
  requires positive face approach; negative approach is only meaningful for an
  already-attached actor climbing down. Rejecting negative new attachment on a
  fresh input emits `ladder.attach_rejected(wrong_side)`. Snapshot replication
  now explicitly carries ladder identity hash, attach serial, attached state
  and detach reason, and remote clients resolve the authored ladder block and
  present the attached state (including late join mid-climb). Rejected
  alternative: adding a separate ladder attach/detach reliable packet stream,
  which would duplicate the already-authoritative snapshot state and ordering.
  Context: `issue-85972a461f00`, `ctx-36de0dc146aa`.
