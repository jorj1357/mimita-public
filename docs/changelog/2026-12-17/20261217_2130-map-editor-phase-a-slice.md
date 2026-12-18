// 2026-12-18
# Task

- Task ID: map-editor-phase-a
- Session ID: human-usability-implementation
- Owner: human-usability-wave
- Focus: Canonical map editor specification reconciliation and first implementation slice (starter visibility/deletion, camera/gizmo input, base appearance controls)
- Summary: Added the canonical consolidated Map Editor requirements ledger to `docs/specs/entity-editor/entity-editor.md` with independent Specified/Implemented/Runtime verified/Visually verified/Human accepted/Deferred/Blocking dependency fields and cross-references in related specs. Implemented the first verified slice: editable/deletable GLB overrides, effective block visibility persisted in map JSON and respected in render/collision/picking, camera wheel zoom and RMB+wheel speed, multi-selection framing and partial-intersection box selection, Shift snap inversion per owner confirmation, live rotation degree feedback, RGB/opacity/UV controls with multi-selection color/opacity application, and a dedicated scenario/static-mutation contract.
- Status: Phase A specification complete; first implementation slice built and verified as recorded below. Full Part appearance compositing/layers/UV tool/hierarchy/numeric widget remain tracked in the canonical ledger.
- Date, time, timezone: 2026-12-18T04:30:00-05:00, ISO 8601
- Branch: codex/creative-studio
- Base commit: 3d5037fd3
- Final commit: working tree changes

# Changes

| File | Change |
|---|---|
| `docs/specs/entity-editor/entity-editor.md` | Canonical Map Editor requirements ledger (18 stable requirement IDs, status fields, owner-confirmed Shift inversion and Alt+click child select, evidence scope separation) |
| `docs/specs/{world-projects/world-projects,creators/model-and-texture-editor,animations/animation-editor,actor-presets/actor-presets,gui/guiv2}.md` | Cross-reference notes to the canonical ledger, no competing specs |
| `src/gamemode/map-config.{h,cpp}`, `src/map/map-authored-geometry.cpp` | Authored block `visible` field serialization/parse, geometry signature/render/collision skip when hidden |
| `src/mapeditor/map-editor.{h,cpp}`, `config/mapeditor.json` | Block/GLB visibility and GLB deletion overrides, GLB property controls, RGB/opacity/UV controls, space for properties panel, wheel camera zoom/RMB+wheel speed, multi-object focus, partial box selection, Shift snap inversion, live rotation feedback, multi-selection color/opacity |
| `src/game/game-input-module.cpp`, `src/engine/engine-tick-camera.cpp` | Route viewport wheel to map editor camera; reserve Shift for snap inversion in map editor instead of camera boost |
| `devscripts/scenarios/map_editor_slice_v1.json`, `devscripts/quality/test_map_editor_slice.py` | Requirement-specific visible runtime scenario and 11-mutation offline contract |

# Validation

- Offline: syntax-only compile of all changed TUs passed; `test_map_editor_slice.py` PASS 11 mutations; `test_map_gizmo_contract.py` PASS; `test_human_usability.py` PASS 26; `test_ui_scale.py` PASS 12; packet codegen 89 unchanged.
- Build and runtime: final generation **1383**, request `build-request-6df0117ff0cb`, code hash `573e4ab958335dba4b041598c1423f379e9fd53d56fe315a72de3444062de8e8`; `map_editor_slice_v1` run `20261218_045002` **PASS 11/11** (block visible false/true, opacity 0.5, normalized RGB [1,0,0,1], UV 2/3, GLB delete node:0, focus, paste selection, no crash). Result `docs/evidence/map_editor_slice_v1-gen1383-result.json`; full evidence `docs/evidence/map-editor-phase-a-slice-20261218.md`.
- Human Gate 2: NOT ACCEPTED. Owner visual confirmation required for all slices.

# Decision record

- Owner confirmed Shift inverts snap state for the gesture and Alt+click selects a child within a grouped Model. Full container/flex layout and appearance layering/UV tool remain specified and tracked; this slice does not claim them implemented.
