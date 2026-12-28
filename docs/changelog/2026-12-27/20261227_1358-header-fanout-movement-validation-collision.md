# Header fan-out: movement vocabulary, validation types, and collision include pruning

- Agent: header-fanout-v2
- Session: work-ac38f068f21a
- Issue: issue-25f5d7eea1d8
- Context: ctx-4d53a8e0b158
- Status: generations 1662 (published attempt `4bc9c9`) and 1663 (concurrent
  incremental rebuild over 1662) verified; focused checks and pinned isolated
  runtime proof completed.

## Decision record

Problem and observed evidence: canonical attempt depfiles on generation 1654
(`game-dll-20261227T173415235054Z-742858`, 716 game sources / 731 headers / 0
stale) showed `movement-types.h` affected 193 TUs, `movement-validation.h` 130,
`collision-primitives.h` 209, `player.h` 228, `world.h` 135, `map-mesh-types.h`
152 and `spring-state.h` 125. `movement-types.h` reached its 193 consumers
through only six headers: 130 through `movement-validation.h` (largely through
`multiplayer-context.h` and `server.h` even though neither needs the validation
result API), 100 through `physics-collision.h`, and 30 through
`physics-collision-shared.h`; the transport/validation headers only needed
report/config/counter declarations. `collision-primitives.h` was pulled through
reference-only headers and included by 67 implementation TUs.

Options considered:
1. Leave the umbrella includes in `multiplayer-context.h` and `server.h` and
   only rename declarations. Rejected because it would keep transmitting
   `movement-types.h` through 130+ TUs and would not reduce the real compiler
   graph.
2. Split `Capsule`, `AABB`, and `CollisionTriangle` into new collision concept
   headers. Rejected after simulation: their new owners would still reach 160,
   150, and 192 TUs respectively because collision caches, mesh colliders, and
   destructible geometry own those shapes by value; that would replace one wide
   header with several wide headers. `CollisionTriangleOBB` and smooth-seam
   topology remain together in `collision-primitives.h` as rare-change POD
   vocabulary.
3. Split movement into lifecycle, contact, validation-types, and
   collision-contact adapters; include each narrow header only from real
   consumers; forward-declare reference-only `Player`/`CollisionTriangle`/
   `Capsule`/`Mesh` uses; and remove verified unused includes. Chosen because it
   lowers the actual compiler affected-TU counts without changing layout,
   packets, wire sizes, movement formulas, or 60 Hz ordering.
4. Change `Player` or `World` by-value owners behind new handles in this pass.
   Rejected for this batch because `Npc::body` and `MultiplayerContext` remote
   maps are hot/shared ownership surfaces requiring larger copy/move/lifetime
   proof; recorded as the next highest-value opportunity.

Chosen option and rationale: keep one owner for each movement concept, make the
new concept headers leaf-sized, and remove transitive hub transmission where
headers only name references. All new headers stay below the 100-TU budget
(`movement-lifecycle.h` 98, `movement-contact-types.h` 97,
`movement-validation-types.h` 73, `collision-movement-contact.h` 7).

Falsifiable check: canonical post-build attempt depfiles must show
`movement-types.h`, `movement-validation.h`, `collision-primitives.h`,
`player.h`, `world.h`, and `map-mesh-types.h` lower than generation-1654, every
new header below 100 TUs, unchanged packet registry bytes/IDs, and pinned
runtime join/move/snapshot behavior intact. Results below satisfy the count,
packet, test, and runtime checks; clean matched wall-time and performance
baselines remain open because concurrent builds/tests saturated the host.

## Measurements

Canonical attempt-mapped depfiles (`dependency_graph.py --attempt`):

| Header | Before (1654) | After (1662/1663) |
|---|---:|---:|
| `physics/movement/movement-types.h` | 193 | 92 |
| `physics/movement/movement-contact-types.h` | new | 97 |
| `physics/movement/movement-lifecycle.h` | new | 98 |
| `physics/movement/collision-movement-contact.h` | new | 7 |
| `network/movement-validation.h` | 130 | 2 |
| `network/movement-validation-types.h` | new | 73 |
| `physics/movement/physics-collision.h` | 100 | 100 |
| `physics/movement/physics-collision-shared.h` | 30 | 30 |
| `physics/collision-primitives.h` | 209 | 198 |
| `entities/player.h` | 228 | 222 |
| `world/world.h` | 135 | 119 |
| `map/map-mesh-types.h` | 152 | 148 |
| `physics/spring-state.h` | 125 | 125 |
| `physics/movement/player-movement-state.h` | 14 | 14 |
| `network/server.h` | 72 | 72 |
| `network/multiplayer-context.h` | 89 | 89 |

Post-build graph: attempt `game-dll-20261227T182851260194Z-4bc9c9`, 716 game
sources / 736 headers / 0 stale records; all 9 remaining `--gate` growth
violations are pre-existing unrelated entries and were not raised. Task headers
were ratcheted in `config/header-fanout-allowlist.json`: `movement-types.h` 92,
`movement-validation.h` 2, `collision-primitives.h` 198, `player.h` 222,
`world.h` 119, `map-mesh-types.h` 148.

Build evidence:
- Batch 1 attempts: `4e7aef` failed compile on missing `movement-types.h` in
  `server.h` (fixed with the required direct include; `movement-types.h` still
  measured 92); `03aa2b` failed compile on `unique_ptr<World>` destructor in
  `transport-session-bridge-module.cpp` (restored `world.h`); `e95426` failed
  compile on `unique_ptr<Player>` map clear in `replay-editor-commands.cpp`
  (restored `player.h`); `3c655f` failed pre-compile on stale packet ledger
  (regenerated `config/hot-reload/packet-ledger.json`); `8a8e33` compiled all
  209 affected TUs in 1331.697 s but failed link on a concurrent mid-edit
  snapshot where `LuauScriptHost::updaterUiTick` lacked its namespace closure.
- Published build request `build-request-90f546d42bf3` (batch 2 bundled over
  batch 1; note `2538171b2829`), attempt
  `game-dll-20261227T182851260194Z-4bc9c9`, generation 1662: compiled 103,
  skipped 694, compile 1189.865 s, link 8.168 s, total 1244.58 s; host CPU mean
  83.43%, peak 100%, minimum free RAM 708.3 MB, postmortem class `over-5x`
  under concurrent host saturation and worker contention. Not a clean matched
  timing benchmark.
- Generation 1663 (`game-dll-20261227T185006631824Z-3319cc`) recompiled only
  `src/network/multiplayer-tick.cpp` over 1662 and is the clean runtime target.

## Exact changes

- New `src/physics/movement/movement-lifecycle.h`: `MovementLifecycleIdentity`
  and `sameMovementLifecycle`.
- New `src/physics/movement/movement-contact-types.h`: canonical movement
  contact enums/record, deduplicated contact set, lifecycle-scoped contact
  history, and reset/consume results.
- `src/physics/movement/movement-types.h` includes both new headers and keeps
  command/state/events/config vocabulary.
- New `src/network/movement-validation-types.h`: flags, `ClientMovementReport`,
  validation config/context/decision/reason/metrics/counters, and stateless
  helpers; `src/network/movement-validation.h` keeps only
  `MovementValidationResult` (with by-value `MovementState`) and the two result
  APIs.
- New `src/physics/movement/collision-movement-contact.h`: the three canonical
  contact classify/append adapters moved out of
  `physics-collision-shared.h`, included by the seven collision implementation
  files that call or define them.
- `src/network/multiplayer-context.h` no longer includes
  `movement-validation.h`; `src/network/server.h` includes the narrow validation
  types plus the direct `movement-types.h` required by its by-value
  `MovementCommand`/`MovementState` fields; validation consumers include the
  header they name.
- `src/physics/movement/physics-collision.h` forward-declares movement contact
  and lifecycle vocabulary instead of including `movement-types.h`;
  `physics-collision-shared.h` no longer includes movement headers.
- Pruned verified unused/reference-only includes: `player.h` removed from 10
  implementation TUs (`death-system.h`, `void-death.h`, `physics-freeze.h`,
  `player-model-load.h` forward-declare `Player`); `world.h` removed from 17
  implementation TUs and restored where `unique_ptr<World>` destruction needs
  the complete type (`transport-session-bridge-module.cpp`); `Mesh` forward
  declared in `map_loader.h` and `map_render.h`; `CollisionTriangle` forward
  declared in `weapon-fire.h`, `client-collision-world-view.h`,
  `map-boolean-geometry.h`, `map-static-union.h`, `npc-navigation.h`,
  `mesh-mass-properties.h`, and `ray-utils.h`; `Capsule` forward declared in
  `physical-body.h` and `actor-pair-collision.h`; unused
  `collision-primitives.h` removed from `pobjects/persistent-physics.h`.
- Decision log updated in `docs/architecture/headers/header-hygiene.md` and
  `docs/specs/movement/movement.md`.
- Persisted dependency and runtime evidence:
  `docs/evidence/header-fanout/20261227-canonical-fanout.md`,
  `docs/evidence/header-fanout/20261227_185514-server-tick.md`,
  `docs/evidence/header-fanout/20261227_185514-frame.md`,
  `docs/evidence/header-fanout/20261227_185514-runtime-proof.md`.

## Verification and remaining opportunities

- Packet registry `--check`: `ok packets=89`, generated header unchanged.
- Focused Python tests: `python -m unittest devscripts.quality.test_dependency_graph_gate`
  7 tests pass; `check-reference-coverage.py` and `check-control-coverage.py`
  exit 0.
- Isolated run `20261227_185514` pinned generation 1663 (`game-g1663.dll`
  SHA-256 `05aafc90880a76b44ffb047c1aa83208800d7789359bb74499ec2b0cc6c8484b`):
  server and client `game.host.probe.started` both logged generation 1663; no
  generation swap occurred; client join accepted (`local_player_id=1`) and
  playable; 104 snapshot-apply rows, 9596 received, 21 missed under concurrent
  host load; `agent.move 1 0 60` applied 60 ticks with displacement; both
  `agent.snapshot` rows logged `avatar.pose.sample` with `model_loaded=true`
  and 6 parts. Server `players_avg_ms` median 1.7064 ms / p95 4.0769 ms / max
  7.5011 ms over 107 windows; host contention lowered actual Hz to median 45.41
  (caveat: raw sample, not a clean matched performance baseline). Run stopped
  cleanly; PIDs 1872 and 32776 exited.
- Remaining floors: `player.h` 222 is mostly 148 direct implementation users
  plus by-value `Npc::body` and `MultiplayerContext::remotePlayers/remoteNpcs`;
  `collision-primitives.h` 198 is the genuine by-value collision-cache /
  collider / destructible floor; `map-mesh-types.h` 148 is Mesh/Vertex by-value
  owners; `spring-state.h` 125 is the tiny glm-only value shared by physics body
  parts and interpolation entities (verified no meaningful split);
  `world.h` 119 is direct World users after unused-include pruning;
  `movement-types.h` 92 now is state/step/Player-movement/server ownership.
- Next highest-value opportunity: move `Player` out of `Npc::body` and the two
  `MultiplayerContext` remote actor maps behind contiguous deep-copying handles
  with inline fast-path accessors, eliminating the remaining `player.h`
  transmission through `npc.h` (95 TUs) and `multiplayer-context.h` (89 TUs);
  this requires movement/server copy/lifetime semantics proof. Then isolate
  `Meshes`/`Vertex` only if `destructible-geometry.h` can drop its full
  `map-mesh-types.h` dependency without creating another >100-TU owner.
