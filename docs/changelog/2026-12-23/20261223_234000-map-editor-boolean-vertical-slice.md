# Map editor Boolean vertical slice

- Session ID: session-b0298cc95c83
- Owner: boolean-map-editor
- Issue: issue-20f3784f85bc
- Status: source implemented, build and live runtime proof passed on game generation 1548; human visual review pending

# Decision record

### Change: Map editor Boolean source tree plus validated baked geometry

- Problem and observed evidence: issue-20f3784f85bc requests editable Boolean subtraction/union in the map editor with preview, apply, a physically open through-hole, save/reload, undo/redo, material retention and repeated Boolean operations. Existing `src/map/map-static-union.cpp` only unions convex closed collision solids for hidden-face cleanup; no authored Boolean source owner, preview/apply workflow, or collision-preserving subtraction existed.
- Options considered:
  1. Re-run Manifold on a previously baked Boolean output for every cut. Rejected because Manifold output has property seams and re-importing it would accumulate topology/error drift and lose the editable source definition.
  2. Store only a triangle mesh custom part. Rejected because exact sphere/box primitive parameters and future Edit Boolean/analytic collision need permanent source data.
  3. Store a versioned flat CSG source tree plus a validated baked closed mesh, hash source and cache, validate every Boolean part at map load before swapping active state, and mark Boolean collision solid ids as full-fidelity. Chosen.
  4. Keep AABB-center dot orientation for collision solid containment. Rejected because a concave Boolean (wall minus centered sphere) made cavity faces flip the sign and classified the whole part as a non-solid; signed volume is translation-invariant and preserves the solid interior flag for concave shells.
- Why this option: reuses the existing Manifold wrapper and map/editor block pipeline while preserving primitive definitions and guaranteeing the visible baked hole is also in collision. Bounds (64 nodes, depth 16, 60k result triangles) and source/mesh hash checks reject stale or unbounded geometry before replacing data.
- Falsifiable check: on a pinned dev-loop run, preview `wall - sphere_cut` leaves collision and revision unchanged; Apply removes both source blocks and creates a selectable part; player traverses the through-hole while adjacent wall blocks movement; save/reload and undo/redo preserve the same geometry/collision; applying another Boolean to the resulting part preserves the full source tree; union and invalid/corrupt-map rejection behave safely.
- Rollback: revert the Boolean geometry module, map-config serialization/load validation, editor commands, collision preservation and signed-volume classification changes; maps without Boolean parts keep prior behavior. Saved Boolean maps require restoring the existing timestamped map backup on pre-format-check builds.
- Spec: `docs/specs/entity-editor/entity-editor.md`, `R-MAP-EDITOR-BOOLEAN-01`..`03`, decision log updated 2026-12-23/24.

# Source implementation

- Added `src/map/map-boolean-geometry.{h,cpp}` for source expression parsing, deterministic evaluation through the existing `MimitaImpact` Manifold wrapper, validation/hash checks, baked mesh extraction, world-space collision triangle generation, and load-time baked validation.
- Extended `src/impact/boolean-mesh.{h,cpp}` with watertight sphere/box builders, per-material MeshGL runs, generic union/subtract, and output material attribution.
- Extended `AuthoredBlock` with `booleanData`; map JSON stores Boolean blocks under `boolean_parts` with geometry format version 2 / `boolean_parts_v1`; `map-config` rejects unsupported versions/features and corrupt/stale Boolean baked data before replacing the active map, and advances the tracked mtime so a rejected file is not retried every frame.
- Extended render/headless geometry in `src/map/map-authored-geometry.{h,cpp}` and collision preservation in `src/map/map-loader-collision.cpp`, `src/map/map-static-union.cpp`, `src/physics/physics-types.h`; concave Boolean containment is classified by signed volume. Block rebuild signature includes Boolean data (`src/map/authored-block-rebuild.cpp`).
- Added `mapeditor boolean <subtract|union> <baseId> <operandId>`, `mapeditor boolean_apply`, `mapeditor boolean_cancel`; preview updates render only, Apply revalidates and creates one selectable block with one undo entry, Cancel restores render.
- Added test fixtures `config/maps/boolean_probe.json` / `boolean_union_probe.json` with matching `assets/maps/*.glb` and profiles `devscripts/dev-profiles/boolean-probe.json` / `boolean-union-probe.json`.
- Updated `docs/specs/entity-editor/entity-editor.md` with the Boolean rules, actual event names/fields, load-time rejection and signed-volume containment decisions.

# Changed paths

| Path | Change | Notes | Evidence | Rollback |
|---|---|---|---|---|
| `src/map/map-boolean-geometry.h` | added | source tree, baked validation/hash, triangles | editor/runtime runs | remove file |
| `src/map/map-boolean-geometry.cpp` | added | deterministic evaluation, hash quantization fix | gen 1545+ | remove file |
| `src/impact/boolean-mesh.h` | modified | mesh builders/generic boolean | gen 1545+ | git checkout |
| `src/impact/boolean-mesh.cpp` | modified | material runs/union/subtract | gen 1545+ | git checkout |
| `src/gamemode/map-config.h` | modified | `booleanData` serialization | gen 1544+ | git checkout |
| `src/gamemode/map-config.cpp` | modified | format gate, load validation, mtime rejection guard | gen 1547/1548 | git checkout |
| `src/map/map-authored-geometry.h` | modified | preview options/Boolean geometry API | gen 1544+ | git checkout |
| `src/map/map-authored-geometry.cpp` | modified | render/headless Boolean batches | gen 1544+ | git checkout |
| `src/map/map-loader-collision.cpp` | modified | full-fidelity Boolean solids, signed-volume interior | gen 1546 | git checkout |
| `src/map/map-static-union.cpp` | modified | skip Boolean exact solids | gen 1544+ | git checkout |
| `src/mapeditor/map-editor.h` | modified | preview/apply/cancel state | gen 1544+ | git checkout |
| `src/mapeditor/map-editor.cpp` | modified | Boolean commands/undo integration | gen 1544+ | git checkout |
| `src/mapeditor/map-editor-commands.cpp` | modified | `boolean*` terminal commands | gen 1544+ | git checkout |
| `src/physics/physics-types.h` | modified | reserved Boolean solid id helpers | gen 1544+ | git checkout |
| `src/map/authored-block-rebuild.cpp` | modified | Boolean data in rebuild signature | gen 1544+ | git checkout |
| `config/maps/boolean_probe.json` | added | two-cut subtraction/traversal fixture | runs 235615, 000935 | remove file |
| `config/maps/boolean_union_probe.json` | added | overlapping-box union fixture | run 002344 | remove file |
| `assets/maps/boolean_probe.glb` | added | base floor asset for probe map | runs 235615/000935 | remove file |
| `assets/maps/boolean_union_probe.glb` | added | base floor asset for union probe | run 002344 | remove file |
| `devscripts/dev-profiles/boolean-probe.json` | added | isolated probe profile | runs 235615/000935 | remove file |
| `devscripts/dev-profiles/boolean-union-probe.json` | added | isolated union profile | run 002344 | remove file |
| `docs/specs/entity-editor/entity-editor.md` | modified | R-MAP-EDITOR-BOOLEAN-01..03 + decision log | proof contract | git checkout |
| `docs/evidence/boolean-map-editor/*.md` | added | persisted measure-events reports | cited below | remove files |

# Build evidence

- Source tree compiles and links the shared game DLL through the root dev-loop. Final build request `build-request-4b783fb54b07`, attempt `game-dll-20261224T000804230253Z-ee7f93`, published game generation **1548**, source generation 66, DLL `build/game/generation-1548/game-g1548.dll` sha256 `3b4d28e417659b0f6eb0876c832c87c85ff014fc0c9a65da551e7a305db9ca0c`.
- Postmortem: `.dev/build-timings/game-dll-20261224T000804230253Z-ee7f93.json`; status success, no compile/link errors, duration 24.418 s (budget 300 s), changed source `src/gamemode/map-config.cpp`, no dominant phase.
- Build progression: gen 1544 initial slice; gen 1545 float-round-trip stable baked hash; gen 1546 concave solid interior signed volume; gen 1547 load-time baked validation; gen 1548 rejected-file retry guard. Build requests: `build-request-20d0dd92bd0c`, `build-request-5fe6a27bca60`, `build-request-fd6e10fde74f`, `build-request-f82f06a0f774`, `build-request-4b783fb54b07`.
- Pinned live runs used EXE artifact `2026-12-23T23:23:29.341033Z` (sha256 `bc65184e...`) with the generation DLL above; this is build evidence only, not runtime proof by itself.

# Live runtime proof

### Editor workflow, subtraction, repeated Boolean, undo/redo, invalid inputs (run `20261223_235615`, gen 1546)

- Journals: `logs/2026-12-23/20261223_235615/client-01/events.jsonl`, `logs/2026-12-23/20261223_235615/server-01/events.jsonl`; persisted report `docs/evidence/boolean-map-editor/measure-20261223_235615-editor.md` and `measure-20261223_235615-geometry.md`.
- Preview `wall - sphere_cut`: `map-editor.boolean.previewed` result 354 triangles, volume 115.814 m3, depth 2, node_count 3, mesh_hash 10226029227389075341, `collision_changed:false`, revision 2; collision stayed 970 triangles and wall probe `[0,4,2.2]` stayed `inside:true`.
- Cancel: `map-editor.boolean.cancelled`, revision unchanged, original render/collision restored.
- Apply: `map-editor.boolean.applied` new part `boolean_30c19b00cf6cbff28a4a830a82974de8`, revision 3, collision rebuilt 970 -> 592. Probes after apply: hole center `[0,0,2.2]` `inside:false` with +-X rays missing (5 m); surrounding wall `[0,4,2.2]` and `[0,4,6.5]` `inside:true`.
- Undo/redo: `map-editor.undo.applied`/`redo.applied` restored block snapshots; `mapeditor rebuild_collision` flushed the lazy collision dirty flag and probes flipped wall restored (`inside:true`, 970 tri) then hole reopened (`inside:false`, 592 tri).
- Repeated Boolean: subtracting `sphere_cut2` from the Boolean part emitted preview/apply depth 3, node_count 5, result 902 triangles, volume 107.451 m3, mesh_hash 496307944223878067, revision 8. Both lower/upper hole probes `inside:false`; both adjacent wall probes `inside:true`. Saved config has format 2 / `boolean_parts_v1`, full five-node source tree (box concrete, sphere stonev2, subtract, sphere stonev2, subtract) and baked material list concrete/stonev2.
- Invalid inputs rejected with `map-editor.boolean.rejected`: `invalid_operands` (same id), `operand_not_found` (missing id), `unsupported_operand_shape` and `unsupported_base_shape` (cylinder added then deleted); revision/data preserved.

### Union live proof (run `20261224_002344`, gen 1548)

- Journals: `logs/2026-12-24/20261224_002344/client-01/events.jsonl`, `logs/2026-12-24/20261224_002344/server-01/events.jsonl`; persisted report `docs/evidence/boolean-map-editor/measure-20261224_002344-union.md`.
- Preview/apply `box_a union box_b`: result 28 triangles, volume 12.0 m3, depth 2, node_count 3, mesh_hash 15643347355587078215, new part `boolean_7a97f30478a9dc0c2add623c24449aac`, revision 3, collision 38 -> 42.
- Probes after apply: merged interiors `[0.5,0,1]` and `[1.5,0,1]` `inside:true` with +-X hits at merged bounds x=-1/2; outside `[3,0,1]` `inside:false`; saved source root `union` preserves concrete/stonev2 leaf materials.

### Fresh client/server reload and traversal (final gen 1548, run `20261224_000935`; gen 1547 run `20261224_000338`)

- Journals: `logs/2026-12-24/20261224_000935/client-01/events.jsonl`, `logs/2026-12-24/20261224_000935/server-01/events.jsonl`; reports `docs/evidence/boolean-map-editor/measure-20261224_000935-geometry.md`, `measure-20261224_000935-parity.md`.
- Client and server load the saved two-cut map: both `map-entity.loaded` block_count 2, content_hash_fnv1a64 `1014862931283875659`; both `map-authored-geometry.applied` collision_triangles 916; server `npc.collision-world.summary` headless_triangles 916 / npc_triangles 916.
- Collision probes: lower hole `[0,0,2.2]` and upper hole `[0,0,6.5]` `inside:false` with +-X rays missing; cavity boundary hits at 2.8 (lower) and 1.3 (upper); wall probes `[0,4,2.2]` and `[0,4,6.5]` `inside:true`.
- Player traversal (clean +X, y constant): start `[-5.475,0.263,1.81]` -> end `[13.834,0.263,1.81]`, world_move `[1.016,-3e-6]`, crossed wall plane through the hole with zero server corrections during the move.
- Adjacent wall blocking: start `[-5,4,1.81]` -> end `[-1.729,4.0001,1.81]`, blocked at wall west face, zero server corrections during the move. Server corrections observed in the run were only teleport-race corrections (client ticks 1397/1398 and 32793).
- Rejection and rate-limit proof: version 3 reload emitted `map.geometry-format.rejected` (`supported_max:2`) once on client and once on server; a tampered baked vertex without updated hash emitted `map.geometry-format.rejected` reason `boolean_baked_mesh_hash_mismatch` for block `boolean_8c71595b058f35b828e5aeb2811a5225` once on server and twice on client (explicit reload + watcher), not every frame. Active map stayed revision 2, collision stayed 916, hole/wall probes stayed valid; restoring the valid file reloaded cleanly.

# Runtime defects observed and fixed during proof

1. Gen 1544: preview/apply rejected the just-baked mesh after JSON round-trip (`boolean_baked_mesh_hash_mismatch`) because raw float bits and normal renormalization changed on load; fixed hash quantization and stable unit-normal handling in gen 1545.
2. Gen 1545: concave Boolean wall-minus-sphere classified as non-solid by AABB-center orientation, so `worldPointInsideSolid` returned false for solid wall regions; fixed with signed-volume interior classification in gen 1546.
3. Gen 1546: tampered baked mesh reload loaded the map then dropped the Boolean part from render/collision; moved baked hash/source validation into map load before active-state swap in gen 1547.
4. Gen 1547: rejected map reload retried and logged `map.geometry-format.rejected` every frame while bad file remained on disk; fixed by recording rejected mtime in gen 1548 (rejection now once per change).

# Remaining gaps and human review

- Runtime collision is the validated baked closed triangle mesh (curved sphere chord error recorded in source data as `chord_error_m: 0.02`); analytic primitive curves are preserved only in the saved source tree for future analytic collision/Edit Boolean.
- First slice supports box/sphere leaves and nested Booleans; cones, wedges, ladders and imported GLB operand editing are not implemented in this slice.
- Human visual review of the rendered hole/material appearance in the live game window remains; source/build/runtime evidence above is separate from visual acceptance.
