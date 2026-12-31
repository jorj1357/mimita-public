# Game authoring — primitive-part actor MVP, Luau animation and two-client proof

## Task

Complete the primitive-part actor milestone through the existing authoring,
actor/avatar, render, collision, movement, Luau animation and network owners:
editable primitive Parts in the editor, one complete playable actor assembled
from them, Luau animation with continuity evidence, reuse as a Play Test NPC,
visibility to two clients, collision against the rendered actor, negative cases,
recorded failures, and an updated spec/handoff/evidence record.

## Changes

- `docs/specs/entity-editor/entity-editor.md`: primitive-part actor metadata
  (`MapAttachment.value` JSON), centred humanoid defaults, editor commands and
  validation, Play Test runtime conversion, six-slot mode-5 replication, good/bad
  events, explicit `collision=false` gap, proof state and decision log.
- `docs/specs/animations/animations.md`: primitive rig `rig_info`/`claim`/
  `set_pose` contract, >6-part rejection, mode-5 slot layout, clamped
  one-interval client interpolation, 30 Hz continuity samples and mode-5
  presentation decision.
- `src/entities/actor-part-transforms.h`, `src/entities/actor-part-transforms.cpp`: primitive metadata detection, synthetic primitive rig builder (box mesh + box collider + `PhysicalBodyPart` per authored part), rest-pose early return.
- `src/entities/luau-animation-authoring.h`, `src/entities/player-animation.cpp`: primitive rig info/claim/pose validation and application, server fixed-tick pose write, mode-5 replication of local translation/rotation/scale, client interpolated pose application, bounded 30 Hz `anim.primitive.pose.applied` samples.
- `src/entities/player-render.cpp`: primitive parts render with solid authored colour (`uUseColor=1`) instead of the avatar/default texture.
- `src/engine/engine-tick-render.cpp`: client runtime builds/renders the primitive actor rig from snapshot-authored parts.
- `src/mapeditor/map-editor.h`, `src/mapeditor/map-editor.cpp`, `src/mapeditor/map-editor-commands.cpp`: `actor_primitive_spawn`, default six-part humanoid, field validation/edits, preview rig build/render/pick, focus framing, `actor_add ActorPart` primitive support.
- `src/network/server-npcs.cpp`: Play Test authored primitive actor spawn, runtime-owned NPC guard, zero spawn impulse for authored primitive actors, per-tick Luau pose sync and part sampling for snapshots/hit validation.
- `src/network/multiplayer-tick.cpp`: client primitive snapshot detection/bind without avatar GLB load, mode-5 pose handling.
- `src/network/multiplayer-interpolation.cpp`: mode-5 primitive Luau pose interpolation one clamped packet interval (60–120 ms) behind the newest packet; other ragdoll modes keep the existing shared sample path.
- `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`, `docs/evidence/primitive-actor/20261231_190212-metrics.json`, `docs/evidence/primitive-actor/20261231_190212-two-client-result.json`: durable evidence for builds, Play Test and two-client runs.
- `docs/handoffs/2026-12-30-game-authoring-implementation-plan.md`, `docs/handoffs/2026-12-31-ai-game-operation-plan.md`: primitive actor MVP status and remaining actor gaps.
- `devscripts/scenarios/map_editor_actor_primitive_v1.json`, `config/maps/authored_primitive_actor_mp_proof.json`, `assets/maps/authored_primitive_actor_mp_proof.glb`, `devscripts/dev-profiles/primitive-actor-proof.json`: Play Test and two-client proof fixtures.
- New issue `issue-c3e55bcb26e8`: shared `RagdollReplicationState::sample` returns `target` when the delayed sample time precedes `prevMs`; mode-5 path fixed locally without touching the 161-source header fanout.

## Changed paths

| Path | Role |
| --- | --- |
| `src/entities/actor-part-transforms.h` | primitive metadata/rig declarations |
| `src/entities/actor-part-transforms.cpp` | primitive rig mesh/collider/transform builder |
| `src/entities/luau-animation-authoring.h` | primitive claim/pose declarations |
| `src/entities/player-animation.cpp` | primitive Luau rig/pose/apply/30 Hz samples |
| `src/entities/player-render.cpp` | solid authored primitive part colour |
| `src/engine/engine-tick-render.cpp` | client primitive runtime rig build/render |
| `src/mapeditor/map-editor.h` | editor primitive state/commands |
| `src/mapeditor/map-editor.cpp` | primitive spawn/field/preview/pick/focus |
| `src/mapeditor/map-editor-commands.cpp` | primitive editor command wiring |
| `src/network/server-npcs.cpp` | Play Test primitive NPC spawn, guard, pose sync |
| `src/network/multiplayer-tick.cpp` | client primitive snapshot bind/pose path |
| `src/network/multiplayer-interpolation.cpp` | mode-5 clamped interval interpolation |
| `config/maps/authored_primitive_actor_mp_proof.json` | two-client fixture map |
| `devscripts/scenarios/map_editor_actor_primitive_v1.json` | Play Test scenario/script |
| `devscripts/dev-profiles/primitive-actor-proof.json` | two-client profile |

## Evidence

- Builds are separate from runtime proof. Final pinned generation **1760**
  (`build/game/generation-1760/game-g1760.dll`, SHA-256
  `16e07918b87f108a6974c96b518eac5a6dbe5e158931d8bfc5d67ebf6e7a8dc8`,
  attempt `game-dll-20261231T185740222300Z-839950`, request
  `build-request-dfde849d9741`) compiled `src/network/multiplayer-interpolation.cpp`
  cleanly in 29.5 s with 2 compiled / 803 skipped objects; postmortem recorded
  on `issue-e449b56a4e8b`. EXE artifact remains
  `2026-12-31T07-40-12.041170Z` (SHA-256 `D0284707...4556C`), unchanged because
  no `ServerPlayer` layout field changed. Build history 1753–1760 and
  postmortem causes/suggestions are recorded in the evidence document and issue.
- Single-client Play Test run **`20261231_190242`** (project
  `game_authoring_primitive_actor_u`, generation 1760):
  `map_editor_actor_primitive_v1` **PASS 27/27**, no crash. Editor primitive
  spawn 6 parts; valid edits `size_x`/`color_r`/`size_z`; rejects `size_y`
  `invalid_size`, `color_g` `invalid_color`, `shape` `unsupported_shape`;
  undo/redo; preview built/rendered 6 primitive parts; torso pick probe
  matched `prim_actor_torso` at 2.100763 m; save map hash
  `b7032b1cc7345ea0127a639e9bc72b054cc042b29dd84105c3f8edad665910de` and
  reopen revision 15. Play Test spawn primitive=true part_count=6; server rig
  6 parts; `rig_info` nodes `head,leftArm,leftLeg,rightArm,rightLeg,torso`
  hash `0183bd70f8d31821`; claim neg/pos and pose negative rejected; raycast hit
  `torso` (1.47968 m) and `head` (1.68119 m, head flag 1), miss 0; walk
  collision deflected player with `min_planar_dist=1.4020 m`,
  `max_lateral=5.2161 m`, `blocked=1`. Screenshots `1622-primitive_actor_playtest.png`,
  `2266-primitive_actor_collision.png`, `2372-primitive_actor_editor_ready.png`,
  `3429-primitive_actor_reopen_ready.png` show the recoloured actor in editor
  preview and live Play Test.
- Two-client run **`20261231_190212`** (generation 1760): `errors=[]`. Both
  clients bind the primitive actor (`part_count=6`), build the 6-name rig and
  emit no avatar GLB bind for it; server raycast hit torso/head at 1.66 m each
  and missed empty space; claim/pose rejected counts 1/1; reliable session
  mismatches 0. Steady-state 30 Hz applied-pose continuity (excluding samples
  bracketing measured client main-thread stalls >150 ms plus 350 ms catch-up):
  client-01 2694 clean pairs, max step 14.54 deg, max rate 365.25 deg/s;
  client-02 1410 clean pairs, max step 13.79 deg, max rate 372.58 deg/s
  (script analytic peak ~336 deg/s). Raw spikes occurred only across measured
  stalls (client-02 4.38 s main-thread stall, snapshot interarrival 4628 ms,
  snapshots_missed 248) and are reported separately. Scripted hold ticks
  1000–1120: both clients converge to `source_tick=499` with 0.0 deg max
  quaternion difference and 0.0 m translation difference. Screenshots:
  client-01 `1243-primitive_actor_client01.png`,
  `1521-primitive_actor_walk_collision.png`,
  `1726-primitive_actor_client01_late.png`,
  `2004-primitive_actor_hold.png`; client-02 `830-primitive_actor_client02.png`,
  `845-primitive_actor_client02_late.png`, `1107-primitive_actor_hold.png`.
- Failures recorded and resolved: duplicate LocalAppData project IDs
  (`180001`/`181014`), script `;` payload truncation (`181431`), spawn-impulse
  drift (`181615`, fixed gen 1756), dark default-texture primitive rendering
  (`182250`/`182744`, fixed gen 1757), camera-relative walk miss
  (`183013`/`183128`), two-client fixture RPG lifecycle/arena-ball actor
  damage (`183752`, fixture moved to sandbox and ball moved), 15 Hz sample
  aliasing and fixed-delay `target` jump (`184038`/`184259`/`185532`/`190022`,
  fixed by mode-5 clamped one-interval interpolation gen 1758/gen 1760 and
  30 Hz samples gen 1759; shared fallback filed as `issue-c3e55bcb26e8`).
- Human visual acceptance remains separate and is not claimed.

### Decision record

- Problem and observed evidence: authored actors had only GLB-node part
  bindings and virtual-canonical-6 Luau rotation; no editable primitive Part
  actor existed. During implementation, Play Test exposed spawn-impulse drift
  (+12.16 m), default-texture dark rendering, a mode fallback profile
  overwriting idle behavior, and 780–977 deg/s client pose steps from 15 Hz
  sample aliasing and a two-sample buffer returning `target` when the delayed
  sample preceded `prevMs`.
- Options considered: (a) bind primitive Parts to GLB node indices — rejected because GLB-node binding has no GLB for authored boxes and scale/skinning gaps would remain;
  (b) add a separate actor render/collision/movement/pose system — rejected
  because it duplicates shared Player geometry, hit validation, containment,
  replication and Luau animation owners; (c) client-only primitive rendering —
  rejected because two clients and server hitboxes must agree; (d) change the
  shared `RagdollReplicationState::sample` header globally — rejected because
  it fans out to 161 sources and changes other ragdoll modes without review, so
  the mode-5 path was fixed locally and the shared fallback filed as
  `issue-c3e55bcb26e8`; (e) leave 15 Hz pose samples — rejected because they alias the 15 Hz packet arrival and cannot prove continuity.
- Chosen option: a synthetic primitive rig on the existing `Player`
  geometry/skeleton/`PhysicalBodyPart` owner, metadata in existing
  `MapAttachment.value`, six editable box Parts, solid authored colour
  rendering, runtime-owned Play Test NPCs with zero spawn impulse, arbitrary
  named-part Luau `rig_info`/`claim`/`set_pose` over the existing mode-5 six-slot
  wire, mode-5 interpolation one clamped packet interval (60–120 ms) behind the
  newest packet, and bounded 30 Hz client applied samples. Why this option:
  it reuses every existing map/config, render, collision, movement, NPC and
  Luau owner and keeps server/client hitboxes and pose agreement on one
  authored definition without a second store or mode framework.
- Falsifiable check: on pinned generation 1760, Play Test
  `map_editor_actor_primitive_v1` passes 27/27 in run `20261231_190242` with
  raycast torso/head hits and walk deflection; two-client run `20261231_190212`
  reports `errors=[]`, both clients bind/rig the primitive actor without avatar
  fallback, steady-state angular rate stays within the script envelope
  (365/373 deg/s vs ~336 deg/s peak), held pose matches exactly at
  `source_tick=499`, and negative field/claim/pose cases reject atomically.
  These checks passed; human visual acceptance is still unclaimed.

## Remaining work

- Primitive `collision=false` runtime consumption remains an explicit spec gap
  (`docs/specs/entity-editor/entity-editor.md`); MVP parts collide.
- Primitive rigs with more than six parts reject claim until a wider wire slot
  exists; GLB-bound actor-part runtime scale/collision/skinning/visibility,
  root rotation/scale, actor authoring through `editor.request`, actor-child
  `script.parent`, and group/Model ownership remain follow-ups on
  `issue-e449b56a4e8b` / `issue-95ed539d592d`.
- Shared `RagdollReplicationState::sample` fixed-delay return-`target` behavior
  for non-Luau ragdoll modes is tracked in `issue-c3e55bcb26e8`; fixing it needs
  the 161-source fanout review and wider ragdoll scenarios.
- Client-02 visible-window runs on this host showed occasional 0.2–4.4 s
  main-thread stalls; steady-state continuity excludes stalls while raw stats
  and stall evidence are preserved. Human visual acceptance of the screenshots
  remains with a human reviewer.
