# Shared GUI input ownership and map-editor gizmo — implementation report

**Date:** 2026-12-17
**Parent requirement:** `R-MAP-EDITOR-TRANSFORM-01` in
`docs/specs/entity-editor/entity-editor.md`; owner request for independent,
responsive selection/move/scale/rotate/snap/cursor/navigation behavior.
**Parent capability ledger:** `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`
is preserved unchanged. This slice is tracked in
`docs/investigations/2026-12-17-map-gizmo-capability-matrix.json`.
**Gate 1 result:** PASS on published generation **1372** (`build/game/generation-1372/game-g1372.dll`,
SHA-256 `96f12b9ff7334c472e349167bb839580650578e8322cfe9fa1ac8c5947c83c65`),
77/77 scenario assertions passed, 0 fallbacks, 0 process crashes.
**Gate 2 result:** not yet run; human playtest instructions are in
`config/world-projects/templates/gizmo-playground/README.md`.

## 1. Scope delivered in this slice

- Shared framebuffer-space GUI ownership registry (`src/gui/ui-input-ownership.h/.cpp`)
  used by native widgets, native floating windows, Lua app windows/panels,
  music widget, map panels, modal material picker, and the viewport.
- Topmost interactive UI consumes pointer/scroll input before viewport
  selection, manipulation or right-mouse camera navigation.
- One keyboard dispatch owner shared by host-forwarded and agent-injected keys
  (`src/game/game-input-module.cpp`); focused text fields / modal terminal
  windows retain priority over editor shortcuts and free-camera movement.
- One main Map Editor tool state: Select=1, Move=2, Scale=3, Rotate=4.
  Keyboard and toolbar buttons select the same state; the Animation panel
  keeps its separate `mGizmoMode`.
- Real viewport manipulation:
  - Select: click/Ctrl-click/Shift-click, box selection, and bounded surface
    drag with the press offset retained during the gesture.
  - Move: XYZ arrows, closest-ray/axis parameter, continuous preview.
  - Scale: six directional handles; one-sided side scaling, Ctrl symmetric
    scaling, Alt uniform scaling, local axes for a rotated single object,
    scale snapping helpers/config.
  - Rotate: three rings, quaternion deltas composed from the gesture-start
    orientation, angular snapping to the configured step, multi-object
    selection support.
- Snapping configuration in `config/mapeditor.json`: grid, surface, vertex,
  scale and angle flags/steps; vertex snapping uses screen-space acquisition
  with release/hysteresis thresholds and draws the active target and source
  lines; world grid is centered at `(0,0,0)` with configurable spacing/extent.
- Always-on-top overlay primitives for gizmo beams/spheres/rings so handles
  stay visible above geometry.
- Shared cursor states: default, hover-handle, grabbing, text-editing,
  camera-navigation. `camera_navigation` is now published on every
  right-mouse-looking frame instead of being skipped by an early return.
- Camera navigation and manipulation coexist: a captured left-button gizmo
  drag starts while right-mouse navigation is active, continues while W
  moves the free camera, commits on release, and returns cursor ownership to
  `camera_navigation` until right mouse is released.
- Copy/paste shortcuts work while navigating.
- One gesture = one undo snapshot; release commits one
  `map-editor.transform.committed`; Escape cancels the active drag, restores
  the pre-gesture map state, and preserves the selection (Escape is consumed
  once even when both the key dispatch path and frame poll see the edge).
- Saving uses the existing world-project immutable-version path, reopening
  restores the saved transform, and undo/redo step in whole gestures.
- Isolated automated client runs default to muted audio (`MIMITA_TEST_MUTE_AUDIO=1`).

## 2. Reuse map

| Existing owner | Reused for | Not duplicated |
|---|---|---|
| `GuiWindowManager` | native window topmost/focus and region registration | no second native window manager |
| `uiButton` / `uiSlider` / `uiTextInput` / scroll areas | hit-region sources and existing input behavior | no parallel widget renderer |
| `LuauAppUi` | Lua window/panel regions in the same registry | no Lua-only priority system |
| `InputRouter` | cursor, mouse buttons, keys for physical/host/agent input | no editor-specific cursor or GLFW polling path |
| `InputCommandSystem` / `handleGameInputKey` | single keyboard dispatch with modal/text priority | no second agent-only shortcut path |
| `MapEditor` selection/undo/clipboard/map document | transform targets and edit transaction | no parallel map document |
| `DebugVis` overlay buffers | gizmo overlay geometry | no second debug draw pipeline |
| `map-editor-module` action resolver | object click resolution | no second selection owner |
| world-project save/profile paths | durability | no new project format |

## 3. Runtime evidence

All runs are isolated visible runs launched through the root dev-loop CLI with
`game_generation: 1372`, `resolution 2` (1024x768) pinned at scenario setup,
and `MIMITA_TEST_MUTE_AUDIO=1`. Every log loaded generation 1372, recorded no
`game.generation.restored` fallback, and recorded no `process.crash`.
Compact evidence is in `docs/evidence/map-gizmo/summary.json`; full scenario
result JSONs are copied under `docs/evidence/map-gizmo/results/`.

| Scenario | Run ID | Verdict | Assertions | Key measured evidence |
|---|---|---|---|---|
| `gizmo_pilot_v1` | `20261217_230012` | PASS | 2/2 | Template `gizmo-playground` applied; state event emitted for `block_small`. |
| `gizmo_tools_visibility_v1` | `20261217_230038` | PASS | 12/12 | Keyboard 2/3/4/1 and toolbar clicks moved one tool state: `move, scale, rotate, select, move, scale`; rendered handle families submitted above world with 3/6/3/3/6 handles. |
| `gizmo_input_ownership_v1` | `20261217_230108` | PASS | 10/10 | Picker backdrop owned clicks (`map.material.modal-backdrop`), panel owned cursor (`map.material.modal`), outliner owned clicks (`map.outliner`); typed `2` kept `tool=select` and cursor `text_editing`; selection stayed `block_small`, count 1; pick count 0; no camera-navigation state from outliner right-click. |
| `gizmo_transform_probe_v1` | `20261217_230137` | PASS | 3/3 | Real commits: move `-6 → -6.49219` (278 preview updates), one-sided scale `-6 → -6.14063` (177), rotate (176), surface-select `-6 → -6.06452` (254). |
| `gizmo_move_v1` | `20261217_230214` | PASS | 10/10 | Hover → grabbing → default cursor; move commit `-6 → -6.49219` (223 updates); undo depth 1 → 0 and redo depth 1 via Ctrl+Z/Ctrl+Y. |
| `gizmo_scale_v1` | `20261217_230243` | PASS | 5/5 | Four scale commits. One-sided X: size 4→3.71875, pos shifts to -6.14063. Ctrl symmetric: size 4→3.4375, center unchanged. Alt uniform: size (4,3,2)→(3.71875,2.78906,1.85937). Rotated block (30° Z): local-X handle changes size 5→5.21746 with rotation unchanged and no non-finite/shear. |
| `gizmo_rotate_v1` | `20261217_230311` | PASS | 7/7 | Ring handle 8 dragged 329 preview updates; rotation adopts 75° then 165° (15° snap); multi-select `select_kind block` yields 6 selected objects. |
| `gizmo_persistence_v1` | `20261217_230334` | PASS | 4/4 | Move `-6 → -6.28125` saved as version `1b2a90df…`; reload + reselect shows `-6.28125`; second drag cancelled by Escape restores `-6.28125` and keeps `block_small` selected. |
| `gizmo_navigation_clipboard_v1` | `20261217_230403` | PASS | 6/6 | Ctrl+C/Ctrl+V pasted 1 block (`success=true`); while right-mouse navigating and W moving the camera, left-handle drag committed a move with 250 preview updates; cursor states include `camera_navigation` and `grabbing`. |
| `gizmo_gate1_final_v1` | `20261217_230429` | PASS | 18/18 | Combined run: tool keys, move/scale×3/rotate/surface commits, undo/redo, all five cursor states, modal picker + text focus + outliner ownership, paste while navigating, origin grid visible (`grid_visible=true`), 13 undo entries retained. |

Additional static/mutation contract check:
`python devscripts/quality/test_map_gizmo_contract.py` → `map_gizmo_contract: PASS`.
It guards ownership registration, input-router mouse/key usage, single agent
key dispatch, gizmo overlay primitives, main-vs-animation tool separation,
scale paths, quaternion rotation, vertex snapping hooks, camera text-focus
blocking, isolated-run audio mute, and that the Lua actor-input command no
longer steals `agent.input`.

### Automation/runtime defects found and fixed while proving Gate 1

1. Map Editor Select clicks/surface drags used raw `glfwGetMouseButton`, so
   agent/host-forwarded pointer input could start gizmo handle drags but not
   selection clicks or surface drags. Both buttons and modifier state now come
   from `InputRouter::mouseDown` / `InputRouter::keyDown`.
2. `luau-script-host.cpp` registered a second `agent.input` command that won
   registration order and swallowed normalized key injection. World-script
   actor input is now `luau_agent_input`; the shared `agent.input` handler
   still accepts the legacy `attack|grab|interact <0|1>` form.
3. `agent.input key` only updated held input-router state; it now calls the
   shared `handleAgentKeyInput` dispatch path, and the key parser accepts all
   letters A–Z, digits, Enter/Tab/Delete/Backspace, and CTRL/SHIFT/ALT.
4. Right-mouse-looking frames returned before `updateMapCursorState()`, so
   `camera_navigation` was never emitted. The looking branch now publishes
   cursor state each frame.
5. Escape during a drag was consumed by both key dispatch and the frame-level
   Escape edge, cancelling the drag and then immediately clearing selection.
   `MapEditor::handleEscape()` now consumes one Escape per frame (adjacent
   frame ordering tolerated), preserving selection and restoring the
   pre-drag transform.

## 4. Deferred, partial, and failed requirements

No Gate 1 requirement marked below is claimed verified.

- **Ctrl+G / Ctrl+U grouping — deferred.** The map document has no persisted
  Model/parent hierarchy. Multi-selection, movement, rotation, scaling,
  clipboard and stable object IDs work without inventing a non-persistent
  group list. Dependency: a durable world-project parent/Model hierarchy.
- **Editable arbitrary pivot — deferred.** Shared multi-selection center and
  local single-object frame are implemented; a user-authored pivot point is
  not.
- **Explicit source-vertex picker — deferred.** The source corner is selected
  automatically as the nearest selected-object corner at drag start;
  dedicated source-vertex selection/vertex-edit mode is not present.
- **Vertex/scale snapping visual target and hysteresis — implemented but not
  runtime-verified in Gate 1.** Code/config paths exist (screen-space vertex
  acquisition, release/hysteresis pixels, overlay target/source lines, scale
  increment snapping) and the static contract passes; the automated Gate 1
  scenarios exercise grid/surface/angle defaults and origin grid visibility,
  but not vertex-target acquisition, hysteresis switching, or scale
  increment snapping. Gate 2 lists exact human checks for them.
- **Multi-object pivot orbit — partially verified.** Multi-selection count (6
  blocks) is verified; a multi-object rotate commit and shared-pivot orbit
  measurement were not part of the passing assertions (code composes around
  selection center; single-object quaternion rotation, snapping and preview
  are verified).
- **Actor/animation/camera/video editor integration — deferred follow-up.**
  Gizmo math, overlay primitives, input ownership, cursor states and tool
  state are reusable; only the Map Editor viewport is wired in this slice.
  World-override manipulation in the video editor and animation-pose
  authoring remain follow-ups; the Animation panel keeps its existing gizmo
  workflow.
- **Full HUD/window migration to Lua — not done.** Lua windows/panels
  register in the shared registry, but historical bespoke widgets are not all
  converted.
- **Animated pose tracks / complete-revolution rotation counts — not
  supported.** Orientation is stored as quaternion-composed Euler orientation
  per gesture; continuous multi-turn animation tracks are out of scope.
- **No failing implemented Gate 1 scenario.** One environmental limit: the
  dev-loop's normal-launch verifier failed transiently while the host was
  saturated by concurrent compilation and an unrelated foreground game
  (client startup timeouts). Generation 1372 is published, current/ready
  point at 1372, last-known-good is 1372, and all isolated pinned runs above
  passed. `docs/evidence/map-gizmo/summary.json` is the acceptance record.

## 5. Source changes

Product/shared code (working tree, with shared agent changes preserved):

- New `src/gui/ui-input-ownership.h` / `.cpp` — framebuffer-space region
  registry, pointer capture, cursor state/apply, topmost hit test.
- `src/mapeditor/map-editor.cpp` / `map-editor.h` — map tools, gizmo
  frame/hit-test/render, move/scale/rotate/surface drags, snapping, overlay
  cursor states, Escape dedupe, InputRouter mouse/key state, live preview,
  one-gesture transactions, event stream and map command hooks.
- New `src/editor/gizmo-math.h` — header-only scale/quaternion/vector helpers.
- `src/mapeditor/map-editor-commands.cpp` — `mapeditor_gizmo` command surface,
  template map application, state diagnostics.
- `src/mapeditor/map-editor-config.h` / `.cpp`, `config/mapeditor.json` —
  gizmo/snap/grid configuration.
- `src/debug/debug-visuals.h` / `debug-visuals-render.cpp` — always-on-top
  filled overlay beam/sphere primitives.
- `src/gui/ui-system.cpp`, `src/gui/gui-window.cpp` — frame hooks /
  native-window region registration (shared widget/slider/text/scroll/Lua
  hooks already present in the tree).
- `src/game/game-input-module.h` / `.cpp` — shared key dispatch helper and
  `handleAgentKeyInput`.
- `src/main-systems.cpp` — `agent.input` single owner, all-letter key mapping,
  modifier forwarding, legacy Luau actor input branch.
- `src/engine/engine-tick-camera.cpp` — freecam text-focus blocking.
- `src/audio/audio.cpp` — `MIMITA_TEST_MUTE_AUDIO` guard.
- `src/audio/music-manager-widget.cpp`, `src/luau/luau-app-ui.cpp` — shared
  ownership registration (as present in tree/commit).
- `devscripts/dev_loop/parallel_test_runs.py` — isolated-run audio mute default
  and optional `MIMITA_TEST_STARTUP_TIMEOUT_SCALE` for saturated hosts.
- `devscripts/dev_loop/build_resource_sampler.py` — optional
  `MIMITA_BUILD_MAX_CPU_PERCENT` override (default unchanged 90).

Tests and human scene:

- `devscripts/quality/test_map_gizmo_contract.py`.
- `devscripts/scenarios/gizmo_*.json` — pilot, tools visibility, input
  ownership, move/transform/scale probes, move, scale, rotate, persistence,
  navigation+clipboard, combined Gate 1 final.
- `config/world-projects/templates/gizmo-playground/{template.json,scene.json,README.md}` —
  data-only Gate 2 test project.
- `docs/evidence/map-gizmo/` — result JSONs, summary JSON, README.
- `docs/investigations/2026-12-17-map-gizmo-capability-matrix.json`.

## 6. Gate 1 verification verdict

**PASS** for the implemented Gate 1 slice on generation 1372: 10 scenarios,
77/77 assertions, pinned generation loaded, no fallback, no crashes. Caveats
for non-verified sub-features are listed in §4 and mirrored in the capability
matrix; they are not reported as verified.

## 7. Gate 2 human playtest

Follow `config/world-projects/templates/gizmo-playground/README.md`:

1. Start generation 1372 through the root dev-loop or normal launcher.
2. Open the console (backtick) and run
   `creator_template gizmo_gate2 gizmo-playground`; close console to open the
   Map Editor with floor, small/tall/rotated blocks, two vertex-snap blocks,
   spawn and authored sky/fog.
3. Test selection/tools (1–4 keys and toolbar; type digits in Explorer search
   and confirm tools/free camera do not react).
4. Test Move arrows, Select-surface drag with stable offset, grid/surface/
   vertex snapping (vertex target cross + hysteresis), origin grid at
   `(0,0,0)`.
5. Test Scale six handles: one-sided, Ctrl symmetric, Alt uniform, rotated
   block local axes, `mapeditor_gizmo snap scale 1` and
   `mapeditor_gizmo scale_step 0.25`.
6. Test Rotate rings, `angle_step`, more than a full turn both directions,
   another axis, and multi-select shared-pivot orbit.
7. Test camera coexistence + clipboard while holding right mouse/WASD and
   dragging a handle; confirm cursor changes hover → grabbing → back.
8. Test GUI ownership (material picker, Explorer search/scroll/empty area),
   cursor over handles, Ctrl+Z/Ctrl+Y whole-gesture undo/redo, Escape cancel,
   Ctrl+S, reopen from My Creations, and Play Test collision/render at edited
   transforms.

Known Gate 2 scope limits are reproduced in that README (grouping deferred,
source vertex automatic, other editors not wired).
