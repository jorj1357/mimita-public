# Live editable Parts, exact-shape picking, stable unanchoring and connected hanging physics

## Task

Make authored Map Editor Parts editable live, select exact shapes, preserve one
authored identity through unanchor/Play Test/re-anchor/multiplayer, and prove the
result through real game controls, journals, screenshots, clips and two clients.
Issue `issue-5810e023e925`; rule `R-MAP-EDITOR-LIVE-PART-01`; contexts
`ctx-3a2bab94e75a`, `ctx-153a07aa65df`, `ctx-c1add7e4095c`.

## Changes

- `src/map/map-authored-geometry.h`, `src/map/map-authored-geometry.cpp`:
  `buildAuthoredBlockWorldTriangles` exposes the existing box/curved/profile/boolean
  render-collision triangles in world space for picking.
- `src/mapeditor/map-editor.cpp`: authored block picking uses AABB broad phase
  plus exact triangle raycast (`rayTriangle`); property rotation/scale commits
  route through `setSelectedRotation`/`setSelectedScale`; non-finite position
  edits emit `map-editor.transform.rejected` and do not mutate state.
- `src/editor/creative-authoring.cpp`: authored dynamic body sync is gated to
  active simulation so editing shows only the authored preview; non-box shapes
  use `PhysicalEntityShape::TriangleMesh` with shared local triangles; stable
  `authored-block:<id>` persistence and runtime body mapping; spawn/update/remove
  events; re-anchor writes back the current valid pose; `simulation.inspect`
  exposes network id, server-driven flag and shape.
- `src/physics/physical-entity.h`, `src/physics/physical-entity.cpp`:
  `PartSpawnSpec::localTriangles` support and direct triangle-mesh rendering for
  `TriangleMesh` physical entities.
- `src/network/multiplayer-physical-entities.cpp`,
  `src/network/physical-entity-replication.cpp`: authored descriptor travels in
  `modelPath`; remote mirrors rebuild exact shape and authored persistence id
  before map-config snapshot applies; listen host skips duplicate authored
  mirrors; box/sphere authored identity is replicated too.
- `src/network/multiplayer-physical-entities.cpp`: authored descriptor parsing
  for cone/cylinder/wedge/sphere and box/sphere identity preservation.
- `docs/specs/entity-editor/entity-editor.md`: added
  `R-MAP-EDITOR-LIVE-PART-01` and decision log.
- Proof artifacts: `docs/evidence/live-parts/20270101-live-parts-physics-proof.md`
  plus measure JSON, operator reports, screenshots and clips under
  `docs/evidence/live-parts/`.
- Operator plans under `devscripts/operator-plans/live_parts_*.json`.

## Evidence

- Build generation 1784 (single-client + picking), 1786 (intermediate descriptor),
  1787 (final two-client with duplicate/identity fix); SHA-256 identities and
  requests recorded in `docs/evidence/live-parts/20270101-live-parts-physics-proof.md`.
  All published successfully; no compile errors. Postmortems: generation 1784
  compile dominated by `map-editor.cpp` 119.2s, `creative-authoring.cpp` 77.4s,
  `physical-entity.cpp` 76.0s, queue wait up to 534s under concurrent builds;
  generation 1787 compile 516.6s against 45s expectation under host contention.
- Single-client run `20270101_014004` (gen 1784): 51/51 operator steps
  evidenced; real UI Add Object created cone; inspector edits applied position
  `[0,0,8]`, rotation z `30`, scale `[1.5,2.5,4]`; non-finite position rejected;
  unanchor via real button; Play Test spawned authored cone as `TriangleMesh`
  at `[0,0,8]` and inspection showed it settled at `[0.804,-1.023,2.732]`; probe
  re-anchor removed body with `wrote_back_pose=true`, re-unanchor respawned under
  same authored id; no duplicate bodies.
- Exact picking run `20270101_014739` (gen 1784): real click `(472,333)` inside
  projected bounding-box corner missed (`chosen_action=box_select`,
  selection_count 0); real click `(515,380)` on cone surface hit `pick_cone`
  at distance `6.493 m`.
- Hanging assembly run `20270101_014004`: cone/cylinder/sphere/box hanging from
  anchored support with rope/rod/spring/point; 280 samples per constraint, all
  finite; rope distance 8.014–8.019 m within tolerance, rod max error 0.0202 m,
  point settled anchor error 0.00486 m. Spring settled stretched at 11.77–11.94 m
  in this heavy-load scene; spring tolerance not re-claimed here.
- Two-client run `20270101_022303` (gen 1787): host had exactly four authored
  bodies and no authored mirrors; client-02 had four authored mirrors with
  `persistence_id=authored-block:<id>`, triangle counts 64/60/0/12 and position
  differences 0.00056/0.00056/0.02836/0.00000 m. Clips
  `docs/evidence/live-parts/20270101-022303-two-client-host.mp4` and
  `...-remote.mp4`.
- Human visual review remains open; screenshot/clip paths are listed in the
  evidence document.

## Decision record

- **Problem and evidence.** Authored block picking used ray-OBB for every shape
  (confirmed in `MapEditor::pickAtRay`), so a cone/box-shaped hit volume
  selected empty corners. Unanchored authored blocks had a second physical entity
  spawned even while editing, converted non-sphere shapes to `Box` /
  `generated:crate-box`, were rendered by the generated box path, and on listen
  hosts could coexist with a replicated mirror. Re-anchoring removed the body
  without writing back its pose; remote clients could reject authored cone/
  cylinder spawns before their map config snapshot arrived.
- **Rejected alternatives.** Adding a second picking/geometry generator was
  rejected because `shape_geometry::buildShapeTriangles` and
  `mapBooleanTriangles` already own render+collision geometry. A second authored
  registry or transform store was rejected because `MapConfigRegistry` and
  `PhysicalEntitySystem` already own them. Sending triangle arrays over the
  network was rejected as heavy and unnecessary; a compact descriptor in the
  existing `modelPath` field plus existing identity mapping avoids a protocol
  change while keeping remote mesh reconstruction exact for primitives.
- **Chosen option.** Reuse the shared authored geometry owner for picking,
  centralize authorized simulation gating and body mapping in `syncRuntime`,
  render `TriangleMesh` physical bodies directly, preserve `authored-block:<id>`
  across runtime body creation/removal in both host and mirror paths, and gate
  duplicate mirrors on the stable persistence id. Route inspector commits
  through the shared selection setters and reject non-finite input.
- **Falsifiable check.** Real-pointer cone corner click must miss and surface
  click must hit; editing fields must emit `map-editor.entity.transform.applied`
  and update the viewport; non-finite input must emit
  `map-editor.transform.rejected` with unchanged revision; Play Test must create
  one `authored-block:<id>` body, settle under gravity, re-anchor with
  `wrote_back_pose=true` and re-unanchor without a second body; two clients must
  report four authored mirrors with matching positions; a three-shot frame clip
  and screenshots must exist. These checks passed in the runs above, with human
  visual acceptance explicitly left open.
