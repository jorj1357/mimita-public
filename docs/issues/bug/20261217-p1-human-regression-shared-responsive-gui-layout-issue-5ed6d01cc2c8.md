# issue-5ed6d01cc2c8: P1 human regression: shared responsive GUI layout for native and Lua

## Human report (verbatim, immutable)

> Increasing UI scale makes buttons larger and pushes interface elements off-screen. Scaling appears anchored to the top-left corner rather than adapting the layout to the available screen.


## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Shared `UiLayout::resolveBox` anchors/min-max/viewport clamp and `wrapText` primitives added; Lua widgets parse anchor_x/anchor_y/min_width/max_width/min_height/max_height/wrap; viewport-fit remains active. My Creations label/row overlaps fixed and screenshot-inspected on gen1381. Full container/flex migration of video editor, row/column auto-size, scroll overflow and resizable panels remain open.

## Attempt

### 2026-12-18T04:24:47.703Z — human-usability-wave

Source: build (build-request-fab7884301ee:requested)
Hypothesis: Map editor Phase A + visibility/deletion/camera/gizmo/appearance slice
Result: unknown
Files: src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/map/map-authored-geometry.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/game/game-input-module.cpp, src/engine/engine-tick-camera.cpp, config/mapeditor.json
Build: build-request-fab7884301ee generation=0
Run: 
Next: wait for build approval and publish

## Map editor Phase A / first slice update — 2026-12-18T04:30:00-05:00

Agent: `human-usability-wave`. Phase A canonical Map Editor requirements ledger added to `docs/specs/entity-editor/entity-editor.md` (18 stable IDs with Specified/Implemented/Runtime verified/Visually verified/Human accepted/Deferred/Blocking dependency). First slice implemented: block/GLB visibility fields, GLB delete overrides, RGB/opacity/UV controls, camera wheel zoom/speed, multi-selection focus/partial box selection, Shift snap inversion (owner-confirmed), live rotation degree feedback. Full container/flex layout remains deferred in ledger.

## Attempt

### 2026-12-18T04:47:52.472Z — human-usability-wave

Source: build (build-request-6df0117ff0cb:requested)
Hypothesis: Normalize map editor surface_color 0-255 input
Result: unknown
Files: src/mapeditor/map-editor-commands.cpp
Build: build-request-6df0117ff0cb generation=0
Run: 
Next: wait for build approval and publish
