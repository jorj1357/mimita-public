# Live editable Parts, exact picking, stable unanchoring and hanging physics proof (2027-01-01)

Issue: `issue-5810e023e925`. Rule: `R-MAP-EDITOR-LIVE-PART-01` in
`docs/specs/entity-editor/entity-editor.md`. Contexts: `ctx-3a2bab94e75a`,
`ctx-153a07aa65df`, `ctx-c1add7e4095c`.

## Build identities

- Single-client live Part/picking proof: generation **1784**, DLL
  `build/game/generation-1784/game-g1784.dll`, SHA-256
  `94777EEBBE2FFC69A3E0A71E9F7EEB8CBD03397FB159ED72F179C34301EBF164`,
  attempt `game-dll-20270101T012909419917Z-dbd295`.
- Intermediate replication proof: generation **1786**, SHA-256
  `BB957B9E8AA9F8AA6E9B2D95A0F075E22ED74AD54BA11B54DFA41857C997B775`
  (cone/cylinder descriptor mirrors verified; box/sphere authored identity was
  still missing, fixed next).
- Final two-client proof: generation **1787**, DLL
  `build/game/generation-1787/game-g1787.dll`, SHA-256
  `8F16E32379EFBAD2F34805A70AB84E8E8CB2CED4173816E9DB0721E98C425D2B`,
  attempt `game-dll-20270101T021856174641Z-665511`, request
  `build-request-e0e6c983f26d`.
- EXE artifact unchanged (`2026-12-31T07-40-12.041170Z`,
  `D0284707DD94B823377769DCF112C5EB173DE01B7491EBBFB2BC5F740DD4556C`).

## Confirmed defects and fixes

1. **Exact-shape picking:** `MapEditor::pickAtRay` used `rayOBB` for every
   authored block, so cone/cylinder/wedge/boolean picked as boxes. Fixed by AABB
   broad phase plus ray tests against the shared render/collision shape
   triangles (`buildAuthoredBlockWorldTriangles` / `mapBooleanTriangles`).
2. **Unanchoring created a second generated crate body during editing:**
   authored dynamic sync was not gated to active simulation, converted every
   non-sphere shape to `PhysicalEntityShape::Box`, and spawned `generated:crate-box`
   bodies that rendered separately. Fixed by gating authored runtime sync to
   Play/active simulation, mapping non-box shapes to `TriangleMesh` with the
   shared local triangles, rendering those triangles in `drawPhysicalEntities`,
   and recording `map-editor.authored.body.spawned/updated/removed` with stable
   `authored-block:<id>` persistence and runtime body ids.
3. **Re-anchoring:** removal now writes the current valid simulated pose back to
   the authored record when re-anchored and keeps the authored id; re-unanchoring
   creates a new runtime body mapped to the same authored id.
4. **Listen-host duplicate mirrors:** authenticated local authored bodies and
   incoming replicated spawns with the same authored persistence id are merged
   rather than creating a second serverDriven visual/collision body. Box/sphere
   identity now also travels in the replication descriptor.
5. **Late-joining remote mirrors:** authored spawns now carry compact shape
   parameters in `modelPath`, so a remote client builds the exact mesh and
   authored identity even when its map-config snapshot applies later.
6. **Inspector property events:** rotation/scale property commits route through
   `setSelectedRotation`/`setSelectedScale` and emit
   `map-editor.entity.transform.applied`; non-finite position edits emit
   `map-editor.transform.rejected` and do not mutate state.

## Single-client real-game proof (run `20270101_014004`, generation 1784)

Operator report: `docs/evidence/live-parts/20270101-014004-operator.json`
(raw `logs/2027-01-01/20270101_014004/evidence/operator.json`), status
**complete**, all steps evidenced. Numeric extraction:
`docs/evidence/live-parts/20270101-014004-measure.json`.

- Fresh isolated project `operator_live_parts_final_20270101a`. Real pointer and
  UI controls opened the context menu, Add Object, created a Block, and cycled
  shape Box→Wedge→Sphere→Cylinder→Cone (`map-editor.block.shape` events).
- Real inspector fields with pointer click, Ctrl+A, typed text and Enter:
  position `[28.918,-70.116,4.852] → [0,0,8]`, rotation z `30°`, scale
  `[2,2,2] → [1.5,2.5,4.0]`; each emitted `map-editor.entity.transform.applied`
  and the viewport updated. `mapeditor set_position nan 0 0` emitted
  `map-editor.transform.rejected` reason `non_finite_transform` and left
  revision/state unchanged.
- Real UI anchor toggle emitted `map-editor.surface.applied` anchored false.
- Save (`editor.project.saved`), Play Test via real UI
  (`map-editor.playtest.started`), and return/reopen
  (`map-editor.returned`, `world-project.opened`) all passed.
- Play Test runtime inspection on the UI-created cone:
  `map-editor.authored.body.spawned` authored id
  `block_ff255480b7b2afbbb9526cb8b4de4679`, runtime body `2`, network id `2`,
  shape `cone`, physics shape `0` (`TriangleMesh`), spawned at `[0,0,8]`.
  `simulation.inspect` at tick 2972 showed the same body at
  `[0.804,-1.023,2.732]` with velocity `[0.002,-0.012,0.002]`, settled on the
  world; no duplicate authored entity appeared.
- Re-anchor probe Part `anchor_probe` during Play Test: removed runtime body `3`
  with `wrote_back_pose=true`, frozen authored position
  `[7.965,-0.027,1.500]`; inspect tick 12557 had only the cone authored body.
  Re-unanchor spawned runtime body `5` under the same authored id
  `anchor_probe` at the frozen position; inspect tick 17015 showed exactly one
  `anchor_probe` body with velocity `[-1.157,0.657,-0.694]`. No authored mirrors
  were created on the listen host (`mirrors_authored=[]`).
- Screenshots under
  `logs/2027-01-01/20270101_014004/client-01/screenshots/` include
  `cone_transformed.png`, `cone_unanchored.png`, `playtest_started.png`,
  `playtest_mid.png`, `probe_reanchored.png`, `returned_editor.png`,
  `reopened_project.png`.

## Exact surface picking proof (run `20270101_014739`, generation 1784)

Operator report: `docs/evidence/live-parts/20270101-014739-pick-operator.json`;
numeric extraction: `docs/evidence/live-parts/20270101-014739-pick-measure.json`.

- Project `operator_live_parts_pick_20270101a`, authored cone `pick_cone`
  (`shape=cone`, size `[1,1,2]`) placed in open space and focused; actual
  selection was cleared first.
- Real pointer click at `(472,333)` inside the cone's projected bounding-box
  corner: `map-editor.handle.pick` object `""`, chosen_action `box_select`,
  selection_count `0` — **miss**.
- Real pointer click at `(515,380)` on the visible cone surface:
  `map-editor.pick` id `pick_cone`, distance `6.493 m`, selection_count `1`,
  chosen_action `select_object` — **hit**.
- Screenshot `logs/2027-01-01/20270101_014739/client-01/screenshots/
  move_along_view-pick_cone_centered.png`.

## Connected hanging assembly (run `20270101_014004`, generation 1784)

Project `operator_live_parts_assembly_final_20270101`; anchored support box at
`[0,0,24]`; dynamic `hang_cone` (cone), `hang_cylinder` (cylinder),
`hang_sphere` (sphere), `hang_box` (box) with attachment endpoints; constraints
`hang_rope` (rope length 8), `hang_rod` (rod rest 8), `hang_spring` (spring
stiffness 1500 damping 40 rest 6.1), `hang_point` (point). Saved, Play Test
started via real UI, sampled with `simulation.inspect` and
`editor.constraint.sample`.

- Four authored runtime bodies spawned with stable `authored-block:<id>`
  persistence and shapes `TriangleMesh` (cone/cylinder), `Sphere`, `Box`.
  Inspections at ticks 1249 and 3947 both showed exactly four authored bodies
  with no duplicates.
- Measured constraint samples (>0 ticks): `hang_rope` 280 samples, distance
  `8.014–8.019 m`, within 8 m + 0.25 m tolerance; `hang_rod` 280 samples,
  distance `8.014–8.020 m`, max error `0.0202 m` (≤ 0.05 m); `hang_point` 280
  samples, max anchor error `0.00486 m` after initial spawn transient; all
  finite. `hang_spring` 280 samples, distance `11.772–11.942 m`, finite; this
  heavy weighted spring settled stretched near 11.85 m (range 0.17 m), so the
  stricter spring settled tolerance is not claimed by this scene (already
  covered by `docs/evidence/authored-constraints/20261231_032715-final-constraint-proof.md`).
- Screenshots: `logs/2027-01-01/20270101_014004/client-01/screenshots/
  save_project-assembly_editor.png`, `start_playtest-assembly_playtest_start.png`,
  `observe_mid-assembly_playtest_mid.png`, `observe_late-assembly_playtest_late.png`.

## Targeted gap closure — dynamic editing and spring tolerance (run `20270101_023641`, generation 1787)

- **Dynamic transform/size edit while Play Test runs:** project
  `operator_live_parts_dynamic_20270101b`, authored cone `dyn_part` spawned as
  runtime body id `2` at `[40,0,10]`, size `[1,1,2]`. While Play Test was
  active, `editor {"op":"world.transform","id":"dyn_part","position":[45,0,15],
  "rotation":[0,0,45],"scale":[1.5,1,3]}` emitted
  `map-editor.authored.body.updated` with the same runtime body id `2` and new
  authored values. `simulation.inspect` before/after showed the same
  `persistence_id=authored-block:dyn_part`, shape `0` (`TriangleMesh`), mass
  changed from `320.0 kg` to `1080.0 kg` after resizing, and the new pose; no
  second body was created. Operator report:
  `docs/evidence/live-parts/20270101-023641-targeted-operator.json`.
- **Spring tolerance on a light hanging sphere:** project
  `operator_live_parts_spring_20270101a`, anchored support, sphere bob density
  10, spring `rest_length=6.1`, `stiffness=120`, `damping=6`. Play Test
  constraint samples: 216 samples, distance `7.674–10.888 m`, **73 direction
  reversals** (requirement ≥3), final-quarter settled range `0.0322 m`
  (requirement ≤0.05 m), all finite. Numeric report:
  `docs/evidence/live-parts/20270101-023641-targeted-measure.json`.

- **Shutdown race fixed and verified (generation 1788, run `20270101_033423`):**
  Play Test start/return on dynamic box `shutdown_part` produced one spawn at
  `03:35:22.814Z`; `editor.runtime.reset reason=network-shutdown` at
  `03:35:27.763Z` was followed directly by `listen-server-stop` reset at
  `03:35:27.778Z` with **no authored body spawn between resets** (previous
  generation 1787 spawned runtime body 1 in that 2 ms window). Evidence:
  `docs/evidence/live-parts/20270101-033423-shutdown-measure.json`.
- **Late-join deferred authored mirror verified (generation 1788, run
  `20270101_033423`):** authored Boolean block
  `boolean_d303a1a19812d21c7d9760db4c4b21ca` was created with
  `mapeditor boolean subtract`, unanchored, saved, and Play Test started.
  Client-02 joined late; its journal emitted
  `physical_entity.authored_spawn_deferred` at `03:37:57.729Z`, then after the
  authoritative map config applied,
  `physical_entity.mirror_spawned` at `03:37:57.913Z` with
  `authored_id=boolean_d303...`, `local_triangles=28`, and
  `persistence_id=authored-block:boolean_d303...`, followed by
  `physical_entity.authored_spawn_retried queued_again=false mirror_present=true`.
  Evidence: `docs/evidence/live-parts/20270101-033423-latejoin-boolean-measure.json`.

## Two-client proof (run `20270101_022303`, generation 1787)

Prepared project `operator_live_parts_assembly_final_20270101` opened on
client-01, Play Test started via real UI button, client-02 `Parts Client B`
joined the listen server at `127.0.0.1:1357`. Operator report:
`docs/evidence/live-parts/20270101-022303-operator.json`; raw comparison:
`docs/evidence/live-parts/20270101-022303-two-client-raw.json`.

Host client-01 `simulation.inspect` tick 19377 had exactly four authored bodies
(`hang_cone`, `hang_cylinder`, `hang_sphere`, `hang_box`) all `server_driven=false`,
no duplicate authored mirrors. Client-02 `simulation.inspect` tick 4005 had four
authored mirrors all `server_driven=true` with the same
`persistence_id=authored-block:<id>` and shapes `0` (cone/cylinder TriangleMesh),
`2` (sphere), `0` (box TriangleMesh), and mirror triangles 64 / 60 / 0 / 12
respectively. Position differences host-vs-remote:
`hang_cone 0.00056 m`, `hang_cylinder 0.00056 m`, `hang_sphere 0.02836 m`
(sphere moving, sampled at different ticks), `hang_box 0.00000 m`.
Replicated attribution: `physical_entity.mirror_spawned` events on client-02
carry `authored_id` and `persistence_id` for all four shapes; no authored
mirror was created on client-01.

- Synchronized screenshots: `logs/2027-01-01/20270101_022303/client-01/
  screenshots/both_clients_view-two_client_parts_view.png` and
  `client-02/screenshots/both_clients_view-two_client_parts_view.png`.
- Clips: `docs/evidence/live-parts/20270101-022303-two-client-host.mp4`
  (6 frames) and `...-two-client-remote.mp4` (6 frames), manifests alongside.

## Remaining limitations / human review

- Human visual review of the screenshots and clips is still open; numeric and
  journal evidence is complete for the claims above.
- The spring in this particular hanging scene is loaded beyond its rest length;
  full spring oscillation/settling tolerance remains covered by the existing
  authored-constraints proof, not re-claimed here.
- Boolean/profile dynamic mirrors still require the authored map config for
  local triangle reconstruction; primitive descriptor replication covers
  box/sphere/cone/cylinder/wedge. This was not separately proven two-client.
- A 3 ms shutdown race in `returnFromPlayTest` can emit a spawn event followed
  immediately by `editor.runtime.reset` from the server thread; it was cleared
  and produced no persistent duplicate body in the proof runs.
- `issue-0ab11baa2e13` shared operations coverage for every Add Object kind and
  Luau-facing transform wrappers remains broader than this slice.
