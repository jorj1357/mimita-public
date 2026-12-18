# Gizmo Playground — human Gate 2 test scene

This is a data-only world template loaded by MiMITA's existing world-project
template path. It contains no hardcoded game-mode C++.

## Open the scene

1. Start the current generation through the root dev-loop or the normal
   `mimita.exe` artifact.
2. Open the console (grave/backtick key) and run:

```text
creator_template gizmo_gate2 gizmo-playground
```

3. Close the console. The new project `gizmo_gate2` opens in the Map Editor.
   It contains a large floor, small/tall/rotated blocks, two vertex-snapping
   blocks, a player spawn, and an authored sky/fog environment.

The same project is now in **My Creations** and can be reopened with **Edit**.
Use `Ctrl+S` to create an immutable version; autosave only writes the working
map.

## Console controls

```text
mapeditor_gizmo tool 1|2|3|4
mapeditor_gizmo snap grid|surface|vertex|scale|angle 0|1
mapeditor_gizmo scale_step <metres>
mapeditor_gizmo angle_step <degrees>
mapeditor_gizmo grid 0|1
mapeditor_gizmo state
mapeditor select <object-id>
mapeditor focus
```

Defaults are in `config/mapeditor.json`. The main map tools are also on the
top-left toolbar: **1 Select**, **2 Move**, **3 Scale**, **4 Rotate**. The
Animation panel keeps its own 1–4 controls.

## What to test

### Selection and tools

- Press **1**. Only selection is active; no transform handles appear.
- Click the small orange block. Ctrl+click the tall blue block. Both are
  selected and the pivot is their common center.
- Click empty floor to clear selection. Drag a box around several blocks.
- Press **2**, **3**, **4** and confirm the toolbar and the visible handle
  family change together: XYZ arrows, six scale handles, three rings.
- Click into the Explorer search box and type `2`, `3`, `4`. The tool must not
  change and the free camera must not move.

### Move and surface dragging

- Select the small block and press **2**.
- Hover each arrow: it highlights and the cursor changes. Drag the red X arrow
  and watch the block and arrow update continuously before releasing.
- With **1 Select**, drag the selected block across the floor. It should keep
  the press offset and follow the surface under the cursor.
- Turn snapping on independently and compare:
  - `mapeditor_gizmo snap grid 1` (grid snap; G toggles),
  - `mapeditor_gizmo snap surface 1` (B toggles surface snap),
  - `mapeditor_gizmo snap vertex 1` (V toggles vertex snap).
- For vertex snap, bring the source block near the green target block and drag
  until a magenta target cross appears. The nearest source corner should align
  to that vertex; small cursor movements should not rapidly switch vertices.
- `mapeditor_gizmo grid 1` shows the world grid centered at `(0,0,0)` with its
  origin axes. Spacing/extent come from `config/mapeditor.json`.

### Scaling

- Select the small block, press **3**.
- Drag one of the six handles. Only that side moves; the opposite side stays
  fixed, and the handles track the new size.
- Hold **Ctrl** while dragging one axis: both sides scale symmetrically.
- Hold **Alt** while dragging any handle: all axes scale uniformly and the
  block keeps its proportions.
- Select a rotated block and repeat. Handles use its local axes and the block
  must not shear, flip inside-out, or produce non-finite values.
- Turn scale snapping on with `mapeditor_gizmo snap scale 1`; set its step with
  `mapeditor_gizmo scale_step 0.25`.

### Rotation

- Select a block and press **4**.
- Hover and drag the red, green and blue rings. Rotation is constrained to one
  axis, updates continuously, and snaps to the angular step when enabled.
- Enable angle snap with `mapeditor_gizmo snap angle 1` and set its step with
  `mapeditor_gizmo angle_step 15`.
- Rotate more than a full turn in both directions, then rotate another axis.
  The block must keep its orientation without Euler flips or numerical drift.
- Multi-select blocks, rotate, and confirm all positions orbit the shared pivot.

### Camera + manipulation + clipboard

- Select the small block, press **2**, press **Ctrl+C**, then **Ctrl+V**. The
  pasted block is selected.
- `mapeditor focus` the pasted block.
- Hold **right mouse** to navigate, hold **W/A/S/D** to move, and while still
  navigating hold **left mouse** on an arrow and drag it. Camera movement and
  the object manipulation should coexist; releasing left mouse commits while
  right navigation may continue.
- Confirm `Ctrl+C`/`Ctrl+V` still work while right-mouse navigation is active.

### GUI ownership and cursor

- Select the small orange block, then click **Browse** beside Material in the
  Properties panel and apply a texture. Selection must stay on the block and
  the world behind the picker must not be clicked.
- Open **Environment** and scroll. Labels and buttons move together.
- Click and drag in the Explorer panel, its scrollbar and empty area; world
  selection must not change from clicks that belong to the panel.
- Move the physical mouse over a gizmo handle: cursor changes to a pointer.
  Press and drag: cursor stays in the grabbing state until release or Escape.

### Undo, save and reopen

- After each completed manipulation, press **Ctrl+Z** once: the entire gesture
  reverts (not one step per frame). **Ctrl+Y** restores the complete gesture.
- Press **Escape** during a drag: the pre-drag transform is restored.
- Press **Ctrl+S**, leave the editor, reopen `gizmo_gate2` from **My Creations**
  and confirm transforms, environment and blocks match.
- Start **Play Test** and verify the floor and blocks visibly render and have
  collision at the edited transforms.

## Known scope limits in this slice

- `Ctrl+G` group / `Ctrl+U` ungroup are deferred until the project has a
  persisted Model/parent hierarchy. Multi-selection transforms already work;
  grouping is not faked in editor-only state.
- The source vertex is selected automatically as the selected object's corner
  nearest the pointer at drag start; there is not yet a separate source-vertex
  picker/vertex-edit mode.
- Actor, animation-pose, camera and video-world editors can call the shared
  gizmo math and overlay primitives, but their full asset-aware integration is
  a follow-up. The animation editor keeps its existing override workflow.
- This scene is for Gate 2 feel review. Automated Gate 1 evidence lives under
  `docs/evidence/map-gizmo/`.
