# Header hygiene and fan-out budget

## R-HEADER-USAGE-01 — Header usage analysis

Decision 2026-12-25, `issue-196c3045b4cb`. Pilot the removal of
`physics-types.h` from `debug-visuals.h`. Its two physics types occur only
in reference parameters, so forward declarations preserve the function
signatures. Include the definitions in the implementation. The baseline
compiler graph reports 338 physics dependents and 138 debug-visuals dependents.
The expected reduction is limited to consumers with no other path to the
physics header. Verify the rebuilt dependency graph and DLL link before
claiming a reduction. Existing wire structs and object layouts stay unchanged.

Decision 2026-12-25, `issue-196c3045b4cb`. Review the Debug facade's
`structured-log.h` include as the next tranche. The facade's declarations use
no structured logging types. The project include graph predicts 162 sources
could lose that dependency, with six apparent direct structured API users
requiring explicit includes. Move those includes to their users and retain
all existing function signatures and logger definitions. This is a broad
one-time rebuild. Validate the full DLL link and actual compiler depfiles;
lexical analysis cannot establish all transitive requirements.

Decision 2026-12-25, `issue-196c3045b4cb`. Narrow
`community-match-client.h` to forward declarations of its three packet
reference parameters. Include the gamemode schema in the implementation.
The umbrella currently reaches 201 sources and this header reaches 28.
Verify packet fanout after compilation. Packet definitions, packing and IDs
remain unchanged.

Build 838eec exposed that the community header also stores
`ProceduralWorldNetworkState` by value and uses `DUEL_PHASE_WAITING`.
Include the gamemode schema there, with its current snapshot and combat
assertion prerequisites. The narrower dependency is verified by the next build.

Attempt 0f84df also exposed player packet size assertions in the gamemode
schema. Include `packet-player.h` before the gamemode schema. All external
`sizeof` references in that schema have been checked against their owners.

Decision 2026-12-26, `issue-25f5d7eea1d8` (owner `header-fanout-impl`).
Implement the safe header fan-out program and measure it on compiler depfiles
instead of lexical includes. Chosen option: remove the unused
`debug-log.h` -> `config.h` edge and `map_common.h` -> `map-mesh-types.h` edge;
narrow hub headers (`terminal-state.h`, `resident-state-module.h`,
`multiplayer-context.h`, `server.h`, `world.h`, `camera.h`, replay/duel/weapon
headers) with forward declarations and direct includes at actual consumers;
split vocabulary headers into one-concept headers (`collision-constants.h`,
`collision-primitives.h`, `collision-owner-kind.h`, `collision-mesh-types.h`,
`physics-body-types.h`, `chunk-size.h`, `actor-final-pose-state.h`,
`weapon-definition.h`, `weapon-runtime-types.h`, `weapon-bounce-mode.h`,
`avatar-cosmetic-types.h`, `chat-state.h`, `audio-buffer-analysis.h`); and
move packet IDs and top-level structs out of `packets.h` into
`packet-ids.h`, `packet-header.h`, `packet-player.h`, `packet-combat.h`, and
`packet-session.h`, leaving `packets.h` as an umbrella with zero active
dependents. Rejected options: splitting wire structs or changing enum
underlying types/layouts to make more types forward-declarable was rejected
because it changes protocol/layout/ABI contracts for a compile-time metric;
duplicating declarations or creating parallel owners was rejected because it
breaks one-owner and can drift; moving includes by lexical scans alone was
rejected because compiler depfiles are the authority. Retained floors are
real by-value and API users (for example `collision-primitives.h` 300,
`map-mesh-types.h` 292, `physics/movement/movement-types.h` 282,
`vip/vip-appearance.h` 270, `avatar-rig.h` 266, `actor-body.h` 258,
`debug-log.h` 248, `structured-log.h` 243; `pch.h` 697 is forced include).
Measured before/after compiler graph for generation 1594 build
`game-dll-20261226T031152568014Z-468149`: `physics-types.h` 308 -> 0
(`collision-primitives.h` new floor 300), `weapon-types.h` 289 -> 0
(`weapon-runtime-types.h` new floor 235, `weapon-definition.h` new floor 161),
`config.h` 280 -> 65, `debug-log.h` 272 -> 248,
`weapon-collision-config.h` 250 -> 6, `actor-final-pose.h` 250 -> 7,
`avatar.h` 262 -> 40, `chat-bubble.h` 256 -> 23, `map_common.h` 218 -> 158,
`map-mesh-types.h` 305 -> 292, `physics/config.h` 231 -> 117, `packets.h`
176 -> 0, `replay-factory.h` 128 -> 22, `replay-camera.h` 126 -> 6,
`weapon-viewmodel.h` 128 -> 31, `duel.h` 102 -> 27, `replay.h` 153 -> 70,
`game-host-abi.h` 170 -> 121, `world.h` 179 -> 140, `camera.h` 160 -> 125.
Falsifiable check and result: dependent compiler counts must fall without
changing packet IDs, wire sizes, or runtime join/snapshot behavior. Generation
1594 compiled 101/695 skipped in 168.852 s (published 2026-12-26T03:15Z); the
generated `packet-registry-v1.h` is byte-identical (89 packets) and
`packet_registry_codegen.py --check` passes; 39 focused Python tests pass;
isolated run `20261226_032041` (EXE SHA-256
`bc65184e...0ada6b`, pinned generation 1594, hot-swapped to published 1595)
joined, applied 6934 snapshots with 0 missed, and completed a client terminal
command. Remaining ranked opportunities are queued in `issue-25f5d7eea1d8`:
move by-value cold state behind handles (VIP/rig/body/animation/input), split
physics primitives by value/reference use, narrow packet player/snapshot common
headers after multiplayer queues are pimpl'd, and consolidate the remaining
audit-only `debug-log`/logger floor.

Decision 2026-12-26, `issue-25f5d7eea1d8` (owner `player-fanout`), Player
hybrid boundary phase 2. Investigation of `class Player` found that its
by-value members, not unused includes, are the dominant remaining fan-out
transmitter: `physics-body-types.h` 233, `animation-clip-types.h` 235,
`weapon-bounce-mode.h` 233, `avatar-cosmetic-types.h` 245, `chat-state.h` 233,
`avatar-rig.h` 266, `vip-appearance.h` 270, `actor-body.h` 258,
`weapon-runtime-types.h` 235, `map-mesh-types.h` 292, `movement-types.h` 282,
`collision-primitives.h` 300. Chosen option: keep hot simulation fields
(position, velocity, movement/jump/dash/ground/contact state, input) by value;
move cold/configuration and presentation-only state out of the Player header
without changing gameplay or network contracts:
1. move the animation configuration vocabulary (`AvatarStateMap`,
   `AvatarAnimationSet`, `WeaponPoseConfig`, `LayeredAnimConfig`,
   `PoseOverlayConfig`, `DashPoseConfig`, `FreezePoseConfig`,
   `PlayerProceduralConfig`) to `entities/player-animation-types.h`; Player
   keeps only a forward-declared `const AvatarAnimationSet*` pointer;
   `player-avatar-animations.h` and `player-animation-config.h` include the new
   owner instead of `player.h`;
2. move `PendingPlayerModel` (and its `tinygltf`/JSON dependency) to
   `entities/player-model-load.h`, which only the loader implementation
   includes; `player.h` keeps a forward-declared `shared_ptr<PendingPlayerModel>`;
3. store cosmetic slots in an immutable shared vector behind the existing
   `getCosmetics`/`setCosmetics` methods plus `clearCosmetics`, so `player.h`
   only forward-declares `CosmeticSlot`;
4. wrap `ActorChatState` and `WeaponCollisionRuntimeDebug` in opaque value
   handles with deep-copy semantics and accessors/operators, moving their
   definitions to `gui/hud/chat-state.h` and
   `combat/weapon-collision-debug.h`; Player copy/move behavior must remain
   value-equivalent (deep copy on Player copy, no shared mutable state);
5. store the immutable per-avatar `AvatarRig` as a shared immutable value
   behind `avatarRig()`/`setAvatarRig()` (the same lifetime model already used
   by Player's `animationSet` pointer into `AvatarAnimationRegistry`), so
   `player.h` only forward-declares `AvatarRig`.

Rejected options: moving type definitions into another header while keeping
the same by-value Player members was rejected because the new header simply
inherits the same 233-300 dependent fan-out; putting hot simulation fields
behind pointers was rejected because it adds hot-loop indirection for no
header win; splitting wire structs or changing packet layouts was rejected
because network and ABI contracts stay unchanged; duplicating declarations or
adding parallel owners was rejected because they drift. Falsifiable check:
after a shared approved DLL build, compiler depfiles must show reduced fan-out
for the split headers without changing packet IDs, wire sizes, Player copy
semantics, or runtime join/snapshot behavior. Specifically expected compiler
reductions relative to the generation-1603 graph: `animation-clip-types.h`
235 -> only animation/avatar/editor consumers; `avatar-cosmetic-types.h`
245 -> ~40; `chat-state.h` 233 -> ~23; `weapon-bounce-mode.h` 233 -> ~6;
`avatar-rig.h` 266 -> ~107; `player.h` must not include any of those headers
and `player-avatar-animations.h`/`player-animation-config.h` must no longer
depend on `player.h`. Validate with a full approved build, dependency graph,
packet registry check, focused tests, and a pinned isolated join/snapshot run.
Rollback is per-change: restore the by-value member/include and remove the new
header include from affected consumers.

Measured result (2026-12-26, generation 1610, build
`game-dll-20261226T181013677916Z-bc19cf`, revision
`cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`; compiler
depfiles: 861, 715 sources, 718 headers, 0 stale). Actual before -> after:
`avatar-cosmetic-types.h` 245 -> 41, `chat-state.h` 233 -> 25,
`weapon-bounce-mode.h` 233 -> 12, `avatar-rig.h` 266 -> 117,
`animation-clip-types.h` 235 -> 36, `vip-appearance.h` 270 -> 157,
`actor-body.h` 258 -> 92, `actor-final-pose-state.h` 233 -> 98,
`player.h` 233 -> 228; new headers `player-animation-types.h` 34,
`weapon-collision-debug.h` 9, `player-model-load.h` 1. `player.h` no longer
includes any of `animation-clip-types.h`, `avatar-cosmetic-types.h`,
`chat-state.h`, `weapon-bounce-mode.h`, `avatar-rig.h`, `actor-body.h`,
`actor-final-pose-state.h`, `vip-appearance.h`, `tinygltf/tiny_gltf.h` or
`nlohmann/json.hpp`. `config/header-fanout-allowlist.json` was ratcheted to the
measured maxima for these headers; six pre-existing growth entries were not
raised (`pch.h`, `movement-types.h`, `structured-log.h`, `ui-system.h`,
`terminal.h`, `game-state.h`). Build 1610 compiled 122/674 skipped in 308.475s
(compile 284.184s, link 5.410s); earlier convergence attempts failed only on
direct complete-type errors exposed by the removed hub includes (`player.cpp`
aggregate value-init, `aim-commands.cpp` incomplete Player,
`multiplayer-tick.cpp` VIP accessor, `main-menu-command-module.cpp` incomplete
ActorChatState, `player-animation.cpp` rig scope, `main-systems.cpp` incomplete
AnimationSet). Verification: packet registry check `ok packets=89` with no
generated header diff; 45 focused Python tests pass; isolated run
`20261226_181713` pinned EXE `2026-12-26T03:38:38.587791Z` and generation 1610
loaded `game-g1610.dll` on server and client (SHA-256 `6c1cf889...`), accepted
client join, applied 6752 snapshots with 0 missed, and completed command
`agent.snapshot` at tick 2567. Remaining Player by-value floors are
`collision-primitives.h` 298, `map-mesh-types.h` 287, `movement-types.h` 280,
`physics-body-types.h` 228, `weapon-runtime-types.h` 231, `vip-appearance.h`
157, `avatar-rig.h` 117, `actor-final-pose-state.h` 98 and `actor-body.h` 92;
reducing them further needs the model/weapon-runtime/movement ownership
changes listed in `issue-25f5d7eea1d8`.

Decision 2026-12-26, issue-25f5d7eea1d8, context
`ctx-fc41dabfbadb`. Implement the residual Player geometry and weapon
runtime ownership tranches without changing hot movement ownership, gameplay,
packet/wire layouts, or module ABI:
1. Add `src/entities/player-geometry.h` defining `PlayerGeometryState` for
   `renderMesh`, `nodes`, `restLocalTransforms`, `bodyColliders`, `bodyParts`,
   `bodyPartMeshes`, `origin`, `movementCapsule`, `perfectPoseSkeleton`, and
   `physicalBody`, with the geometry struct definitions moved from
   `player.h`. `Player` keeps one contiguous state behind an opaque deep-copy
   handle and a `geometry()` accessor; copy/move/reset/load semantics remain
   value-equivalent. Reuse the existing `CachedPlayerModel`/`playerModelCache`
   ownership and fresh-collider copy semantics; do not add a parallel model
   cache.
2. Add `src/combat/player-weapon-runtime.h` defining the `Player` weapon
   runtime map handle (`unordered_map<string, WeaponRuntime>`) behind a
   deep-copying `weaponRuntimes()` accessor. Do not touch the separate
   `ServerPlayer` weapon-runtime map in `network/server.h`. Keep
   `WeaponRuntime`/`DamageContext`/`ShotClaim` definitions and wire layouts
   unchanged.
Rejected options: relocating declarations while keeping by-value members
(fan-out simply moves to the new header); sharing immutable per-player model
vectors by default (changes lifetime/cache-clear semantics and copy behavior;
defer until separately measured); a global Player pimpl/many small pointers
(hot-path and allocation risk); moving `MovementContactSet`/`History`/air
debug/sprint without a hot-path measurement and movement owner decision
(preserved by value in this tranche). Falsifiable check: after an approved
root-dev-loop build, canonical post-build compiler depfiles show
`physics-body-types.h` from 228 to about 67 affected TUs,
`collision-primitives.h` from 298 to about 234, `map-mesh-types.h` from 287 to
about 205, and `weapon-runtime-types.h` from 231 to about 68; `player.h` no
longer includes those headers; packet registry check remains `packets=89` with
unchanged generated bytes; focused tests and a pinned isolated join/snapshot
run pass without behavior change. Rollback is per handle: restore the by-value
member and includes, removing the new owner header includes from readers.

Decision 2026-12-26, issue-25f5d7eea1d8, context
`ctx-fc41dabfbadb`. Keep the `SpringState` value vocabulary in
`src/physics/spring-state.h`, included by `physics/physics-body-types.h` and
`network/multiplayer-context.h`. `PhysicsBodyPart` and other body-part types
still live in `physics-body-types.h`; interpolation only needs the two-vector
render spring and must not inherit the full Collider/BodyPart closure through
`Player`. The minimal reader include audit also removed false-positive direct
heavy includes (for example `ShaderStage::Vertex` matching `Vertex`, and
`PhysicalShapeKind::Capsule` matching `Capsule`) while keeping direct includes
only where complete types or accessors are named. Falsifiable check: canonical
post-build depfiles show `physics-body-types.h` near 55 affected TUs without
the multiplayer-context closure, `collision-primitives.h` near 244,
`map-mesh-types.h` near 208, and `weapon-runtime-types.h` near 70; the new
`spring-state.h` has only its two real writer groups. Rollback is a one-line
move of the struct back into `physics-body-types.h` plus restoring the
interpolation include; no behavior or wire data changes.

Measured 2026-12-26, generation 1618 (`game-dll-20261226T230150723587Z-4fef84`,
revision `9b091dda0cd49d426f0e0f15fbcc5d469206c06657db864ce6706d390bc11d03`,
DLL SHA-256 `78e7f4c2d6d18db09bcb090776a66b7b2d542f9631efc676446f1ad88d928f56`):
canonical post-build compiler depfiles (716 source TUs from the attempt
`translation_unit.completed.object_path -> .d` map) show
`physics/collision-primitives.h` 298 -> 235,
`map/map-mesh-types.h` 287 -> 205,
`physics/physics-body-types.h` 228 -> 56,
`combat/weapon-runtime-types.h` 231 -> 68,
`entities/player.h` 228 -> 227,
`physics/movement/movement-types.h` 280 -> 280 (unchanged; hot movement
ownership preserved), new `entities/player-geometry.h` 56,
`combat/player-weapon-collision-state.h` 19, `combat/player-weapon-runtime.h`
23, and `physics/spring-state.h` 125. `config/header-fanout-allowlist.json` was
ratcheted to these measured maxima and records the new spring-state header.
Packet codegen check passed `packets=89` with unchanged generated registry
header; 45 focused Python tests, reference coverage, and control coverage
passed; pinned generation-1618 isolated run `20261226_232223` loaded the
published DLL on server/client, accepted client join, completed
`agent.snapshot player-header-fanout-check`, and logged `avatar.pose.sample`
with `model_loaded=true` and 6 parts (48 cumulative snapshots missed under
concurrent host CPU saturation; see issue record for the contention caveat).

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-42b02d2cdb53`.
Reconcile fan-out measurements from canonical attempt depfiles before further
header work, then prune reference-only includes without changing ownership.
Chosen option: add `--attempt` to `dependency_graph.py` so it uses the attempt
`translation_unit.completed.object_path -> .d` mapping, reports missing and
duplicate rows, and ignores orphaned shared-cache depfiles; remove `world.h`
from headers whose declarations only take `World&`/`World*` and add direct
`world.h` includes to the implementations that need complete `World`; remove
`map-mesh-types.h` from `map-loader-mesh.h` using `Mesh`/`Vertex` forward
declarations. Rejected options: accepting raw shared-cache counts (orphan
object hashes duplicate/stale records); moving full `World` or `Mesh` definitions
into new wide headers (the new owner inherits the same fan-out); and adding
project headers to the PCH (forbidden and hides dependencies). Falsifiable
check: canonical generation-1638 baseline counts must match the attempt map with
zero stale records; after the approved build, direct `world.h` transmission
must decrease and no new wide header may appear. Before counts: `world.h` 140,
`world-gltf-loader.h` 14, `procedural-world-client.h` 6, `map-loader-mesh.h` 11,
`map-mesh-types.h` 205, `movement-types.h` 280, `collision-primitives.h` 235,
`player.h` 228, `spring-state.h` 125. Measured after retry attempt
`game-dll-20261227T154704226836Z-16c56d` (generation 1642, revision
`7b5e78ab...`): `world.h` 140 -> 135, `map-mesh-types.h` 205 -> 204,
`collision-primitives.h` 235 -> 233, `collision-mesh-types.h` 164 -> 161,
`collision-aabb-tree.h` 142 -> 137, `chunk-size.h` 178 -> 175, `map_common.h`
158 -> 153. The canonical post-build graph has 716 game sources, 725 headers,
and zero stale records; the failed first attempt `126e32` exposed missing direct
`world.h` include in `world-gltf-loader.cpp`, now fixed. The published attempt
compiled 10 TUs (88.547 s compile; the failed attempt compiled 20 before the
one compile error), total affected TUs 30; host peak CPU was 100% with 909 MB
minimum free RAM, so wall time is not a clean isolated benchmark.

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-42b02d2cdb53`.
Split narrow vocabulary out of movement and collision hubs without changing
layout, values, or simulation semantics: extract `MovementConfig` and its
tuning enums into `physics/movement/movement-config-types.h`, and extract
`SweepHit`/`Contact` result records into `physics/collision-sweep-hit.h` and
`physics/collision-contact.h`. Update direct consumers to include the concept
they name; `physics-collision.h` forward-declares `AABB`,
`CollisionTriangle`, and `SweepHit` instead of including collision primitives
because its declarations only use references. Rejected options: keeping the
hub include in `collision-primitives.h`/`movement-types.h` as a compatibility
umbrella would make the new headers inherit the same 200+ TU fan-out; keeping
`MovementConfig` in `movement-types.h` would make the new owner inherit 280 TUs;
moving definitions without updating direct consumers would only rename the
problem. New headers are expected below the 100-TU limit (predicted config
owner ~70, sweep/contact owners <100); Core collision shapes stay in
`collision-primitives.h` until World aspect separation lowers its transitive
fan-out enough to split them safely. Falsifiable check: after the approved
build, canonical depfiles must show lower `movement-types.h` and
`collision-primitives.h` counts with the new owners measured and below 100;
packet/wire bytes and behavior must be unchanged. Before counts (generation
1642): `movement-types.h` 280, `collision-primitives.h` 233, `player.h` 228,
`world.h` 135. Measured after published attempt
`game-dll-20261227T155408217824Z-04cfc3` (generation 1643, canonical 716
sources/728 headers/0 stale): `movement-types.h` 280 -> 270,
`collision-primitives.h` 233 -> 232; new owners `movement-config-types.h` 76,
`collision-contact.h` 30, `collision-sweep-hit.h` 7; `movement-validation.h`
130 and `physics-collision.h` 100. The small hub reduction shows that most
consumers still reach the hubs through other owners; the new owners are below
the 100-TU budget and their edit cost is now separated. Attempt compiled 310
TUs, skipped 487, compile 955.641 s, total 980.328 s, host peak CPU 100%,
minimum free RAM 312 MB, max queue wait 939.6 s; concurrent edits to
`luau-code-editor.*` and `map-editor.cpp` also entered the snapshot, so this is
a contended shared build rather than a clean isolated benchmark.

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-42b02d2cdb53`.
Split World's cold/render and collision aspects behind contiguous deep-copying
handles in `world-render.h` and `world-collision.h`; `World` keeps the lightweight
core block/sphere/chunk/spawn vocabulary by value and exposes `render()` and
`collision()`. Move aspect field definitions out of `world.h` only with matching
direct-include updates in every consumer; preserve World copy/move value
semantics, background loader moves, `clear`, `rebuildChunks`, `getNearby`,
`pickSpawnPoint`, and `finalize` behavior. Hot collision callers keep one aspect
allocation per World and use a cached/inline aspect reference rather than
per-field allocations. SpawnPoint/Plane remain in `world.h` for now because they
are lightweight glm/string values and are not a heavy transitive include; a
future `world-spawns.h` split is optional if spawn edits become frequent.
Rejected options: relocating declarations while keeping World members by value
(new headers inherit the same 135-200 TU fanout); one all-encompassing World
pimpl (reintroduces the heavy closure); changing HeadlessWorld to match
(separate server authority owner). Falsifiable check: post-build canonical
depfiles must show `world.h` no longer transmitting `map-mesh-types.h`,
`map_common.h`, `collision-mesh-types.h`, `collision-aabb-tree.h`, and
`collision-primitives.h`; each new aspect owner must be measured below 100 TUs;
pinned join/snapshot and tick/frame sample checks must show no material
movement/collision regression. Measured after published attempt
`game-dll-20261227T161913887866Z-7ee81c` (generation 1645, canonical 716
sources/730 headers; 4 analytics sources stale only because of concurrent edits
after the build): `map_common.h` 153 -> 45, `collision-mesh-types.h` 161 -> 98,
`collision-aabb-tree.h` 137 -> 57, `map-mesh-types.h` 204 -> 152,
`collision-primitives.h` 232 -> 209, `world.h` 135 (same facade reader count,
heavy closure removed), new `world-render.h` 21 and `world-collision.h` 54.
Attempt compiled 137 TUs, skipped 660, compile 513.418 s, link 3.484 s, total
538.291 s; host peak CPU 100%, min free RAM 879 MB, max queue wait 504.2 s. The
first attempt failed pre-worker only on stale packet-ledger line references from
the source line shifts; regenerated ledger and `--check` passed (`packets=89`).

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-42b02d2cdb53`.
Move Player's movement contact history, air debug, and sprint values into a
contiguous `PlayerMovementState` behind an opaque deep-copying handle in
`physics/movement/player-movement-state.h`; `player.h` drops its
`movement-types.h` include while preserving fixed 60 Hz movement behavior and
copy/move/reset semantics. Only actual readers include the new header and cache
one state reference per fixed-tick operation. This is gated on the movement
Decision log and a before/after tick measurement; if the pointer indirection
regresses, keep hot contact/history by value and move only cold fields. Rejected
options: keeping by-value Player members while renaming the header (new owner
inherits Player's 228-TU fanout); splitting hot fields into per-field
allocations. Falsifiable check: `player.h` has no movement-types dependency,
the new owner's fanout equals its real reader set (well below Player's 228),
and movement server/client tick timings stay within the agreed noise.
Measured after published attempt `game-dll-20261227T163635584201Z-a66b06`
(generation 1648, canonical 716 sources/731 headers; 1 analytics source stale
from concurrent edits): `movement-types.h` 270 -> 193,
`player-movement-state.h` 14, `player.h` 228; `player.h` no longer includes
`movement-types.h`. The retry attempt compiled 260 TUs, skipped 537, compile
803.078 s, total 822.301 s; the first attempt `b4d0d6` failed only on a const
getter conditional type mismatch, fixed by explicit const reference casts in
both Player and World inline handle accessors. Pinned isolated run
`20261227_165126` on generation 1648: server/client loaded
`game-g1648.dll`, client join accepted, first snapshot tick 77, snapshot command
completed at tick 1404, `agent.move 1 0 60` applied for 60 ticks with position
displacement, and follow-up snapshot at tick 1959 logged `model_loaded=true`;
server `players_avg_ms` median 0.5903 ms / p95 0.8979 ms / max 1.1489 ms over
67 windows, median tick rate 59.964 Hz, client median FPS 178.3. The run logged
5 snapshot-starvation gaps / 588 cumulative missed snapshots under concurrent
host load, so this is behavior proof with a contention caveat, not a clean
matched performance baseline. Packet registry check remains `packets=89`, 46
focused Python tests and reference/control coverage checks pass.

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-42b02d2cdb53`.
Remove `physics/chunk-size.h` from `world.h` by initializing `World::chunkSize`
from `CHUNK_SIZE` in the existing `world.cpp` owner through an out-of-line
default constructor; this keeps one constant owner while stopping 135 World
consumers from transmitting the header. Rejected options: duplicating the
`3.0f` literal in `world.h` (two owners could drift), keeping the include and
accepting the floor (the header is a tiny POD constant but had 175 affected
TUs), or moving the constant into a new broad header (renames the fan-out).
Measured after published attempt `game-dll-20261227T171957309775Z-df5f8d`
(generation 1653; shared snapshot also contained concurrent updater/network
changes): `chunk-size.h` 175 -> 117 (`physics/config.h` remains the real 117-TU
consumer floor); `world.h` remains 135. The earlier batch 5 attempts failed for
unrelated concurrent-tree/snapshot issues (stale `UpdateClient` snapshot link
error and a temporary peer compile error), not this header change; allowlist
ratcheted to 117.

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-4d53a8e0b158`.
Split the movement vocabulary and its validation facade without changing any
struct layout, values, or simulation behavior. Extract
`physics/movement/movement-lifecycle.h` (`MovementLifecycleIdentity` and
`sameMovementLifecycle`) and `physics/movement/movement-contact-types.h`
(contact enums/record/set/history/reset results) from `movement-types.h`;
`movement-types.h` includes both so existing state/step consumers keep one
include. Split `network/movement-validation-types.h` (flags, report/config,
outcome enums, metrics, counters, and stateless validation helpers) from
`network/movement-validation.h` (only `MovementValidationResult` with its
by-value `MovementState`, plus `validateClientMovementReport` and
`applyMovementValidationCounters`). Remove the unused
`network/movement-validation.h` include from `multiplayer-context.h`, switch
`server.h` to the types header, update each validation consumer to include the
header it names, and forward-declare movement contact/lifecycle vocabulary in
`physics-collision.h` while `physics-collision-shared.h` includes the contact
header directly. Also prune verified no-symbol direct includes of `player.h`,
`world.h`, and `player-model-load.h` and forward-declare `Mesh` in
`map_loader.h` and `CollisionTriangle` in `weapon-fire.h`, adding direct
includes to implementation users. Rejected options: keeping the broad umbrella
include in `multiplayer-context.h`/`server.h` (would keep transmitting
`movement-types.h` through 130+ TUs); extracting contact types while leaving
`MovementState` by value without a handle (contact edits still rebuild state
consumers, which is documented as the remaining by-value floor); deleting
declarations instead of splitting (breaks owners); moving wire/layout types
(changes protocol/ABI for a compile-time metric). Falsifiable check: after an
approved root dev-loop build, canonical attempt depfiles must show
`movement-types.h` and `movement-validation.h` affected TUs well below the
generation-1654 baseline (193 and 130), new headers below 100 TUs,
`player.h`/`world.h`/`map-mesh-types.h` no larger, and packet registry bytes
and behavior unchanged.

Decision 2026-12-27, `issue-25f5d7eea1d8`, context `ctx-4d53a8e0b158`.
Split the canonical movement-contact append/classify adapters out of
`physics/movement/physics-collision-shared.h` into
`physics/movement/collision-movement-contact.h`, and include it only from the
seven collision implementation files that call or define those adapters. This
keeps collision shared helpers from transmitting movement contact/lifecycle
headers to collision TUs that never build or append a contact. Prune
reference-only `player.h` includes from `combat/death-system.h`,
`void-death/void-death.h`, and `physics/movement/physics-freeze.h`; forward
declare `Mesh` in `map_render.h`; forward declare `CollisionTriangle` in
`client-collision-world-view.h`, `map-boolean-geometry.h`,
`map-static-union.h`, `npc-navigation.h`, `mesh-mass-properties.h`, and
`ray-utils.h`; forward declare `Capsule` in `physical-body.h` and
`actor-pair-collision.h`; and remove the unused `collision-primitives.h`
include from `pobjects/persistent-physics.h` (`Capsule` there is only an enum
value). Rejected options: splitting `Capsule`, `AABB`, or `CollisionTriangle`
out of `collision-primitives.h` (simulated new owners remain 160, 150, and 192
affected TUs because world collision caches, mesh colliders, and destructible
geometry own those shapes by value; that would create replacement wide headers
without reducing the true by-value floor). `CollisionTriangleOBB` and smooth
seam topology remain in `collision-primitives.h` for now because their
independently split owners would reach 98 TUs and those POD definitions rarely
change. `physics/spring-state.h` floor verified: it is a 24-byte glm-only value
owned by `PhysicsBodyPart`/`PlayerGeometryState` and multiplayer interpolation
entities; its 125-TU count is the real two-header union, so no split is
justified. Falsifiable check: canonical post-build depfiles must show
`collision-primitives.h` below 209, `player.h` below 228, `world.h` below 135,
`movement-types.h` below 100, `movement-validation.h` below 10, and every new
header below the 100-TU budget, with unchanged packet IDs and behavior.

The dependency graph tool should report which declarations in a selected
header are mentioned by files that directly include it. Report source and
header consumers separately, alongside the compiler-derived affected-source
count and stale-dependency coverage. This lexical analysis identifies candidates
for review. It cannot establish that an include is safe to remove.

Use `python devscripts/dependency_graph.py --usage src/entities/player.h` for
the summary and `--usage-json` for the consumer details. Scan project sources
and headers under `src`. Preserve the existing graph and gate behavior.

Use `--usage-top 20` to rank and summarize multiple headers from one scan.
Use `--usage-top 0` to include all headers in the dependency graph.
The JSON form includes consumer details for each selected header.

Good evidence is a direct include with its source location and observed
declaration names. Bad evidence is an automatic removal based solely on a
missing name, since macros, inferred types and transitive dependencies may
require the include. Validate proposed changes through the root dev-loop.

### Decision log

2026-12-22, `ctx-7845ffacf7f6`, `issue-196c3045b4cb`. Extend the existing
dependency graph with a read-only usage report. A separate scanner would
duplicate the dependency inventory. Measure the player header and repeat the
report on other high-fan-out headers to check its usefulness.

The first separation moves the existing animation clip declarations into
`src/entities/animation-clip-types.h`. The animation sampler includes that
header directly. `player.h` continues to expose the declarations to existing
consumers. This preserves their source compatibility while removing the
sampler's dependency on the full player definition. The initial move causes
a one-time rebuild of existing player consumers.

Status: active architecture rule; NPC/FCS tranche in progress, broader split
tracked by `issue-196c3045b4cb`.

## Purpose

Reduce edit-to-evidence time by making a header change rebuild as few
translation units as practical. Hot game-DLL reload is one accelerator; this
rule also covers config/data reload, smaller translation units, warm runtimes,
and offline journal analysis.

A successful build is not behavior proof. Header work is compile-latency work
and must stay behavior-neutral unless a separate behavior proof exists.

## Measure first

Use the compiler-generated dependency graph, not intuition:

```text
python devscripts/dependency_graph.py --top 50
python devscripts/dependency_graph.py --affected <header>
python devscripts/dependency_graph.py --dependents <header>
```

Record the affected-source count in the build note for any header edit.

## Baseline (2026-11-23)

Direct fan-in from `devscripts/dependency_graph.py`:

| Header | Fan-in | Classification | First action |
|---|---:|---|---|
| `src/pch.h` | 456 | Precompiled header, third-party only | Keep stable; never add project headers. |
| `src/debug/structured-log.h` | 355 | Resident logging interface | One-time cold split after NPC tranche; ABI review. |
| `src/physics/physics-types.h` | 313 | Physics/collision vocabulary | Split by concept (later tranche). |
| `src/physics/movement/movement-types.h` | 293 | Movement vocabulary | Split command/state/config/contact. |
| `src/combat/weapon-types.h` | 287 | Weapon definition/runtime | Split ids/definition/runtime/recoil. |
| `src/vip/vip-appearance.h` | 287 | Cosmetic types | Remove from broad aggregates. |
| `src/map/map-mesh-types.h` | 285 | Map/collision/render types | Split collision from render mesh types. |
| `src/config.h` | 284 | Global debug flags | Split by domain; NPC flags first. |
| `src/entities/avatar-rig.h` | 281 | Rig/capability types | Split identity from render/movement data. |
| `src/debug/debug-log.h` | 276 | Debug macros | Keep thin; split formatting if needed. |
| `src/entities/actor-body.h` | 271 | Actor body state | Split body/collision/animation. |
| `src/avatar/avatar-autosave.h` | 255 | Autosave types | Keep out of generic actor headers. |
| `src/avatar/avatar.h` | 255 | Avatar types | Include only in avatar owners. |
| `src/gui/hud/chat-bubble.h` | 244 | HUD type | Remove from non-HUD includes. |
| `src/combat/weapon-collision-config.h` | 243 | Collision config | Split from generic weapon types. |
| `src/entities/player.h` | 243 | Player aggregate (958 lines) | Hybrid split after NPC tranche. |
| `src/physics/movement/actor-final-pose.h` | 243 | Final-pose state/solver | Split state from solver interface. |
| `src/physics/config.h` | 228 | Global dimensions/movement constants | Extract `player-dimensions.h`. |
| `src/map/map_common.h` | 210 | Map common | Narrow includes. |
| `src/network/packets.h` | 187 | Packet aggregate | Per-family schema includes only. |
| packet schema headers | 182 each | Network schema aggregates | Include only in network owners. |
| `src/host/abi/game-host-abi.h` | 180 | Cold ABI | Change only with EXE/ABI review. |
| `src/npc/npc.h` | 143 | NPC aggregate (464 lines) | First active tranche. |
| `src/npc/npc-utility.h` | 147 | Utility types/actions | Split pure types from executor. |
| `src/npc/npc-behavior.h` | 145 | Behavior tuning | Split types from profile execution. |

Observed build cost: changing `src/npc/npc.h` affected 143 sources and the
gen568 whole-game build took 1,756.786 s across 642 sources.

## Header classes

Every header states its purpose, owner, and one class:

- **POD/type header** — no behavior, no heavy includes, safe to include widely.
- **Owner interface** — declares one owner; forward-declares other owners.
- **Implementation detail** — included only by that owner's `.cpp` or a narrow
  detail header.
- **Cold ABI** — `src/host/abi/**`; changing it requires EXE/ABI review.
- **PCH** — third-party and system only; no project headers.

## Rules

1. One concept per header. Do not append unrelated types to a common header.
2. Public headers forward-declare unless the interface needs the complete type.
3. Include only what the declaration needs; move includes to the `.cpp`.
4. Include direction is one-way: `*-types.h` → owner interface → orchestration.
   Never include a higher layer from a lower layer.
5. No project headers in `src/pch.h`.
6. A new cross-owner call uses a narrow interface header with plain data, not a
   full mutable owner class.
7. Prefer composition of small state sub-structs over one large mutable class.
   Hot simulation fields stay by value; cold animation/network/render/cosmetic
   state may move behind pointers or separate headers (hybrid boundary).
8. Header-only changes are behavior-neutral. Do not mix them with gameplay
   changes in the same build.
9. Split large translation units along owners when practical so one edit
   compiles less.
10. Prefer JSON/config/data for tuning; compile only for structural behavior.

## Fan-out budget

For a changed header, use `dependency_graph.py --affected`:

| Affected sources | Requirement |
|---:|---|
| 0–20 | Normal header edit. |
| 21–50 | State the count in the build note and keep the change narrow. |
| 51–100 | Write a short fanout plan in the issue/build note before editing. |
| >100 | Human/root review before editing; prefer splitting first. |

No new common header above 100 affected sources. Existing high-fanout headers
are reduced in tranches, not by adding more to them.

## Workflow

1. Run `dependency_graph.py --affected <header>`.
2. If over budget, split into type/interface/detail headers before adding.
3. Use an edit lease for each header.
4. Build header-only changes separately from behavior changes; request one
   batch build through the root dev-loop after the split is coherent.
5. Re-run the dependency graph and record the before/after affected counts and
   build time.
6. Update the feature record or issue with the measurement.

## Tooling

- `devscripts/dependency_graph.py` — report-only fan-in and affected sets.
- `devscripts/cold_change_guard.py` — `HEADER_REVIEW`, `COLD_ABI`, and owner
  classification before a build.
- `devscripts/build-note.py` — include the affected-source count for header
  edits.
- Planned `header_budget_check.py` — report-only first, then warn/fail on
  changed headers over budget.

## Tranches

1. **NPC/FCS bubble (current):** `src/npc/**`, `src/entities/player.h`,
   `src/entities/actor-body.h`, `src/physics/movement/actor-final-pose.h`,
   `src/physics/config.h`, `src/config.h` NPC debug flags.
2. **Physics/movement/weapon/map/avatar types.**
3. **Network packet aggregates.**
4. **Cold headers** (`structured-log.h`, `game-host-abi.h`) only with a measured
   reason and EXE/ABI review.

Broad tracking issue: `issue-196c3045b4cb`.

## Acceptance

- `src/npc/npc.h` affected sources: 143 → target <50.
- `src/entities/player.h`: 243 → target <80.
- A single NPC debug flag or player-dimension change: <20 affected sources.
- One narrow header edit: target <60 s build.
- Before/after dependency-graph and real build-time evidence recorded.
- No behavior change in a header-only build.

## Decision log addendum — 2026-12-27 (issue-25f5d7eea1d8)

Executed the durable master plan at
`docs/architecture/headers/header-fanout-master-plan.md` against generation
1664 baseline (attempt `737298`) and validated generation 1672 (attempt
`935647`). Safe include cleanup removed unused `physics/config.h` ->
`chunk-size.h`, `npc.h` -> `debug-visuals.h`/`input-frame.h`,
`multiplayer-context.h` -> `local-gameplay-readiness.h`, and `server.h` ->
`game-transport.h`/`simulation-constants.h` transmission; measured reductions:
`chunk-size.h` 117 -> 1, `debug-visuals.h` 134 -> 70, `input-frame.h` 147 -> 86,
`local-gameplay-readiness.h` 89 -> 2, `game-transport.h` 139 -> 98,
`simulation-constants.h` 80 -> 22. Weapon interface isolation split
`pellet-limits.h`, physical-contact types, and quick-hit/spyknife state headers;
measured `weapon-definition.h` 161 -> 119, `actor-body.h` 92 -> 83,
`pellet-pattern.h` 86 -> 5, `weapon-execution.h` 83 -> 19, and
quick-hit/spyknife full headers 90 -> 2 with new state headers at 90. Attempted
avatar/movement observation splits were measured (`avatar-movement-cap.h` 117,
`movement-player-observation.h` 92), rejected as replacement wide headers, and
reverted; `MultiplayerContext` transport special-member isolation was deferred
for resident hot-reload review. Safe JSON forward declarations removed full
`nlohmann/json.hpp` from eight headers without changing fan-out counts;
`structured-log.h` remains untouched as resident ABI. All remaining high-fanout
headers are classified in the master plan with stopping conditions; no new
header exceeds 100 TUs and packet registry remains `ok packets=89`. Evidence:
`docs/evidence/header-fanout/20261227-master-plan-results.md` and
`docs/evidence/header-fanout/20261227_221727-runtime-proof.md`.

## Decision log addendum — 2026-12-28 (issue-25f5d7eea1d8)

Executed Batches 6-8 on the shared checkout. Batch 6 removed verified unused
direct includes, measured at generation 1680 (`npc.h` 95 -> 77, `player.h`
222 -> 217, `physics/config.h` 117 -> 59); macro/inferred readers
(`playerPtr`, `THE_NPC_SYSTEM`, `REPLAY_ACTOR_MODELS`, `ListenServerState`
destructor) received direct owner includes instead of relying on transitive
headers. Batch 7 split `physics/config.h` into `entities/player-dimensions.h`
(38 TUs), `physics/physics-config.h` (10), `physics/movement/movement-legacy-tuning.h`
(8), `physics/collision-tuning.h` (16), and `npc/npc-spawn-config.h` (4),
deleted 20 unused constants, and measured `physics/config.h` at 0 active TUs
(generation 1682). Batch 8 split `server.h` ownership into
`network/server-player.h` (65), `network/server-npc.h` (60),
`network/server-headless-world.h` (65), `network/server-listen-state.h` (21),
and `network/server-transport-types.h` (78); `server.h` remains at 73 as the
server function-API header and is recorded as a floor (generation 1687).
All new headers are below 100 TUs; no field, packet, wire, or layout changed.
Runtime proof `20261228_042918` on generation 1687 passed join/snapshot/move
and model-loaded pose checks. Batch 9 (`structured-log.h` cold JSON boundary)
remains deferred pending cold-ABI authorization. Evidence:
`docs/evidence/header-fanout/20261228-batches6-8-results.md`.
