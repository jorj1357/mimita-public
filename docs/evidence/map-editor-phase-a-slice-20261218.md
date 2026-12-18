# Map Editor Phase A + first slice evidence — 2026-12-18

**Gate 2 status:** NOT ACCEPTED. Automated runtime proof only; owner visual confirmation remains separate.

## Scope delivered

- **Phase A — canonical specification:** `docs/specs/entity-editor/entity-editor.md` now contains “Canonical Map Editor requirements ledger — 2026-12-18” with 18 stable requirement IDs and independent columns **Specified / Implemented / Runtime verified / Visually verified / Human accepted / Deferred / Blocking dependency**. Every earlier requirement and decision log is preserved. Related specs cross-reference the ledger instead of creating competing specifications: `world-projects.md`, `model-and-texture-editor.md`, `animation-editor.md`, `actor-presets.md`, `gui/guiv2.md`.
- Owner-confirmed semantics recorded: holding Shift inverts the current snap state for the gesture; Alt+click selects an individual child of a grouped Model (Ctrl+click remains additive multi-selection).
- **Evidence scopes preserved separately:** gen-1372 `docs/evidence/map-gizmo/*` automated Gate 1 77/77 with Gate 2 visual failure; gen-1381 `docs/evidence/human-usability-20261218.md` separate human-usability proof; this slice adds its own requirements/evidence.

## First implementation slice

- Block visibility is a persisted authored property (`visible`, default true), respected by render geometry, collision geometry and viewport picking while hidden blocks remain selectable in the editor. The inspector reads and toggles the real value.
- Starter/GLB geometry visibility and deletion: selecting a `MapGLBObject` now exposes real Visible and Delete controls, creating/updating `MapGLBObjectOverride` (`visible`, `deleted`, `collision=false`) that renderer/outliner/picking respect and world-project JSON persists. This addresses the root cause for `arena1_base_floor`-style starter nodes appearing undeletable or invisible to visibility toggles (they are GLB override nodes, not authored blocks).
- Camera: pointer wheel zooms editor camera toward the cursor/surface pivot with `map-editor.camera.zoom`; RMB+wheel adjusts movement speed with `map-editor.camera.speed`; WASD remains independent of RMB except text focus; `F` now frames the union bounds of multi-selection and emits `map-editor.camera.focus`.
- Selection: rectangle selection tests projected object corner bounds and includes partial intersections.
- Gizmo: Shift snap inversion applied to vertex/grid/surface/scale/angle snap checks; live normalized rotation degree feedback (`rotate 359.9 deg`) updates status during drag; Shift no longer applies camera speed boost in map editor.
- Part base appearance controls: inspector RGB 0–255 sliders, opacity slider and UV scale fields for blocks and chunk parts; multi-selection RGB/opacity apply to all compatible selected objects; `surface_color` console command accepts owner-facing 0–255 RGB (normalized internally) and legacy 0–1 values.
- `config/mapeditor.json` properties panel height increased to 360 for the new controls.

## Build and runtime proof

- Final generation: **1383**
- Request: `build-request-6df0117ff0cb`; prior full slice build generation 1382 request `build-request-fab7884301ee`.
- Code hash: `573e4ab958335dba4b041598c1423f379e9fd53d56fe315a72de3444062de8e8`
- Scenario: `devscripts/scenarios/map_editor_slice_v1.json` — visible isolated run against generation 1383.
- Final run: `20261218_045002` — **PASS 11/11**, zero `process.crash`. Result `docs/evidence/map_editor_slice_v1-gen1383-result.json`.
- Observed events include:
  - `map-editor.chunk.visibility.applied` block `block_small` visible `false` then `true`
  - `map-editor.surface.applied` opacity `0.5`, color_rgba `[1.0, 0.0, 0.0, 1.0]` (from owner-facing RGB 255,0,0,1)
  - `map-editor.block-uv` `u=2.0`, `v=3.0`
  - `map-editor.object.deleted` `kind=glb`, `id=node:0`
  - `map-editor.camera.focus` `selection_count=1`
  - `map-editor.paste.completed` `success=true`, `selection_count=1`
- Generation 1382 run `20261218_044706` also PASS 11/11 before color-input normalization; retained in scenario logs.

## Offline proofs

- `devscripts/quality/test_map_editor_slice.py`: PASS 11 mutations detected.
- `devscripts/quality/test_map_gizmo_contract.py`: PASS (existing Gate 1 static contract preserved).
- `devscripts/quality/test_human_usability.py`: PASS 26 mutations.
- `devscripts/quality/test_ui_scale.py`: PASS 12 mutations.
- `devscripts/packet_registry_codegen.py`: 89 packets unchanged.
- Syntax-only compile of all changed C++ translation units passed.

## Not yet implemented (tracked in canonical ledger; do not overclaim)

- Shared numerical property widget with expressions/drag/wheel/mixed values (`R-MAP-EDITOR-NUMERIC-01`).
- Full Part appearance: texture picker thumbnails/search/sort/zoom, texture/material alpha compositing, UV offset/rotation/repetition, material overlays, reorderable layers, per-face selection tool and visual UV manipulation (`R-MAP-EDITOR-*` appearance/face/layer/UV IDs).
- Durable Model hierarchy, folders, drag-drop reparenting, lock controls, grouping/pivots, Alt+click child selection (`R-MAP-EDITOR-SELECTION-01`, `R-MAP-EDITOR-EXPLORER-01`), actor/animation integration.
- Rendered-pixel appearance matrix (red block alpha 0/0.5/1, UV visual transforms, per-face/layer visuals, five-block RGB screenshot, starter-geometry visual check) and deliberate visual failure mutations.
- Part placement raycast/nearest-surface fallback and configurable GUI windows; simulation reset workflows.
