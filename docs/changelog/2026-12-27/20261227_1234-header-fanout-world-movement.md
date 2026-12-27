# Header fan-out: canonical measurement, World aspects, and Player movement handle

- Agent: header-fanout-next
- Session work-76b0233dcac5
- Issue: issue-25f5d7eea1d8
- Context: ctx-42b02d2cdb53
- Status: generations 1642, 1643, 1645, 1648, and coalesced 1653 published;
  focused checks and a pinned runtime movement proof completed.

## Decision record

Problem and evidence: raw shared-cache dependency scans contained 1,690
depfiles for 787 sources with 24 stale records, while generation-1638 attempt
`2f7df0` had 796 canonical depfiles and 716 game sources. High-fanout headers
(`movement-types.h` 280, `collision-primitives.h` 235, `player.h` 228,
`map-mesh-types.h` 205, `world.h` 140, `spring-state.h` 125) were dominated by
by-value ownership and broad hub includes rather than direct symbol use.

Options considered:
1. Keep raw cache scans and count stale depfiles. Rejected because orphan
   object-hash records duplicated and inflated the graph.
2. Rename or relocate declarations while keeping by-value ownership. Rejected
   because the new header inherits the same fan-out.
3. Split into narrow concept/aspect owners, prune reference-only includes, and
   put cold/independent World and Player movement state behind contiguous
   deep-copying handles with inline fast-path accessors. Chosen because it
   reduces edit fan-out without wire/layout contract changes or per-field
   hot-path indirection.
4. Introduce a World/Player pimpl with many small allocations or a global PCH.
   Rejected because of hot-path cost, allocation pressure, and PCH policy.

Falsifiable check: canonical post-build depfile counts must fall without
changing packet IDs/wire sizes, public gameplay behavior, or copy/move/reset
semantics; new owners must stay below 100 affected TUs; pinned runtime proof
must show movement and snapshot behavior intact. Results below satisfy the
count, packet, test, and runtime checks; clean matched wall-time/perf baselines
remain open because shared-host concurrent builds dominated the snapshots.

## Measurements

Canonical attempt-mapped depfiles (`translation_unit.completed.object_path -> .d`):

| Header | Before | After | Generation/attempt |
|---|---:|---:|---|
| `physics/movement/movement-types.h` | 280 | 193 | 1648 `a66b06` |
| `physics/movement/movement-config-types.h` | new | 76 | 1643 `04cfc3` |
| `physics/collision-primitives.h` | 235 | 209 | 1645 `7ee81c` |
| `physics/collision-sweep-hit.h` | new | 7 | 1643 `04cfc3` |
| `physics/collision-contact.h` | new | 30 | 1643 `04cfc3` |
| `entities/player.h` | 228 | 228 | facade count unchanged; heavy transitive edges removed |
| `physics/movement/player-movement-state.h` | new | 14 | 1648 `a66b06` |
| `world/world.h` | 140 | 135 | heavy includes removed; facade count |
| `world/world-render.h` | new | 21 | 1645 `7ee81c` |
| `world/world-collision.h` | new | 54 | 1645 `7ee81c` |
| `map/map-mesh-types.h` | 205 | 152 | 1645 `7ee81c` |
| `map/map_common.h` | 158 | 45 | 1645 `7ee81c` |
| `physics/collision-mesh-types.h` | 164 | 98 | 1645 `7ee81c` |
| `physics/movement/collision-aabb-tree.h` | 142 | 57 | 1645 `7ee81c` |
| `physics/chunk-size.h` | 178 | 117 | 1653 `df5f8d` |
| `physics/spring-state.h` | 125 | 125 | retained by-value value floor |

Build evidence:
- gen 1642 attempt `16c56d`: compiled 10 (plus failed attempt `126e32`
  compiled 20 before one missing direct include fix), compile 88.547 s.
- gen 1643 attempt `04cfc3`: compiled 310, compile 955.641 s, total 980.328 s.
- gen 1645 attempt `7ee81c`: compiled 137, compile 513.418 s, total 538.291 s.
- gen 1648 attempt `a66b06`: compiled 260, compile 803.078 s, total 822.301 s
  (first attempt `b4d0d6` failed only on const getter conditional types).
- gen 1653 attempt `df5f8d` (coalesced snapshot): compiled 92, compile 448.865 s,
  total 473.852 s.
All shared builds reported high host CPU (92-100%) and low free RAM in
several attempts; wall times are not clean isolated benchmarks.

## Exact changes

- `devscripts/dependency_graph.py`: added `--attempt <path|id|latest>` canonical
  object-map mode with missing/duplicate/unmapped reporting; tests in
  `devscripts/quality/test_dependency_graph_gate.py`.
- World aspects: added `src/world/world-render.h` (`WorldRenderState`) and
  `src/world/world-collision.h` (`WorldCollisionState`, `CollisionSubGrid`);
  `src/world/world.h` owns deep-copying handles with inline `render()` and
  `collision()` fast paths; migrated 65 consumer sources plus `world.cpp`;
  `world.h` no longer includes map-mesh/map-common/collision-mesh/aabb/primitives
  or chunk-size. `ChunkSize` initializes from `CHUNK_SIZE` in `world.cpp`.
- Movement vocabulary: added `src/physics/movement/movement-config-types.h`,
  `src/physics/collision-sweep-hit.h`, `src/physics/collision-contact.h`;
  `physics-collision.h` forward-declares reference-only collision types.
- Player movement state: added `src/physics/movement/player-movement-state.h`;
  `player.h`/`player.cpp` own a deep-copying `PlayerMovementHandle` with inline
  `movementState()` fast path; 13 actual readers migrated; resident destructor
  shim in `src/host/player-state-destructors.cpp`.
- `config/header-fanout-allowlist.json`: ratcheted measured maxima for
  movement-types 193, world 135, map_common 45, map-mesh-types 152,
  collision-primitives 209, collision-mesh-types 98, collision-aabb-tree 57,
  chunk-size 117. Pre-existing unrelated growth entries were not raised.
- Decision logs updated in `docs/architecture/headers/header-hygiene.md` and
  `docs/specs/movement/movement.md`.

## Verification and remaining opportunities

- Packet registry `--check`: `ok packets=89`.
- Focused Python tests: 46 pass; reference/control coverage: 31/31 consumed.
- Isolated run `20261227_165126` pinned generation 1648: server/client loaded
  `game-g1648.dll`, join accepted, first snapshot tick 77, snapshots completed
  at ticks 1404 and 1959, `agent.move 1 0 60` applied 60 ticks with displacement,
  follow-up pose sample `model_loaded=true`. Server `players_avg_ms` median
  0.5903 ms (p95 0.8979 ms) over 67 windows; tick rate median 59.964 Hz; client
  FPS median 178.3. Five snapshot-starvation gaps/588 cumulative missed
  snapshots occurred under concurrent host load; no clean matched performance
  baseline is claimed. Run stopped cleanly.
- Remaining major floors: Player aggregate facade 228; collision-primitives
  core shapes 209; movement-types 193 (validation/physics broad readers);
  map-mesh-types 152 (Mesh by-value owners); spring-state 125 (by-value hot
  body/replica springs, tiny glm-only header); logging/packet/network schema
  owners remain documented structural floors. Next candidates: split
  validation state consumption, isolate Player geometry render/physics mesh
  ownership, and evaluate `Mesh::Batch`/`MapGLBObject` only after their new
  headers stay below 100 TUs.
