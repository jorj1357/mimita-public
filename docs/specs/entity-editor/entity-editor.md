2026 12 18 2026 jorj 
this  is what i want to have be the 1 editor for things
but for now  doing matbe some separate editors idsk 

2026 10 21 1602 
"Cart area: The cart gets a tiny origin point, and its push/block area is placed using settings measured from that point. Your starting size works out to about 3 m × 2.25 m × 1.5 m. If a defender overlaps that area, the cart stops. The exact shape and how it attaches to the origin are still open choices." - https://chatgpt.com/s/cx_6ad91a78bd7081918412eda904a64348  jorj convo  i was lik etop 1% or top 0.1% chat gpt users in  2025 i think  tht is crazy 

2026 10 21 1551 jorj todo o make it so funworld3 has  the spawns defined in the entitt enditor, not in the .glb  
dotn need to edit the.glb to make the map diffrnt

also we nede to make a map eidotr!!!!!!!!!!!!!!
so we 

can make it so like

psuedeo: 

maps\funworld3\funworld3.json
map.glb

the .json has like
what .glb or other files is used here
where are they 
what is rotation
is it destructbiel or not

so u can edit this sutff live too like
add remvove blocks
etc

but 
for now just make it so spawn works like in the json  eidting 
so i can override the spawn ebhaivor right now 

2026 10 20 1712 todo make it so 
spawn volumes
mosner spawn voluems hav ae max
also
a specific set of monsters that the spawn
todo define those paths? not sure whe or where or how right now but hmmm
ueah 
so that a spawn volume is done and then it doenst spawn antthing else just spawns the amount it spawns then thats done 

// 2026-10-08
/* purpose
* document the current Map Entity Editor v0 command surface
* show how authored entities are edited in the active map JSON
* explain live visibility, save, reload, and last-valid behavior
* this document DOES NOT claim that every entity type already has gameplay behavior
* this document DOES NOT replace the Zombie Tower gameplay specification
* this document DOES NOT make commands a bypass around server authority
*/

# Map Entity Editor v0

## What this is

The Map Entity Editor is the terminal and command-level subset of the unified
map editor. The in-game Map Editor v1 viewport is the visual superset: it lists
and edits authored entities, blocks, payload route points, the payload cart
origin, and loaded GLB nodes. The `entity_*` commands remain available for
bounded scripting and for editing the entity subset without opening the
viewport.

All of it edits authored map data stored in:

```text
config/maps/<active-map-id>.json
```

For Zombie Tower 4, the active map ID is `zombietower4`, so the file is:

```text
C:\mimita-v9\config\maps\zombietower4.json
```

The editor has one registry owner, `MapConfigRegistry`. The map ID comes from
the active server map when available, otherwise from the loaded map path. The
editor does not silently edit an unrelated map file.

## Map Editor v1 viewport mode (2026-10-23)

The focused viewport editor is entered and left with:

```text
mapeditor 1
mapeditor 0
mapeditor status
mapeditor save
mapeditor reload
mapeditor freeze <0|1>
```

`mapeditor 1` detaches the gameplay camera through the existing freecam path.
The player and NPC simulation are frozen by default. `mapeditor freeze 0`
leaves the detached editor camera active while the world simulation continues.

Controls:

```text
WASD + Q/E       freecam move (Shift fast, Ctrl slow)
RMB held         mouse look
RMB released     free cursor
LMB              select / drag
Shift+LMB        add or remove from selection
Ctrl+A           select all (text in a focused field; objects otherwise)
Ctrl+C/V/X       copy / paste / cut (text in a focused field; objects otherwise)
Ctrl+D           duplicate
Delete or X      delete selection
Ctrl+Z           undo text edit in a focused field; otherwise undo map edit
Ctrl+Shift+Z/Y   redo text edit in a focused field; otherwise redo map edit
Ctrl+S           save active map JSON (writes a backup)
autosave         debounced map JSON write after edits (no backup)
V                toggle vertex snap
G                toggle 1 m grid snap
F                frame selection from its bounds
Esc              clear selection/drag, then leave editor
PgUp/PgDn        scroll the outliner
wheel            scroll the outliner under the cursor
Ctrl+click row   add or remove that row from the selection
Shift+click row  select the range from the anchor row
Enter            apply the focused position field
```

Focused text fields support typing, selection, clipboard copy/cut/paste, and
local undo/redo. Their keyboard handling takes priority over map selection and
transform shortcuts, so typing or editing a field cannot copy, cut, paste, undo,
or redo map objects. Ctrl+S saves the map while a Map Editor field is focused;
the Luau source editor takes save-key ownership while its source pane is focused.

The bottom help strip is intentionally removed. The only persistent hint is:

```text
Commands are in docs/specs/entity-editor/entity-editor.md
```

The editor selects entities, authored blocks, payload route points, the payload
cart origin, and loaded GLB nodes. Selection uses stable IDs, not pointers.
Runtime actors such as NPCs, players, projectiles, and physics props are not in
this list yet; the list covers authored map data and loaded GLB nodes. Dragging
mutates the in-memory map data through the viewport. Route, entity, and
cart-origin edits do not rebuild collision. GLB translations update collision
incrementally when the affected chunk set is small; map-spanning objects defer
the full rebuild until editor exit or `mapeditor rebuild_collision` so the drag
stays responsive. Explicit Ctrl+S writes a backup; debounced autosave updates
the active map JSON without creating a backup.

### Outliner, search, and properties (2026-10-25)

The outliner occupies the right side of the screen and is drawn in framebuffer
pixels. It has:

- an `OBJECTS <count>` header and a search field;
- a scrollbar inside the outliner, 14 px wide by default, inset 6 px from the
  panel edge;
- PgUp/PgDn and mouse-wheel scrolling;
- row colors by kind and a highlighted selected row with an outline;
- rows for cart origin, payload route points, GLB nodes, entities, and blocks.

Search matches case-insensitive ID, GLB node name, entity type, and kind words
such as `route`, `block`, `glb`, `entity`, and `cart`. Search results are the
same list rows used for clicking, Shift-range selection, and Ctrl-multi-select.

The properties panel below the list shows the primary selection:

```text
SELECTED  <kind> <id>
pos       [x] [y] [z]
rot       <x> <y> <z>       scale <x> <y> <z>
<type, name, material, radius, route flags, or GLB details>
```

The three position fields are editable. Click a field, type a number, and press
Enter to apply the position. The edit uses the same undo, collision refresh, and
autosave path as a handle drag. `Esc` cancels the text focus. Rotation and scale
are displayed for blocks, entities, routes, the cart origin, and GLB nodes.
Map objects require editable rotation and scale fields and viewport gizmos;
display-only transforms are not complete transform authoring. Apply changes
through the same undo, preview, collision refresh, and autosave path as position.

Blocks and chunk parts also have editable `size [x] [y] [z]` fields. Press Enter
to apply positive dimensions, or drag the negative axis endpoint handles to
resize in the 3D viewport. The positive axis handles continue to move the
selection. A resize participates in undo/redo.

### Chunk primitive authoring (2026-11-05)

Map-authored primitive chunks appear in the outliner as
`chunk_part <chunkId>/<partId>` and
`chunk_connector <chunkId>/<connectorId>` rows. Selecting a row places a
non-colliding preview at the editor camera when that chunk has no visible
instance. The world preview draws part wire boxes and connector side markers,
and the existing gizmo moves the selected part or connector in chunk-local
space.

The properties panel edits part position, material, and UV scale. Material and
UV changes refresh already-loaded streamed templates without rebuilding chunk
collision. Structural changes (position, size, collision, connectors, or part
add/remove) mark the generation signature dirty so streamed chunks and their
per-chunk collision proxies are regenerated. Terminal equivalents:

```text
mapeditor chunk_preview <chunkId>
mapeditor chunk_part_material <chunkId>/<partId> <material>
mapeditor chunk_part_uv <chunkId>/<partId> <u> <v>
mapeditor chunk_connector_field <chunkId>/<connectorId> <side|role|orientation|tag> <value>
```

`worldchunk face|material|uv` and `worldconnector connect|disconnect|preview`
use the same owners. Primitive face UVs default to one repeat per world unit;
`uv_scale` and `face_uv_scale` provide per-part and per-face overrides.

The editor toolbar exposes Add Block, Add Chunk, Add Connector, Preview
Connections, Save, and Reload. Add Chunk creates a 10 × 10 m floor and four
directional connectors. Add Block creates a primitive chunk part while a chunk
preview is active, otherwise a map-level block. Preview Connections reports
every connector in the active chunk, including missing matches. Terminal
equivalents include `mapeditor add chunk <id>`, `mapeditor add chunk_part
<box|floor|wall>`, `mapeditor add connector <east|west|north|south>`,
`mapeditor preview_connections`, and `mapeditor set_size <x> <y> <z>`.

### Drag handles

The selection handle is a filled, camera-facing axis gizmo. The default values
live in `config/mapeditor.json`:

- `handle_length: 12.0` (about 5x the old 2.4 m)
- `handle_pick_pixels: 60.0`
- `handle_radius: 0.80` for the end sphere
- `handle_thickness: 0.48` for the shaft

All object types use the same handle size. Axis and plane drags are projected
through screen space: dragging toward the visible handle tip moves the object in
that axis's positive direction, regardless of camera pitch or roll. The
selection center moves all selected objects together; Ctrl-multi-select is the
intended way to move a whole payload route.

### Block wireframes

Authored block wireframes use `block_wire_alpha` from `config/mapeditor.json`,
default `0.5`. Selected blocks use full opacity. Set it to `1.0` to return to
the old fully opaque look.

Copy and paste are internal to the editor and report the affected IDs in the
terminal:

```text
[MAPEDIT] copied 2 objects: entity foo, block bar
[MAPEDIT] pasted 2 objects: entity foo_2, block bar_2
```

Undo/redo is an in-memory authored-data history. Ctrl+S is still the explicit
persistence action. Saves use a temporary file, validate the generated JSON,
copy the previous valid file to:

```text
config/maps/backups/<mapId>/<mapId>_<yyyymmdd_hhmmss>_save.json
```

and keep the newest 50 backups. Generated backups and editor autosaves are
untracked.

### Editor settings and autosave

`config/mapeditor.json` owns editor-only presentation and interaction values and
hot reloads:

```json
{
  "title_scale": 0.42,
  "body_scale": 0.30,
  "row_scale": 0.28,
  "help_scale": 0.24,
  "outliner_width": 380.0,
  "outliner_top": 112.0,
  "outliner_bottom_padding": 32.0,
  "row_height": 26.0,
  "properties_height": 156.0,
  "scrollbar_width": 14.0,
  "scrollbar_inset": 6.0,
  "handle_length": 12.0,
  "handle_pick_pixels": 60.0,
  "handle_radius": 0.80,
  "handle_thickness": 0.48,
  "block_wire_alpha": 0.5,
  "focus_min_distance": 1.5,
  "focus_padding": 1.35,
  "camera_speed_multiplier": 1.0,
  "autosave_delay_ms": 400,
  "label_mode": "selected"
}
```

`label_mode` is `all`, `selected`, `hovered`, or `off`. Font scales are
`title_scale`, `body_scale`, `row_scale`, and `help_scale`; the last one now
sizes the small documentation-path line. The editor also exposes
`mapeditor_camspeed <multiplier>`, `mapeditor select <id>`,
`mapeditor select_kind <kind>`, `mapeditor set_position <x> <y> <z>`,
`mapeditor nudge <dx> <dy> <dz>`, `mapeditor autosave`,
`mapeditor rebuild_collision`, and the cart/route authoring commands.

Debounced autosave writes the active map JSON after an idle delay; it does not
create a backup. Ctrl+S is the explicit save and still creates a backup. The
JSON write is atomic and the server's map-config poll reads it.

### GLB object overrides

Loaded GLB nodes can be translated and persisted without editing the GLB:

```json
"glb_objects": [
  { "id": "node:12", "name": "Cube.6450", "position": [12.0, 4.0, -31.0] }
]
```

`id` is the loader's stable `node:<index>` id and `name` is diagnostic. The
client and dedicated server apply the translation to that node's vertex/triangle
range. Removing the override restores the original GLB translation; undo,
cancel, and reload use the same path.

GLB overrides persist position, rotation, and scale relative to the source
node. The implementation retains base vertex positions and applies a delta
transform without corrupting existing GLB files. Existing files without
overrides keep their original transform.

### GLB material assignment (future; data layer exists)

Map destruction is currently disabled by default; see
`docs/specs/destructible-world/destructible-world.md` section 72. This section
records the Map Editor work needed before it is re-enabled.

Destructible map materials must be authored without editing the source GLB in
Blender. The Map Editor extends the existing GLB override layer with material
and walkability assignment.

Current data layer:

- `MapGLBObject.materialName` exists.
- `MapGLBObjectOverride.material` exists and `config/maps/<mapId>.json`
  `glb_objects[].material` is parsed and applied.
- The editor does not yet expose material in its properties panel.
- The editor save path does not yet write `glb_objects[].material`.
- The editor does not yet classify or visually mark walkable floors/slopes.

Desired editor behavior:

- material selector for selected GLB nodes,
- multi-select apply from the outliner,
- persist `glb_objects[].material` through the same undo/autosave path as
  position edits,
- preserve material when a node is moved,
- "mark selected as walkable floor/slope/foundation" action,
- material/walkability colors (for example foundation green, concrete gray),
- bulk filters: horizontal, vertical, walkable surface, bottom-height range,
  size range, name contains, current material, spatial bounds,
- later: orthographic top/front/side views, marquee/box selection, user folders,
  and "select all similar".

Resolution order:

```text
per-node glb_objects[].material
    -> optional future material_rules
    -> destructible-world default heuristic
```

Floor and slope classification must reuse the shared walkable-slope rule
(`config/collision.json` `walkableSlopeDot`) so the editor and runtime agree on
what counts as walkable ground. Walkable floors and ramps default to
`foundation`; explicit per-node material wins.

The client and dedicated server resolve the same material from the same map
JSON. Removing an override restores the next resolution level.

Map destruction rules, material profiles, foundation values, and reset behavior
are owned by `docs/specs/destructible-world/destructible-world.md` sections 71
and 72.

### Authored blocks

The viewport editor authors static box blocks in the same map JSON:

```json
"blocks": [
  {
    "id": "block_1",
    "shape": "box",
    "position": [12.0, 4.0, -31.0],
    "size": [4.0, 4.0, 2.0],
    "rotationEuler": [0.0, 0.0, 15.0],
    "material": "",
    "enabled": true,
    "tags": ["blockout"]
  }
]
```

These are appended to the loaded GLB world as render geometry and collision
triangles. The GLB remains the base map. The dedicated server applies the same
blocks to its headless world so player and NPC collision/navigation see them.
Arbitrary baked GLB triangles are not individually editable in v1.

### Authored surface behavior — design intake, not implemented

The editor needs a future surface-properties slice for authored blocks and
supported loaded map objects. The requested controls are:

- **Step-up / climbable:** allow walking forward up very steep authored faces,
  including an 89-degree example. Whether the option can climb vertical or
  overhanging faces (90 degrees or greater), and whether it is per object, per
  face, or both, remains undecided.
- **Pass-through:** let selected authored objects permit actors or other
  gameplay objects through them. This is a gameplay-collision property and
  remains independent from visible alpha.
- **Visual alpha:** use `1.0` for fully opaque and `0.0` for fully transparent.
  This concerns rendered geometry/materials; it is independent from collision.

These are desired editor capabilities, not current runtime behavior. Existing
`block_wire_alpha` only controls editor wireframe presentation. Keep the global
movement step-up and slope rules in the movement spec as the default behavior;
define any per-surface override there and in the collision contract before
implementation. Client and server behavior must match. The related design
questions and initial acceptance cases are tracked in
[`open-gameplay-issues.md`](../open-gameplay-issues.md#deferred-design-work).

### Payload route authoring

The editor can author ordered route points and a cart origin in map JSON:

```json
"payload": {
  "cart_origin": { "position": [0, 0, 0], "yaw": 0.0 },
  "interaction_box": {
    "size": [3.0, 2.25, 1.5],
    "offset": [0, 0, 0],
    "rotationEuler": [0, 0, 0]
  },
  "route": [
    {
      "id": "route_1",
      "position": [0, 0, 0],
      "radius": 2.0,
      "order": 0,
      "waitTicks": 0,
      "enabled": true,
      "checkpoint": true,
      "final": false,
      "time_bonus_seconds": 0.0
    }
  ]
}
```

Route points are selectable and draggable, and their world label shows `CP`,
`FINAL`, `OFF`, radius, wait ticks, and time bonus. With a route point selected,
the terminal authors the remaining fields:

```text
mapeditor route_checkpoint <0|1>
mapeditor route_final <0|1>
mapeditor route_enabled <0|1>
mapeditor route_radius <meters>
mapeditor route_bonus <seconds>
mapeditor route_wait <ticks>
mapeditor route_move <up|down>
mapeditor route_validate
```

### Select and move the whole payload path

The easiest path-editing workflow is:

```text
mapeditor select_route
mapeditor nudge 5 0 0
```

`select_route` is an alias for `select_kind route`; both select every route
point and nothing else. With the whole route selected, drag the single
selection-center handle, or use `mapeditor nudge <dx> <dy> <dz>` /
`mapeditor set_position <x> <y> <z>` for exact movement. Ctrl+click individual
outliner rows to build a custom subset, then drag or nudge the same way.

Add and remove points:

```text
mapeditor add route [id]     append a route point at the camera-forward point
mapeditor duplicate          duplicate the selected route point(s)
mapeditor delete             delete the selected route point(s)
mapeditor route_move up      move a selected point earlier in the route
mapeditor route_move down    move a selected point later in the route
```

Adding a route point renumbers the route and keeps the JSON order field in sync.
Deleting a route point renumbers the remaining points. Both operations use the
same undo/autosave path as a drag.

### Direct JSON authoring

`config/maps/<map>.json` remains authoritative and is safe to edit directly.
The live workflow is:

1. Save pending editor changes, or leave the editor with a clean state.
2. Stop editing in-game so autosave cannot overwrite the external file.
3. Edit `payload.route[]` or `payload.cart_origin` in the map JSON.
4. Save the file.
5. Run `mapeditor reload` or let the map-config poll pick it up.
6. Run `mapeditor route_validate` and inspect the route in the editor.

If the editor has unsaved changes and the file changes externally, reload first.
Otherwise the next autosave can replace the external edit with the in-memory
editor state. Autosave writes without a backup; Ctrl+S is the explicit save and
writes a backup.

`route_validate` reports duplicate ids, too few points, a cart-origin/route-start
mismatch, long or steep segments, a missing final flag, zero checkpoint bonuses,
and tiny radii. Ctrl+S saves and re-runs the same validation.

`radius` is the cart's world-space arrival sphere: entering it triggers the
point/checkpoint. `waitTicks` pauses the cart for that many server ticks when
the point is first entered. The Payload cart runtime contract remains in
[`../gamemodes/payload.md`](../gamemodes/payload.md).

## Fast answer: add a spawn point

Open the in-game terminal while Zombie Tower 4 is loaded and run:

```text
entity_help
entity_visibility on
entity_add spawnpoint tower4_start
entity_save
```

`entity_add` places the entity five world units in front of the player camera.
The new spawn point is immediately present in memory. The debug marker is
visible after `entity_visibility on`. `entity_save` writes it to
`config/maps/zombietower4.json`.

To move it to the current camera placement:

```text
entity_move_here tower4_start
entity_save
```

To place it at an exact position:

```text
entity_set_position tower4_start 12.5 4.0 -31.0
entity_save
```

To inspect the running registry:

```text
entity_list
entity_info tower4_start
```

## Map editor command reference

Run `mapeditor help` in the game for the compact list.

| Command | Usage | Purpose |
|---|---|---|
| `mapeditor` | `mapeditor` | Toggle the viewport editor. |
| `mapeditor` | `mapeditor <0\|1\|on\|off>` | Leave or enter the editor. |
| `mapeditor` | `mapeditor status` | Print active, map, dirty, freeze, and selection count. |
| `mapeditor` | `mapeditor save` | Save the active map JSON with a backup. |
| `mapeditor` | `mapeditor reload` | Reload the active map JSON. |
| `mapeditor` | `mapeditor freeze <0\|1>` | Keep the editor camera but continue world simulation. |
| `mapeditor` | `mapeditor autosave` | Force the debounced no-backup map save. |
| `mapeditor` | `mapeditor rebuild_collision` | Flush a deferred collision rebuild. |
| `mapeditor` | `mapeditor focus` | Frame the current selection. |
| `mapeditor` | `mapeditor add entity <type> [id]` | Add an authored entity. |
| `mapeditor` | `mapeditor add block [id]` | Add a 1 m authored block. |
| `mapeditor` | `mapeditor add route [id]` | Append a payload route point. |
| `mapeditor` | `mapeditor add cart` | Add the payload cart origin. |
| `mapeditor` | `mapeditor select <id>` | Select the first object with that ID. |
| `mapeditor` | `mapeditor select_kind <entity\|block\|route\|cart\|glb\|all>` | Replace the selection with one object kind. |
| `mapeditor` | `mapeditor select_route` | Select every payload route point. |
| `mapeditor` | `mapeditor selectall` | Select all authored entities, blocks, routes, and GLB nodes. |
| `mapeditor` | `mapeditor set_position <x> <y> <z>` | Move the primary selection to an exact position and apply the delta to the rest. |
| `mapeditor` | `mapeditor nudge <dx> <dy> <dz>` | Move the whole selection by a delta. |
| `mapeditor` | `mapeditor route_checkpoint <0\|1>` | Set the checkpoint flag on selected route points. |
| `mapeditor` | `mapeditor route_final <0\|1>` | Set the final flag. |
| `mapeditor` | `mapeditor route_enabled <0\|1>` | Enable or disable selected route points. |
| `mapeditor` | `mapeditor route_radius <m>` | Set arrival radius. |
| `mapeditor` | `mapeditor route_bonus <se`c>` | Set checkpoint time bonus. |
| `mapeditor` | `mapeditor route_wait <ticks>` | Set arrival wait in 60 Hz ticks. |
| `mapeditor` | `mapeditor route_move <up\|down>` | Reorder selected route points. |
| `mapeditor` | `mapeditor route_validate` | Validate route ids, order, flags, distances, radii, and bonuses. |
| `mapeditor` | `mapeditor cart_origin_to_route_start` | Move the cart origin to the first enabled route point. |
| `mapeditor` | `mapeditor route_start_to_cart_origin` | Translate the whole route to the cart origin. |
| `mapeditor` | `mapeditor copy\|paste\|cut\|duplicate\|delete\|undo\|redo` | Clipboard and history actions. |
| `mapeditor_camspeed` | `mapeditor_camspeed <multiplier>` | Set camera speed relative to the configured default. |

`mapeditor selectall` does not select the cart origin; use `select_kind cart`
when the cart origin must move with the selection.

## Entity command reference

Run `entity_help` in the game for the compact in-game list.

| Command | Usage | Purpose |
|---|---|---|
| `entity_help` | `entity_help` | Print all Map Entity Editor commands. |
| `entity_add` | `entity_add <type> [id]` | Create an entity at the camera-forward placement. |
| `entity_list` | `entity_list` | List every entity in the active map registry. |
| `entity_info` | `entity_info [id]` | Inspect an entity; omitted ID uses the selected entity. |
| `entity_select` | `entity_select <id>` | Select an entity. |
| `entity_move_here` | `entity_move_here [id]` | Move an entity to the current camera-forward placement. |
| `entity_set_position` | `entity_set_position <id> <x> <y> <z>` | Set an exact world position. |
| `entity_set` | `entity_set <id> <property> <value>` | Change an authored property; `size` takes three values. |
| `entity_delete` | `entity_delete [id]` | Delete an entity from memory. |
| `entity_visibility` | `entity_visibility <on\|off>` | Local master switch for all debug visibility. Off by default. |
| `entity_visibility_actor_capsules` | `entity_visibility_actor_capsules <on\|off>` | Show actor-pair solver capsules through walls, with an accurate capsule body and hemispherical caps. |
| `entity_visibility_actor_hitboxes` | `entity_visibility_actor_hitboxes <on\|off>` | Show final body-part and held-weapon collision hitboxes through walls. |
| `entity_visibility_weapon_hitboxes` | `entity_visibility_weapon_hitboxes <on\|off>` | Show active weapon hitboxes through walls. |
| `entity_visibility_npc_positions` | `entity_visibility_npc_positions <on\|off>` | Show NPC position/navigation markers through walls. |
| `entity_visibility_map_objects` | `entity_visibility_map_objects <on\|off>` | Show authored map entities and constraints. |
| `entity_save` | `entity_save` | Write the current registry to the active map JSON. |
| `entity_reload` | `entity_reload` | Reload the active map JSON; invalid JSON keeps the last valid state. |

### Local viewer visibility

`entity_visibility 1|0` is the local viewer’s master switch. It starts off and
is not saved across restarts. The category commands start enabled, so turning
the master on shows every category until a category is turned off. Categories
are independent and may be toggled while the master is off; they take effect
when the master is on.

Visibility is presentation-only. It never mutates `entity.visible`, saves map
JSON, sends a packet, or changes another client’s view. Collision shapes are
drawn with depth testing disabled so the requested capsules and hitboxes are
visible through walls. `entity_set <id> visible <0|1>` remains the separate
authored-data control for one map entity.

### Collision debug shapes

The collision categories answer different questions and must be labeled:

- `entity_visibility_actor_capsules` shows the actor-pair solver shape from
  `config/actor-collision.json`. It is not the actor’s static-world hitbox.
- `entity_visibility_actor_hitboxes` shows the final body-part and held-weapon
  collision meshes used against static world geometry.
- `entity_visibility_weapon_hitboxes` shows active weapon contact shapes.
- `entity_visibility_npc_positions` shows NPC roots and navigation markers.

`drawCapsuleWire()` and `drawCapsuleApprox()` are legacy, separate
visualizations. They must be consolidated into one accurate capsule renderer
that draws the cylinder body and both hemispherical caps. A capsule debug draw
must show the complete shape the solver tests, not a cylinder approximation.
The actor-hitbox view must show final animated body/weapon shapes so a tall
monster's legs, arms, and held weapon can be compared directly with world
geometry.

### Entity types

`entity_add` accepts:

```text
monster_zone
checkpoint
pickup
damage_volume
boss_trigger
spawnpoint
```

Examples:

```text
entity_add spawnpoint tower4_start
entity_add checkpoint tower4_floor_02
entity_add pickup tower4_health_01
entity_add damage_volume tower4_lava_01
entity_add boss_trigger tower4_boss_door
entity_add monster_zone tower4_zone_a
```

IDs are stable authoring IDs. If omitted, one is generated, such as
`spawnpoint_1` or `monster_zone_1`.

### Editable properties

```text
entity_set tower4_zone_a radius 20
entity_set tower4_zone_a size 10 4 10
entity_set tower4_zone_a spawnCount 5
entity_set tower4_zone_a maxAlive 12
entity_set tower4_zone_a spawnCooldownTicks 600
entity_set tower4_zone_a monsterPool basic_zombie
entity_set tower4_zone_a oneShot true
entity_set tower4_zone_a enabled true
```

`spawnCooldownTicks` uses the fixed 60 Hz simulation tick; `600` ticks is
10 seconds. Use `entity_save` after property changes. Without it, changes
remain only in the current process.

## Complete Zombie Tower 4 example

```text
entity_visibility on
entity_add monster_zone tower4_zone_a
entity_set tower4_zone_a radius 20
entity_set tower4_zone_a spawnCount 5
entity_set tower4_zone_a maxAlive 12
entity_set tower4_zone_a spawnCooldownTicks 600
entity_set tower4_zone_a monsterPool basic_zombie
entity_set tower4_zone_a oneShot false
entity_save
entity_list
```

The saved entity is shaped like:

```json
{
  "id": "tower4_zone_a",
  "type": "monster_zone",
  // "position": [12.5, 4.0, -31.0],
  // "size": [1.0, 1.0, 1.0],
  "radius": 20.0,
  "enabled": true,
  "visible": true,
  "oneShot": false,
  "monsterPool": "basic_zombie",
  "spawnCount": 5,
  "maxAlive": 12,
  "spawnCooldownTicks": 600
}
```

## Editing JSON while the game is running

The live workflow is:

1. Load Zombie Tower 4.
2. Run `entity_visibility on`.
3. Create or adjust an entity with commands.
4. Run `entity_save` to write `config/maps/zombietower4.json`.
5. Edit that JSON externally and save it.
6. The client and dedicated server poll the active map config and reload a
   valid change without restarting. The server poll is bounded to at most
   once per 250 milliseconds; the client uses its normal config polling loop.
7. The debug marker updates from the newly loaded entity data.

Force a reload with:

```text
entity_reload
entity_list
```

Malformed JSON emits a reload-failure diagnostic and retains the last valid
entity state. It does not apply half of a broken edit.

The directions are explicit:

```text
entity command      -> in-memory registry immediately
entity_save         -> JSON file
map editor edit     -> in-memory registry + debounced autosave
Ctrl+S in editor    -> JSON file with a backup
JSON file edit      -> live registry after polling, or entity_reload/mapeditor reload
```

`entity_*` commands do not write JSON after every command; use `entity_save` when
the current in-game state should become the authored file. The map editor is
different: viewport edits mark the registry dirty and the map editor autosaves
without a backup after `autosave_delay_ms`. Use Ctrl+S when a backup is wanted.

When editing JSON externally while the map editor holds unsaved changes, save or
reload first. A later autosave can otherwise replace the external edit with the
in-memory editor state.

## Current gameplay scope

All six entity types can currently be authored, saved, reloaded, and shown as
debug geometry. `monster_zone` is the first type with authoritative gameplay:
when a live player enters its radius, the server can create a configured NPC
wave and apply its cooldown, maximum-alive, and one-shot rules.

`checkpoint`, `pickup`, `damage_volume`, and `boss_trigger` can currently be
authored, saved, reloaded, and shown as debug geometry, but their full gameplay
consumers are future slices. `spawnpoint` is different: the server already
consumes enabled authored spawnpoint entities in some gamemode-managed spawn
paths, with optional team spawn-group tag matching. That consumption is
incomplete and does not cover every spawn entry path.

## Map Editor interaction overhaul (2026-11-07)

- Viewport selection uses a click threshold: a press/release without 3-4 px
  movement selects (or Shift-toggles) without starting a transform. Selected
  gizmo handles take priority over objects underneath them: pressing a handle
  starts a transform of the current selection even when another object is under
  the cursor.
- Left-drag on empty viewport space is a selection box. Shift adds and Ctrl
  toggles. Dragging an object still moves it.
- F2 starts display-name editing for the selected outliner object. Stable IDs
  do not change. `name` is stored in map JSON; search matches both name and ID.
- The properties panel exposes editable position, rotation, and scale for
  blocks, chunk parts, entities, vehicles, connectors, spawn points, bomb
  sites, routes, and the payload cart where those values exist.
- Outliner scrollbars support thumb drag and track paging in addition to wheel
  scrolling.
- The toolbar/panel layout is defined in `config/gui/map-editor.json`; button
  rects and text scale come from that file rather than hardcoded positions.
- `config/mapeditor.json` defines per-category overlay alpha for entities,
  blocks, chunk parts, connectors, spawn points, GLB objects, and bomb sites.
- Right-clicking an outliner object opens a context menu with Add Attachment,
  Anchor, Unanchor, and Remove Attachment. Attachments are authored records with
  stable IDs, parent/child references, anchored state, mass, density, and
  material strength. Anchored children follow parent moves in the editor.
- Selecting a chunk spawn point shows its allowed actor class
  (`human`, `npc`, `any`), radius, owning chunk, and preview state.

Each interaction writes a bounded `events.jsonl` event:
`map-editor.pick`, `map-editor.click.action`, `map-editor.box_select`,
`map-editor.rename.apply`, `map-editor.transform.apply`,
`map-editor.scroll`/`ui.scroll.drag`, `map-editor.context_menu`,
`map-editor.attachment.added`, and `map-editor.spawn.inspect`.

## Live module boundary and editor evidence (2026-11-07)

Map editor behavior is owned by the reloadable `map-editor` module specified in
[`../hotreload/hotreload.md`](../hotreload/hotreload.md) section 5. The host keeps
the `MapConfigRegistry` document, dirty/saved revisions, JSON save/backup,
collision/geometry refresh, window/input, renderer/device lifetimes, and stable
object handles. The module receives versioned plain-data inputs and asks host
services to apply edits; no `MapEditor*`, registry reference, GLFW window,
camera, STL container, or module-owned pointer crosses the module ABI.

The first implemented module path handles property-panel position edits. A
successful edit emits `map-editor.module.position` from the module and
`map-editor.transform.apply` from the host, then the existing debounced
`map-editor.autosaved`. Reload emits `map-editor.reload.result`. Every record
identifies the module generation where applicable. Saving `config/maps/<map>.json`
externally and reloading still works as data; reload failure keeps the previous
valid document.

Authored blocks support per-face materials through `faces[6]`. Empty entries
fall back to `material`. The controlled map
`config/maps/hot_render_proof.json` provides a six-face box. Use
`worldrender audit_faces proof_box` to record each face's normal, winding,
material, submitted batch range, and culling expectation. The audit is
diagnostic evidence; it does not replace human visual review, and a face or
operation that was not reached is `NOT_COVERED`.

Map-editor panel, toolbar, outliner, properties, context menu, box selection,
row colors, and help presentation are defined in
`config/gui/map-editor.json`; `config/mapeditor.json` remains the behavior and
overlay-alpha owner. Successful module or shader hot reloads show a
dark-green/green notification with the full edited path and generation; failures
show a red notification with the failing path and reason. These notices are
client/editor presentation only.

The `map-editor` module now owns drag-delta projection and gizmo axis
hit-distance math. `mapeditor drag_probe` is a bounded diagnostic that records
`map-editor.drag-probe` with the computed delta, picked axis, and module
generation. Host code still polls input, mutates the document, records undo, and
refreshes collision/geometry. Selection command behavior for `select`,
`select_kind`, `select_route`, and `selectall` is parsed by the module and
applied through a host selection service; selection storage remains host-owned.
Clipboard, undo/redo, save/reload/autosave, focus, nudge, transform fields,
bomb-site radius, and rename command parsing also live in the module and call
host-owned document services. `mapeditor drag_probe` is diagnostics-only; real
mouse-drag acceptance remains separate.

### Cursor-space and click-priority diagnostics

Editor input now maps the raw GLFW cursor into the renderer scene space once and
uses that mapped cursor for box selection, outliner/UI hit tests, click
thresholds, and context-menu placement. Mode 6
(`BorderlessFullFrameStretched`, 1024×768 scene on a desktop-sized window) must
behave like windowed mode. `map-editor.cursor.map` records raw/window/framebuffer/
scene/UI sizes and the mapped cursor on mode change or at most once per second.
`map-editor.handle.pick` records cursor, object under cursor, handle axis,
selection count, and the chosen action on click. Selected gizmo handles take
priority over objects underneath them so a handle press reliably starts a
selection transform. Gizmo endpoint projection for interaction uses unclamped
screen projection so a long handle remains pickable and draggable even when its
far endpoint is off-screen. `map-editor.gizmo.hover` records hover-axis changes.

When the `map-editor` module is loaded, cursor mapping and click resolution are
requested from the module through `EVENT_EDITOR_INPUT` and
`EVENT_EDITOR_CLICK`. The module returns the mapped scene cursor and a click
action (`handle drag`, `select`, `toggle`, `click candidate`, or `box select`);
the host still performs picking and applies the action. Selection IDs are
serialized in the module state blob and restored on activation through host
selection services. `map-editor.state.export`/`map-editor.state.import` record
the selection count and blob size.

## Bomb-site zones

Bomb sites are authored map data owned by `MapConfigRegistry` and persisted in
`config/maps/<map>.json` as `bomb_sites`. They are not a second entity type.
The map editor can create, select, move, and delete sites:

- `mapeditor add bombsite [id] [radius]` creates a site at the editor camera
  look point and selects it.
- Sites appear in the outliner and respond to the shared select/nudge/
  set_position/set_radius/delete actions.
- The editor draws each site as a labeled circular usable area and highlights
  the selected site.
- `mapeditor save` persists the site list; invalid JSON keeps the last valid
  config.
- The terminal `site_debug` command remains available for `show`, `hide`,
  `select`, `move`, `print`, and `save`.

The current authored shape is:

```json
"bomb_sites": [
  { "id": "A", "position": [0, 0, 0], "radius": 4.0, "visible_debug": true }
]
```

When the local viewer enables Entity Visibility and the map-object category is
enabled, bomb-site zones are visible by default as labeled circular regions.
Their visibility does not require selecting a site or enabling a second
bomb-site-specific debug command. The master visibility switch remains off by
default; this requirement applies when the viewer turns it on.

Entering a site circle makes the bomb interaction available; it never plants
automatically. Planting and defusing require the mode's selected interaction
(hold or repeated taps) while the actor remains inside the site or interaction
range. The gamemode objective's `site_group` label is not a second lookup
authority.

## Open issue: one authored spawn point is not used by every spawn path

User-reported desired behavior: after placing a spawn point, it should be
usable by the next player or NPC spawn in the current Sandbox session. It
should also be saved so the same point is available after a restart.

Source review found three different paths today:

- Gamemode-managed respawn/map-change selection in
  `src/network/server-gamemode.cpp` reads enabled `MapConfigRegistry` spawnpoint
  entities and filters their `tag` against the team's `spawn_group`.
- Initial player join in `src/network/server-packets.cpp` selects from
  `HeadlessWorld::spawnPoints`, which are loaded from spawn nodes in the map
  GLB; it does not consult authored map-config spawnpoint entities.
- The `npc_spawn` terminal command in `src/terminal/npc-commands.cpp` chooses
  from the client/local `World::spawnPoints` through
  `src/game/spawn-utils.cpp`. In multiplayer it sends that chosen position in
  `SpawnNpcRequestPacket`, rather than asking the server to select an authored
  spawnpoint.

The intended design is one server-owned spawn-selection policy, specified in
[`gamemodes.md`](../gamemodes/gamemodes.md), used by initial player join,
respawn/map changes, and NPC spawn commands. It selects from the map's resolved
JSON spawnpoint list: imported GLB points with their JSON overrides plus
map-JSON-authored points. For a complete GLB-spawn manifest, disabled imported
points are excluded and the raw GLB list is not a fallback. Legacy maps without
a complete manifest may use raw GLB points for compatibility, then the
existing safe fallback. The server validates the selected position and applies
it through the existing authoritative player/NPC spawn lifecycle. Existing
checkpoint, explicit teleport, and mode-specific placement rules keep their
documented precedence.

`entity_add` / `entity_set_position` make the point available in the current
authoring session; `entity_save` persists it. A newly placed point affects the
next spawn, not actors already alive. For a remote server, the editor must send
an authorized edit request to the server; saving only the client's local map
JSON cannot change a different machine's spawn registry.

Acceptance must cover initial player join, player respawn, `npc_spawn`, NPC
wave/role spawns, team-tag filtering, disabled points, map-config reload,
complete GLB-spawn manifest with disabled raw nodes excluded, legacy-GLB
fallback for unsynchronized maps, safe-position rejection, and a remote
client/server edit.
This is a spec and implementation gap; runtime behavior was not reproduced in
this review.

## Desired feature: edit GLB spawn points through map JSON

**DECIDED direction:** A map's spawn nodes may originate inside its GLB, but
creators must be able to disable, move, or supplement those points through the
map's JSON and Entity Editor without exporting a new GLB. The Entity Editor's
map JSON is the editable override layer; the GLB remains the source geometry
and initial spawn-node source.

Provide an explicit import/synchronize action that reads every spawn node from
the selected map GLB and writes a complete spawnpoint manifest into
`config/maps/<active-map-id>.json`. This operation is explicit so loading a map
does not silently rewrite creator data. Each imported point records its stable
map-local ID, source GLB node identity, `enabled`, editable position and
orientation, and existing team/role/tag fields. Newly authored points are
marked as map-JSON points and have no GLB source identity. The manifest records
the source map asset identity/revision and whether all GLB spawn nodes were
successfully represented.

Reconcile rules:

1. On first import, create enabled JSON entries at the GLB spawn transforms.
2. On later imports of the same GLB identity, preserve all JSON edits. Add new
   GLB nodes with defaults; do not reset disabled flags or edited transforms.
3. If a previously referenced GLB node disappears, keep its JSON entry and
   mark it unresolved/orphaned with a diagnostic rather than deleting creator
   data silently.
4. A complete manifest is authoritative: the runtime selects only enabled,
   safe resolved JSON entries. A disabled imported point must never reappear
   through the raw-GLB fallback. Legacy maps without a complete manifest may
   continue using raw GLB points until synchronized.
5. `entity_set_position`, `entity_move_here`, enable/disable editing, save, and
   live reload update the JSON override and affect future server-selected
   spawns. They do not move actors already alive. The normal server-side safe
   spawn validation still applies.
6. To use one spawnpoint, disable the other entries; the standard selection
   policy then has only that eligible candidate. Tags/groups may further limit
   candidates by mode, team, or role.

Source identity should use a stable ID authored in GLB node metadata when
available. **OPEN:** the deterministic fallback for older GLBs without stable
node IDs; whether the GUI exposes synchronization, the import is invoked from
the asset pipeline, or both; and how a source-asset revision change is shown
to the creator before accepting reconciliation. The system must not silently
bind an old edit to a different spawn node because node ordering changed.

Illustrative map JSON entry shape (field names are a schema proposal; the
existing `MapConfigRegistry` parser must be inspected before implementation):

```json
{
  "id": "funworld3_spawn_01",
  "type": "spawnpoint",
  "source": "map_glb",
  "source_node_id": "spawn_01",
  "enabled": false,
  "position": [0.0, 0.0, 0.0],
  "rotation": [0.0, 0.0, 0.0]
}
```

Acceptance must show an imported eight-point GLB list in JSON, disable seven,
move the remaining point live, save/reload it, restart and rejoin using that
point, and verify the server does not fall back to any of the seven disabled
raw GLB points. Also verify a new JSON-authored spawnpoint, an unresolved GLB
source ID, map revision reconciliation, and remote server-authorized editing.

## Safe editing checklist

```text
entity_visibility on
entity_list
entity_select <id>
entity_info
entity_set_position <id> <x> <y> <z>
entity_save
entity_reload
entity_list
```

Keep IDs stable, edit only the active map file, and validate JSON before a
multiplayer test. Build success does not prove that the command, reload,
server activation, or visible marker was observed in a live session.

## Reusable Blender object library and assemblies

The editor should let a creator place objects from the shared runtime library
under `assets/objects/library/<asset-id>/`. Asset packaging and provenance are
defined by the [Asset Management](../../operations/asset-management/asset-management.md)
specification. A map stores an asset ID and instance settings; it does not
copy the mesh into map JSON.

For a placed object, the properties panel should support:

- position, rotation, and scale;
- static or dynamic physical behavior;
- collision enabled/disabled and the asset's supported collision choices;
- mass or material density using the shared physical-object rules;
- stable selection and an undoable transform/property edit.

Creators should be able to select multiple objects and connect them with a
shared physical constraint. A rigid welded attachment uses the shared
`Fixed` constraint. Connections have stable IDs and can be inspected, edited,
or removed from the editor. The editor must not implement its own physics or
attachment solver.

The map save stores asset references, per-instance physical overrides, and
constraint records. On reload, the editor reports a missing asset or
constraint reference and preserves the authored data for repair rather than
silently deleting it. Server-owned live map changes use the existing
authorized editor request path; writing a client's local JSON alone does not
modify a remote server's map.

This capability is a later editor slice. The current viewport's displayed
GLB scale/rotation values are not evidence that those overrides can already be
edited or saved. Acceptance requires placing an asset, editing its transform
and physical properties, attaching it to another object, saving/reloading,
and confirming the same assembly is used by the live server.

## Future workflow: live Blender-to-game map editing

Creators want to edit a selected map in Blender and see validated changes in
the game without manually repeating export, asset selection, and reload steps.
The intended workflow may watch the Blender source, the exported GLB, or both,
then request a safe map reload after a complete valid export. This is a deferred
workflow idea, not a current capability or implementation authorization.

Before implementation, define how Blender produces the game asset, how a
complete save/export is detected, how geometry and map data are validated, how
the game avoids loading a partial asset, how live reload errors are shown, and
how local edits reach an authorized remote server. Keep this workflow connected
to the in-game editor and shared asset-management rules.

## Vehicle placement and the vehicle builder (2026-11-03)

The map editor places vehicle instances. It does not author arbitrary vehicle
geometry as map blocks.

Map-authored vehicle data lives in the map JSON `vehicles` array:

```json
"vehicles": [
  {
    "id": "vehicle_1",
    "template": "car_sedan",
    "position": [12.0, 4.0, -31.0],
    "yaw": 0.0,
    "enabled": true
  }
]
```

The viewport editor can add, select, move, delete, and spawn these placements
through the shared selection, gizmo, undo, and save paths. A vehicle placement
is authored data; a spawned vehicle is a runtime object and is never serialized
as a second map entry.

The vehicle builder edits a reusable template in `config/vehicles/<id>.json`.
It is a later slice on the same editor tools, after the first Vehicle Arena
milestone:

- primitive parts (`box`, `slope`, `sphere`, `cylinder`),
- mass, density, and center of mass,
- wheel hub, radius, width, spin/steer/suspension axes,
- seats and named attachments.

Wheels stay on the analytic vehicle path and are edited as wheel records, not
ordinary body parts. The editor shows wheel hubs and dimensions so authors can
see what they are tuning. Arbitrary vertex, edge, or face editing is out of
scope.

The first editor slice exposes wheel editing through commands:

```text
mapeditor vehicle_wheel <index> hub <x> <y> <z>
mapeditor vehicle_wheel <index> radius <m>
mapeditor vehicle_wheel <index> width <m>
```

### Vehicle Arena map priority

The first Vehicle Arena milestone uses a stable, authored arena map with
authored kickoff positions, ball spawn, and goal volumes. Do not make live
map editing, connected modules, or procedural generation a dependency of the
first playable mode. After the authored arena passes multiplayer and human
playtesting acceptance, extend map editing for arena iteration and connected
modules; see `../procedural-infinite-world/procedural-infinite-world.md` for
the later procedural-world direction. Arena rules and acceptance are owned by
`../gamemodes/vehicle-arena.md`.

### Arena objects, boost pads, and curve authoring (2026-11-05)

The editor must author a complete playable arena without Blender. New authored
object kinds:

- `BallSpawn` with position and ball physics overrides,
- `GoalVolume` with team, center, half extents or radius, facing, and enabled,
- `KickoffPoint` with team, position, and yaw,
- `BoostPad` with kind (`small`/`big`), position, radius, recharge ticks, and
  enabled. Pad recharge is shown as a world-space timer.

Curves use cubic Bezier control points with editable tangent handles, matching a
Blender-style curve workflow. Commands add, move, delete, insert, and close
points and handles; edits use the shared undo/autosave path and are logged as
`mapeditor.curve.*` events. A curve stores radius, cross-section mode (`wall`,
`ribbon`, or `tube`), and segment count.

Curve and primitive geometry is sampled into the shared triangle render and
collision meshes. The first implementation is triangle-only: there is no
analytic quarter-sphere collider. Wheel raycasts may use the existing smooth
seam/vertex normals so dense tessellation does not feel faceted. Collision
triangle counts and validation are logged.

`mapeditor bake_glb` optionally writes `assets/maps/<mapId>.glb` from authored
geometry for tooling and sharing. `config/maps/<mapId>.json` remains
authoritative; baking never overwrites creator data automatically.

## World projects and collaborative live editing — 2026-11-05

The RPG editor extends the existing map/entity editor rather than creating a
second editing owner. Today the editor mutates the process-local
`MapConfigRegistry` and saves `config/maps/<mapId>.json`. That local path is not
the collaborative project/version system specified by
[`../world-projects/world-projects.md`](../world-projects/world-projects.md).
Do not treat editor-local JSON as a write to a remote host.

The creator project browser must open, fork, save, and select immutable world
versions. A public project is forkable; a private project remains private until
its owner changes it. Project versions include map data, chunk templates,
generation zones and rules, NPC placements and presets, interaction data,
world overrides, and pinned dependencies. Project and asset licenses remain
visible in the browser and attribution travels with every fork.

The shared editor runs against one authoritative host session. Clients submit
edit operations; the host validates and sequences them, then replicates accepted
changes to all editors. Each accepted edit has a revision/sequence and stable
operation identity. Clients detect gaps through acknowledgements/heartbeats,
request retained operations, and fall back to a host snapshot if needed. Merge
operations on independent properties; surface same-property conflicts for
author resolution. Each editor can undo their own last accepted operation;
the project owner can undo any operation. Undo appends a new inverse action.

The owner has all editor capabilities. The owner may grant or revoke named
capabilities for account IDs: geometry, chunks/generation, NPC authoring,
weapon overrides, interactions, undo, and publish. Validate each operation on
the host. The local client may preview its request but cannot save it as
authoritative before the host accepts it.

All clients keep rolling local recovery copies of the latest host-confirmed
state and their pending operations. A disconnected client may resume at the
last confirmed revision or continue as its own fork. The host saves the live
session as a recoverable draft/version at shutdown. Disconnects must not erase
confirmed edits.

### Chunks and infinite-generation zones

Creators can make reusable chunks/structures with explicit connection points
and compatibility tags such as doorway, corridor, or open edge. Validation
reports missing or incompatible required connections before publication.
Generation may apply to the whole world or only to authored zones. A zone stores
its seed, generator version, rule set, chunk/structure dependencies, and
boundary connections. Authors can edit a zone's generation rules from the
project browser without travelling to it, or while standing in the zone.

Clients may generate nearby geometry immediately from the host-approved seed
and generator version. The host remains authoritative for accepted generated
chunk identity and world mutations. A seed alone is insufficient if generator
code/data versions differ; mismatch requires the host's canonical chunk data
or a compatible generator package. Generation work must be queued/budgeted so
high movement speed cannot stall the fixed simulation tick.

Recursive rooms, fractals, portals, and non-Euclidean topology are future
extensions. Every generated location needs a stable world/zone/chunk/layer
identity so two clients can refer to the same recursive room and rejoin it.
Large-scale player-count and infinite-throughput claims require measured
performance evidence before acceptance.

### NPC, weapon, and interaction authoring

The editor places NPC spawns and edits reusable NPC presets, role/loadout,
movement/combat profile, appearance, animation, sounds, and world-specific
reward values. Editing a live NPC preset offers an explicit choice to apply to
existing NPCs or only future spawns. Existing actors retain identity; applying
changes occurs at a safe simulation boundary.

World weapon/NPC definitions inherit shared defaults and may pin or override
supported values in a world version. Editing an override must not silently
change other modes. NPC stats remain fixed across group sizes; more players
increase the number of attackers. NPC implementation continues to use the
shared player/NPC actor, movement, combat, animation, and damage owners.

World objects may declare a named shared interaction action, its prompt data,
range, and input mode. The initial input modes are `press` and `hold`; a hold
interaction also declares a tick duration and exposes progress. Press continues
to mean one activation on the F key-down edge. The shared action registry owns
the behavior; a map file cannot name arbitrary native code. The in-game editor
must let authors select these properties without editing raw JSON.

### Extensibility and live source workflow

Gameplay/editor presentation remains data-driven and hot-reloadable where the
existing GUI and animation specs require it. First specify the authoring
workflow and stable action/capability API; only then decide whether a Python
tool should author data or present editor controls. Do not embed Python
gameplay execution as a shortcut. Document sandboxed Lua as a future option,
including capability restrictions, server authority, resource quotas, and
deterministic failure behavior. Do not ship a script editor in the first
editor slice. C++ source inspection/forks are an advanced development path,
not executable content downloaded by joining a public world.

For native editor code, the target is one reloadable `map-editor` module that
owns editor-specific input interpretation, selection, editing tools, commands,
undo/redo policy, viewport/UI behavior, and editor mode policy. The module and
its first position-edit/save/reload proof are specified in
[`docs/specs/hotreload/hotreload.md`](../hotreload/hotreload.md), section 5.
`MapConfigRegistry`, the authored map/project document, file persistence,
window/input, renderer, geometry, and collision mechanisms remain host-owned
services. This describes the migration target; it does not claim the current
editor C++ source already reloads as a module.

### Infinite-world authoring quick start (2026-11-05)

Use the normal in-game editor and terminal surface. No separate tool is
required for the first loop:

1. Enter the editor with `mapeditor 1`.
2. Add built-in connector-aware chunk variants with `worldchunk defaults`.
   They are `chunk_straight`, `chunk_corner`, `chunk_cross`, and
   `chunk_deadend`, using the existing procedural room GLB.
3. To add your own primitive chunk:
   `worldchunk add <id>`
   `worldchunk part <id> floor floor 0 0 -0.25 10 10 0.5 floorv2`
   `worldchunk save <id>`
4. Add connection points to a chunk:
   `worldconnector add <chunkId> <connectorId> <side> <orientation> <x> <y> <z> <role> [tags...]`
   Sides are `east`, `west`, `north`, `south`, `up`, `down`; orientation
   describes the opening type, for example `doorway`. Empty tags are
   unconstrained. Connect or preview matches with:
   `worldconnector connect <chunkA> <connA> <chunkB> <connB>`
   `worldconnector preview <chunk> <connector>`
5. Create a generation zone:
   `worldzone add <id> <seed> <generatorVersion> <minX minY minZ> <maxX maxY maxZ> [chunkIds...]`
   If chunk IDs are omitted, the zone uses every authored chunk.
6. Verify deterministic identity:
   `worldzone hash <seed> <generatorVersion> <dependencyIdentity> <chunkX> <chunkZ>`
   The same inputs must produce the same hash; changing the generator version
   or dependencies must change it.
7. Walk into the zone. The client streams chunks asynchronously around the
   player and commits a bounded number per frame. The journal reports
   `world-stream.template.loaded`, `world-stream.chunk.applied`,
   `world-stream.commit`, and `world-stream.evict`.

The generator chooses chunk variants deterministically from
`seed + generatorVersion + dependencies + chunk coordinate`, then prefers
variants whose connectors match already-committed neighbors. Missing or
incompatible connections are reported rather than silently creating an
impassable result.

To persist the authored world, use `worldproject save` or the normal map
editor save path. Authored chunks, connectors, zones, NPC presets, weapon
overrides, and interaction definitions are part of the map/project data.

### Authoring acceptance

The initial collaborative editor slice must show two clients connected to one
host. One edits a block, NPC placement/preset, interaction mode, and chunk or
zone rule. Both clients must render the host-accepted values and report the
same revision. Force a sequence gap and verify replay, then exceed retained
history and verify snapshot recovery. Verify unauthorized edits are rejected,
same-property conflicts remain visible, own-edit undo works, and each process
recovers its last confirmed state after disconnect. These are runtime and
human-visible acceptance requirements; a build or local JSON save alone does
not satisfy them.

## Live chunk integrity, world modes, and meters snapping (2026-11-19)

### Shared authored surface

`blocks[]` and `chunk.parts[]` use the same authored surface fields:

```json
{
  "shape": "box|sphere|cylinder|cone|ramp|ladder",
  "material": "floorv2",
  "material_preset": "wood",
  "color": [1, 1, 1, 1],
  "opacity": 1.0,
  "collision": true,
  "anchored": true,
  "uv_scale": [1, 1]
}
```

Sizes, positions, rotations, radii, and velocities are real-world meters;
mass is kilograms. Typed numeric fields are exact; snapping applies to
dragging, placement, and nudging unless the author explicitly snaps a typed
value.

### Chunk placement and visibility

`AuthoredChunk` gains `origin` (meters), `yaw` (degrees), and `visible`. In
static/mixed modes every enabled chunk is rendered at its origin, including
empty chunks, which are represented by an origin/bounds marker. Procedural
generation treats chunks as templates and ignores `origin` unless the chunk is
the explicit static spawn hub. Chunk roots and parts are deletable with Delete,
X, or Ctrl+X; deletion updates the map JSON, render geometry, collision, and
autosave revision. Disabled chunks remain visible in the outliner with a
`disabled` marker so they can be repaired or deleted.

### World modes

`world_mode` is `static`, `procedural`, or `mixed`:

- `static`: authored blocks and placed chunks only.
- `procedural`: generated chunks from enabled generation zones; a minimal
  static spawn hub is permitted.
- `mixed`: authored static geometry plus generated zones.

A procedural/mixed project map opts into world streaming even through a generic
local/sandbox mode. Static maps never enable streamed chunk collision. Switching
projects/maps live autosaves the current document, reloads the target world, and
re-enters the editor in the same process.

### Snapping and grid

`config/mapeditor.json` owns `snap_enabled`, `snap_increment_m` (default 1.0),
`grid_visible`, `grid_spacing_m`, `grid_extent_m`, and `grid_major_every`.
Increments are meters (1.0, 0.1, 0.01, ...). The grid is a live world-space
overlay drawn at the snap spacing; major lines are drawn every
`grid_major_every` minor lines.

### Runtime event evidence

All success records are emitted after the operation applied. Existing events
are extended rather than duplicated.

| Event | Required fields | Proves |
|---|---|---|
| `map-editor.scene.applied` | map_id, project_id, block_count, chunk_count, rendered_block_count, rendered_chunk_count, empty_chunk_count, hidden_count, render_revision, collision_triangles, revision, result | every authored block/chunk reached the renderer; empty chunks are represented |
| `map-editor.goal_volume.applied` | map_id, goal_id, team, center, half_extents, facing, enabled, revision, render_revision, result | the authored Vehicle Arena scoring volume is visible and its overlay matches the goal record |
| `map-editor.object.deleted` | map_id, project_id, kind, id, chunk_id, part_count, connector_count, spawn_count, revision, saved_revision, result | Delete/X/Ctrl+X removed the selected chunk/part/block and persisted |
| `map-editor.chunk.visibility.applied` | map_id, project_id, kind, id, visible, revision, result | visibility applied |
| `map-editor.chunk.placement.applied` | map_id, chunk_id, origin_m, yaw_deg, bounds_min_m, bounds_max_m, render_revision, collision_triangles, result | chunk placed/rendered |
| `map-editor.surface.applied` | map_id, project_id, kind, id, chunk_id, material, material_preset, color_rgba, opacity, collision, anchored, shape, size_m, render_revision, revision, result | shared fields applied to a block or chunk part |
| `map-editor.entity.transform.applied` | kind, id, before, after, field, source, snap_enabled, snap_increment_m, render_revision, collision_triangles, revision, result | live transform reached viewport and collision |
| `map-editor.snap.applied` | enabled, increment_m, grid_visible, source, revision | snap/grid state applied |
| `map-editor.grid.applied` | enabled, spacing_m, extent_m, major_every, render_revision, result | world grid drawn |
| `map-editor.project.mode.applied` | project_id, map_id, mode, generate_whole_world, zone_count, revision, result | static/procedural/mixed applied |
| `map-authored-geometry.applied` | map, world_mode, block_count, applied_count, chunk_count, chunk_part_count, render_vertices, collision_triangles, render_revision | static geometry and placed chunks reached client/server worlds |
| `world-stream.profile` | existing fields + project_revision, map_mode | procedural profile loaded |
| `world-stream.chunk.applied` | existing fields + project_revision, authored, generation_ms, render_state, collision_state | generated chunk became visible/collidable |
| `world-stream.collision.sync` | existing fields + project_revision, npc_collision_ready | collision follows streaming |

Acceptance assertions:

1. Delete a chunk root and assert `map-editor.object.deleted` with
   `kind:"chunk"`, then a decreased `rendered_chunk_count` and a saved JSON
   without the chunk id.
2. Assert `rendered_block_count == block_count` and
   `rendered_chunk_count == chunk_count` for a static project.
3. Assert `map-editor.surface.applied` for one block and one chunk part with the
   same fields, then a live transform event with the expected meter values.
4. Assert `map-editor.snap.applied` with `increment_m:0.1`, then transform
   after-values that are multiples of 0.1, plus `map-editor.grid.applied`.
5. Assert `map-editor.project.mode.applied mode:"static"` and no
   `world-stream.chunk.applied` records during Play Test.
6. Assert `map-editor.project.mode.applied mode:"procedural"`, then at least
   one `world-stream.profile` and multiple `world-stream.chunk.applied` records
   with `authored:false`, increasing cell coverage after travel, and
   `world-stream.collision.sync`.
7. Save, reload, and assert the same chunk origins, visibility, surface fields,
   and mode in `map.json`.

Spec-only for now: per-tick `block_tracks` animation and physical unanchored
blocks. Lua remains deferred; data-driven area effects are the planned path for
per-client area lighting.

## Survive the Disasters arena authoring — 2026-12-03

The arena and movement specs add authoring fields that the editor must expose.
These are gameplay properties, not render-only values. Client and server must
save and resolve the same values.

### Per-surface movement

Authored blocks and chunk parts gain:

```json
{
  "movement_surface": "default",
  "movement_faces": {
    "+X": "default",
    "-X": "default",
    "+Y": "flat",
    "-Y": "default",
    "+Z": "default",
    "-Z": "default"
  }
}
```

Values: `default`, `flat`, `ramp`, `climbable`, `wall`.

Editor requirements:

- block-level default;
- per-face override for box blocks and supported parts;
- visible overlay/color for `flat`, `ramp`, `climbable`, `wall`;
- one-click "make this face flat";
- persist through the normal undo/autosave path;
- warn when a face is visually vertical but authored `flat`.

Ownership and semantics: `docs/specs/movement/surface-traversal.md`.

### Ladders and water

The editor must author:

- ladder volumes (`shape: "ladder"` or a ladder entity with bounds);
- water volumes with a surface height and profile;
- the same values on client and server.

Ladder and swim behavior is defined by `docs/specs/movement/ladders.md` and
`docs/specs/movement/swimming.md`; the editor only authors the data and visuals.

### Reset groups and shop pads

Authored blocks/entities may carry:

```json
{
  "reset_group": "house_group",
  "interaction_id": "shop_pad_skateboard"
}
```

Editor requirements:

- choose/create a reset group;
- assign selected blocks/entities to it;
- preview which group a selected object belongs to;
- place a shop pad from the interaction template;
- link the pad to a tool id and point threshold;
- save through the map JSON.

Reset semantics and shop behavior are owned by
`docs/specs/gamemodes/survive-arena.md`. The editor must not implement a second
reset or purchase path.

### Map bounds and regions

Add authoring for:

- `arena_center`;
- `arena_bounds`;
- `hazard_bounds`;
- `safe_zone`;
- `shop_floor`;
- `house_group`;
- `spawn_group` with 10 points.

The mode reads these ids; it must not hardcode world coordinates.

### Events

| Event | Required fields | Proves |
|---|---|---|
| `map-editor.movement_surface.applied` | map_id, kind, id, face, value, revision, result | per-face value reached the map |
| `map-editor.reset_group.assigned` | map_id, group, ids, revision, result | reset membership saved |
| `map-editor.shop_pad.created` | map_id, pad, tool, required_points, revision, result | shop pad authored |
| `map-editor.arena_region.applied` | map_id, region, bounds, revision, result | mode region available |

Acceptance: save/reload preserves every surface value, reset group, shop pad
link, and region; a malformed value is rejected with the exact block/face and is
not silently converted.

### Weld and anchored block authoring

For destruction mode `2`, the editor must expose:

- `anchored` (default true);
- `weld_group`;
- `break_threshold_n`;
- `mass_kg`;
- `block_damage`;
- weld creation between two selected blocks;
- weld break threshold and reset flag;
- a visible graph/overlay of welds;
- a warning when a block is in a reset group but not in the weld graph.

The runtime semantics are owned by
`docs/specs/destructible-world/weldable-block-structures.md`. The editor only
authors the graph and values.

### Events for welds

| Event | Required fields | Proves |
|---|---|---|
| `map-editor.weld.created` | map_id, weld, a, b, threshold, revision, result | weld saved |
| `map-editor.weld.removed` | map_id, weld, revision, result | weld removed |
| `map-editor.anchored.applied` | map_id, block, anchored, revision, result | anchor state saved |

Acceptance: a saved weld graph reloads with the same endpoints/thresholds, and a
malformed weld is rejected with both block ids.

## General map-object transform gizmos and live preview (2026-12-07)

### R-MAP-EDITOR-TRANSFORM-01 — Transform preview matches saved map data

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | authored map objects in Map Editor | `entity-editor`; `src/mapeditor/map-editor.cpp` | - | 2026-12-07 |

Every supported selected map object exposes move, rotate, and scale through
viewport gizmos and numeric fields. A gesture previews immediately, commits as
one undoable revision, and updates the same project data used by Save and
Playtest. Renderer and collision owners consume that revision; the editor does
not maintain a parallel transform.

Numbers: gizmo dimensions and pick distance use `config/mapeditor.json`;
collision and physics remain fixed at 60 Hz under `R-PERF-CLIENT-240-01` and
`R-NPC-SERVER-60HZ-01` budgets.

Good events: `map-editor.transform.committed` and
`map-editor.scene.applied` identify the committed transform and rendered
revision. Bad event: `map-editor.transform.rejected` identifies the attempted
gesture and reason; the last valid document and collision remain active.

Falsifier: a listed object cannot rotate/scale, its transform is lost on
save/reopen, or Playtest renders/collides using a different revision.

The existing `1` Select / `2` Move / `3` Scale / `4` Rotate animation-editor
controls do not satisfy general world-object authoring. The viewport Map Editor
must provide the same clear transform modes for selected authored map objects:
blocks, entities, chunk parts, connectors where transforms are meaningful, GLB
node overrides, and placed creator objects such as weapon pickups. The active
mode is visible in the toolbar and has a direct keyboard shortcut. Use the
following exact shortcuts while the main Map Editor owns input:

| Key | Tool | Visible viewport behavior |
|---|---|---|
| `1` | Select | Show the selection cursor only. Clicking selects an object; dragging on empty viewport space draws a selection box. No transform handles are shown. |
| `2` | Move | Show move axis/plane handles only. |
| `3` | Scale | Show scale handles only. |
| `4` | Rotate | Show rotation rings only. |

The toolbar and keyboard select the same single active mode. Switching modes
never commits a transform. Numeric shortcuts are consumed only while the Map
Editor owns focus and no text field, terminal, chat, or other focused control
owns the key; typing a `1` through `4` into a field must remain text input.
When the Animation Editor owns focus, its animation-preview controls retain
their own focus-scoped behavior and do not change the main Map Editor tool.

Move shows axis and plane handles; Scale shows positive axis handles and
non-zero bounded dimensions; Rotate shows three independently pickable axis
rings. The properties panel exposes numeric position, rotation, and scale for
precise entry. A transform gesture is one undoable operation. Multi-selection
uses the visible selection center as pivot; rotation and scale use the active
world/local orientation shown in the gizmo. Save/reload preserves every value.
GLB node overrides store position, rotation, and scale relative to the source
node, so existing GLBs without overrides retain their authored transforms.

During a drag, render preview follows input on the next available render frame.
Gameplay collision and damage remain on the fixed 60 Hz path. Small affected
collision regions update incrementally; expensive map-wide collision rebuilds
are queued until the gesture ends, with a visible rebuilding state and the last
valid collision data retained until replacement is ready. Cancel/undo restores
the previous document and preview. This reuses the existing selection,
transform, undo, scene-apply, and collision owners; it must not add a second
transform or collision implementation.

Good event: `map-editor.transform.committed` once per completed gesture with
`map_id`, `project_id`, `gesture_id`, `kind`, `id`, `transform_mode`,
`from_transform`, `to_transform`, `revision`, `preview_updates`,
`collision_update_ms`, and `result`. `map-editor.scene.applied` continues to
prove that authored data reached the renderer. Bad event:
`map-editor.transform.rejected` includes `map_id`, `gesture_id`, `kind`, `id`,
`reason`, and `active_revision`; a rejected gesture changes neither the map nor
the preview.

Acceptance: for a block, GLB node, and placed weapon pickup, press `1`, `2`, `3`,
and `4` in the main Map Editor and observe exactly the corresponding tool and
only its handles; verify `1` click/box selection and verify typing those digits
in a focused text field does not switch tools. Move, rotate, and scale in the
viewport; observe the preview before releasing the mouse; undo and redo; save,
reload, and reopen; then start play mode and verify visible geometry and
collision match the saved transform. Measure drag frame-time distributions and
collision refresh time on the pinned run. A render preview or successful save
alone does not prove collision or runtime behavior.

Decision log (2026-12-07, user context `ctx-f83b660f8d0a`, issue
`issue-5534074d9309`): make general map-object move/rotate/scale gizmos and
frame-live preview a first-class authoring contract. Rationale: the current
editor exposes transform values and move/resize paths, but display-only
rotation/scale and animation-only gizmos do not let a creator fully build and
place weapons in a map. Keep simulation and collision ownership unchanged.
Falsifier: any listed object cannot rotate/scale, fails save/reopen, or renders
the new transform while retaining old collision after play begins.

Decision log (2026-12-08, user context `ctx-721ac60459c0`, issue
`issue-848a5ba01470`): bind main Map Editor keys `1`/`2`/`3`/`4` to Select,
Move, Scale, and Rotate respectively, showing only the selected tool's handles.
Keep the shortcuts focus-scoped so fields still receive digits and the
Animation Editor retains its own controls. Rationale: source had the numbered
toolbar and key handler only inside the animation-editor-open branch; general
map-object transforms had no corresponding numeric mode selector. The previous
spec required direct shortcuts but did not record these exact bindings.

Decision log (2026-12-08, user context `ctx-acaa88771f13`, issue
`issue-76c1a6c2ff82`): expose Vehicle Arena goal scoring volumes as selectable
Map Editor overlays and allow their authored team, center, dimensions, facing,
and enabled state to be edited and saved. The overlay and server scoring use
the same goal record; it is not a second collision or rendering authority.
`map-editor.goal_volume.applied` proves the overlay reached the editor scene;
`map-editor.transform.committed` with `kind=goal_volume` proves the edit;
save/reopen must preserve the goal fields exactly, and `arena.goal.detected`
continues to prove scoring. A missing/stale overlay or differing saved/scoring
values fails. This is an authoring requirement; runtime support is not yet
verified.

## Precision authoring, reusable object rules, and runtime insertion — 2026-12-14

The unified world/Map Editor supports creating a project from an empty world
and editing an existing mode's map, authored objects, and placed assets while
viewing the complete loaded world. The viewport provides an XYZ view gizmo;
selecting an axis frames that axis, and a direct toggle switches orthographic
and perspective projection. A visible world grid has editable spacing, color,
and transparency. Numeric transforms accept finite values down to 0.000001
world units where the owning geometry/physics representation can retain them;
the UI reports quantization and never claims precision the runtime cannot
preserve. Articulated meshes support hierarchy-aware picking.

Authored interactions bind to stable object IDs and reusable tags/components,
not object names or scene paths. A reusable rule may select an explicit stable
ID or a tag and dispatch to the existing interaction/action owner. Object
instance state is keyed by stable ID, so opening `kingdom-1-gate` cannot open
other doors that share the `door` tag. Validation rejects duplicate IDs and
ambiguous references before activation. Tags classify objects; they do not
replace per-instance identity or server-authoritative permission checks.

While play is active, an authorized creator can insert a primitive or authored
object into the current revision. An unanchored object enters the existing
server physics world and falls under its normal simulation. If its material and
the contacted structure have destruction enabled, the existing destructible
world owner decides whether the impact dents, fractures, or passes through;
the editor does not create a second damage or collision solver.

Good events: `map-editor.view.changed` records projection/axis/grid settings;
`map-editor.selection.changed` records selected stable ID and hierarchy;
`map-editor.object.spawned` records ID, revision, anchored state, and physics
handoff; `map-editor.rule.target.resolved` records exact ID/tag matches.
Bad events include duplicate/unstable IDs, rule resolution by display name or
path, unsupported transform precision, or a spawned body missing from
authoritative physics. Acceptance uses two same-tag kingdom doors and proves
only the referenced instance opens; drops a block onto a destructible test roof
and verifies existing impact/destruction events; saves and reopens exact IDs
and transforms.

Decision log (2026-12-14, issue `issue-495b31431059`): extend the unified
authoring contract with precision viewport navigation, stable ID/tag object
rules, and insertion into the running world. Rationale: creators must author
and inspect the actual world while it runs, while IDs preserve independent
object state and existing runtime owners remain authoritative. Falsifier: two
objects sharing a tag share state, a saved selection changes identity, the
editor claims precision lost by the runtime, or a live-spawned body is absent
from authoritative physics.

## Canonical Map Editor requirements ledger — 2026-12-18

This section is the single authoritative consolidation of the owner-approved
map editor requirements. It preserves every earlier requirement and decision
log in this document; it does not supersede `R-MAP-EDITOR-TRANSFORM-01` or the
existing precision/authoring rules. Related owners remain authoritative for
their own details: world persistence `docs/specs/world-projects/world-projects.md`,
material/texture model `docs/specs/creators/model-and-texture-editor.md` and
`docs/specs/creators/materials-and-surface-sounds.md`, shared GUI
`docs/specs/gui/guiv2.md`, animation `docs/specs/animations/animation-editor.md`,
actors `docs/specs/actor-presets/actor-presets.md`, and Lua
`docs/specs/mods/luau-scripting.md` / `docs/specs/mods/luau-api-reference.md`.

Owner-confirmed interaction decisions: holding **Shift** inverts the current
snap state for the active gesture (snap on becomes free; snap off becomes
snapped). **Alt+click** selects an individual child of a grouped Model without
ungrouping; Ctrl+click remains additive multi-selection.

Evidence scope is intentionally separate: generation 1372's
`docs/evidence/map-gizmo/*` is automated Gate 1 evidence (77/77) with human
visual Gate 2 failure; generation 1381's
`docs/evidence/human-usability-20261218.md` is a separate human-usability proof.
Neither establishes completion or human acceptance of the requirements below.

| ID | Approved requirement | Specified | Implemented | Runtime verified | Visually verified | Human accepted | Deferred | Blocking dependency |
|---|---|---|---|---|---|---|---|---|
| `R-MAP-EDITOR-TRANSFORM-01` | Existing transform preview/commit/undo/save contract remains in force | yes | partial | gen1372 77/77 Gate 1 | no (Gate 2 failed) | no | no | Gate 2 corrections |
| `R-MAP-EDITOR-CAMERA-01` | WASD moves editor camera regardless of RMB except GUI text focus; RMB orients; RMB+wheel adjusts speed; wheel zooms toward cursor; `F` frames one or multiple selected objects | yes | partial | older gizmo only | no | no | no | pointer-over-UI and live pixel checks |
| `R-MAP-EDITOR-PART-PLACEMENT-01` | Adding a Part casts a camera ray and places on an appropriate surface; if no valid hit, position = camera position + normalized camera front * 10 m | yes | no | no | no | no | no | placement raycast owner |
| `R-MAP-EDITOR-SELECTION-01` | Ctrl+G groups selected objects into a Model with a selectable PrimaryPart; click on a member selects whole Model; Alt+click selects child without ungrouping; Folder child click selects only that child; rectangle selection includes partial intersections; paste offsets and selects pasted objects | yes | partial | paste selection code only | no | no | no | durable Model hierarchy |
| `R-MAP-EDITOR-EXPLORER-01` | Hierarchical folders/objects, drag-drop reparenting preserving references/world transforms, rename, Ctrl+click, Shift+click range, search, context menus, Add Object, visibility, lock | yes | partial | old outliner multi/range/search only | no | no | no | Model hierarchy, folder/lock persistence |
| `R-MAP-EDITOR-GIZMO-01` | `1/2/3/4`; global/local toggle; screen-constant and world-size modes; live numeric rotation feedback; recognizable rings/active-axis highlight; shared selection-center and individual rotation pivots; visible snap controls; eligible snap priority vertex > grid > surface; Shift inverts snapping | yes | partial | gen1372 automated only | no (flipped handles/missing cursor/invisible rings reported) | no | no | pivot/size-mode work and visual Gate 2 |
| `R-MAP-EDITOR-NUMERIC-01` | Shared numerical property widget: typing, paste, drag, wheel, expressions (`100/3`, `5*10`), Enter/blur commit, Escape cancel, invalid feedback, undo/redo, mixed values applied to all compatible selected objects | yes | no | no | no | no | no | shared GUI widget owner |
| `R-MAP-EDITOR-APPEARANCE-01` | Part base appearance: solid RGB 0–255, visibility, object opacity | yes | partial | old surface events only | no | no | no | block/GLB visibility and inspector completion |
| `R-MAP-EDITOR-TEXTURE-01` | Texture asset picker with thumbnails/search/sort/zoom; texture alpha; UV scale U/V, offset U/V, rotation, repetition | yes | partial | block UV scale only | no | no | no | texture picker upgrade and renderer uniforms |
| `R-MAP-EDITOR-MATERIAL-01` | Material preset, overlay, alpha, UV properties, supported physical/audio associations | yes | partial | material string/preset only | no | no | no | material registry appearance data |
| `R-MAP-EDITOR-FACES-01` | Dedicated face tool (click, Ctrl+click multi-face, All Faces) with per-face texture/material/UV | yes | partial | face materials/serialization only | no | no | no | face selection UI and per-face renderer |
| `R-MAP-EDITOR-LAYERS-01` | Reorderable appearance layers where creator controls whether texture/material overlay appears above another layer; shared asset references/property infrastructure | yes | no | no | no | no | no | material layer model |
| `R-MAP-EDITOR-COMPOSITE-01` | Texture alpha 0 reveals solid color; 1 respects texture alpha; texture alpha independent of object opacity; material alpha independent; UV live-updates; new geometry visible neutral | yes | partial | opacity/tint uniforms only | no | no | no | shader/material compositing contract |
| `R-MAP-EDITOR-UV-TOOL-01` | Numerical/slider and direct surface visual UV move/stretch/rotate; no general vertex/mesh modeling | yes | no | no | no | no | no | UV geometry investigation and renderer mapping |
| `R-MAP-EDITOR-STARTER-01` | Starter geometry (including `arena1_base_floor`) is editable/deletable; visibility effective; unsupported controls hidden; new geometry neutral | yes | partial | root cause: GLB override delete/visibility path and block visibility gap | no | no | no | complete override inspect/edit workflow |
| `R-MAP-EDITOR-GUI-JSON-01` | GUI layouts editable JSON: position, size, anchoring, visibility, resizing, collapsing, persistence; includes music player; personal config separate from project layout | yes | partial | global layout/tokens exist | no | no | no | full window manager config/persistence |
| `R-MAP-EDITOR-SIM-01` | One continuously editable authoritative world; Play advances simulation, Pause freezes movement while chat/file exchange/edits continue; authored edits in either state save and apply to the same world without mandatory Stop/Play; undo and explicit snapshots/rollback; freeze-selected and runtime resets preserve authored edits | yes | partial | freeze flag/ping only | no | no | no | runtime reset/lifecycle ownership; precise transient-state persistence open |
| `R-MAP-EDITOR-VERIFY-01` | Requirement-specific scenarios; rendered pixels/geometry not config only; before/during/after frames; deliberate failure mutations; persistence, replication, undo/redo; minimum appearance matrix in verification section | yes | partial | gen1372/1381 separate proofs only | no | no | no | appearance/UV/hierarchy scenarios |

Prioritized implementation order remains: A specification reconciliation;
B Gate 2 gizmo corrections; C shared numeric widget; D Part appearance
inspector/compositing; E visual UV/face tool; F hierarchy/pivots/grouping;
G actor/animation integration. Each slice must ship with independent runtime
and mutation evidence and must not mark human acceptance automatically.

Decision log (2026-12-18, issue `issue-848a5ba01470`, source reference
`chatgpt-3d-editor-audit-20-answers-20261218`): the owner's twenty answers
are recorded in [3D editor owner decisions](../creator-tools/3d-editor-owner-decisions-2026-12-18.md).
This explicitly replaces nearest-surface fallback with 10 m forward placement
on a miss, confirms Model/Folder selection, two rotation pivots, vertex/grid/
surface priority and continuous Play/Pause authoring. Cross-owner identity,
property, physics, script, timeline, inventory and collaboration decisions are
also recorded there; open choices are not approved technical mechanisms.
Rationale: one living project and shared reusable systems rather than editor
copies and duplicated data paths. Falsifiers and proposed event/proof cases
are in the linked record; no new runtime acceptance is claimed.

### R-NPC-TEMPLATE-UPDATE-01 — Authored NPC templates and update modes (2026-12-19)

- Owner: `MapConfigRegistry` `NpcPreset` (map document), `npc_template`
  command (`src/mapeditor/world-edit-commands.cpp`), `api_actor_spawn`
  (`src/luau/luau-script-host.cpp`), and `syncAuthoredNpcTemplates`
  (`src/network/server-npcs.cpp`).
- Authored data: an `npc_presets[]` entry owns `id`, `role_id`,
  `movement_profile`, `weapon_set`, `appearance`, `animation`, rewards, tags,
  `enabled`, `revision`, and `update_mode` (`existing` or `future`). The
  default is `future`: existing instances stay pinned to the revision they
  were spawned with. Every accepted template change increments `revision`.
- Spawn binding: `mimita.actor.spawn({template="<id>", ...})` resolves the
  authored template (role_id fallback, appearance/movement defaults), binds the
  live actor to the template id/revision, and emits `npc.template.spawned`
  plus the template fields on `luau.actor.spawn`. Distinct actors remain
  distinct instance IDs while sharing the template ID.
- Good events: `npc.template.created`, `npc.template.updated` (before/after
  revision, mode), `npc.template.spawned` (actor, template, revision),
  `npc.template.applied` for `existing` mode updates on live actors with
  unchanged actor IDs; no `process.crash`.
- Bad events: template edit silently mutates `future`-mode instances;
  revision does not advance; duplicate template ids; spawn binds an unknown or
  disabled template.
- Falsifiable check: two actors share `template="village_guide_tpl"` with
  distinct IDs; an `existing`-mode appearance update emits
  `npc.template.applied` for both existing actors and a later spawn; a
  `future`-mode update emits no apply for old actors and the new spawn uses the
  new revision and values; save/reopen preserves revision and template fields.
- Decision log (2026-12-19): Proceed with two explicit update modes on the
  existing NpcPreset document and server Npc simulation rather than a parallel
  template store. Default `future` is chosen to avoid mutating live actor state
  without an explicit `existing` choice; live updates happen at the fixed
  server tick and preserve actor identity, while state/health migration is
  not implied (stats and runtime state remain owned by the live actor).
  Rollback: remove the template fields/command/binding and keep existing maps
  loading with defaults (`revision=1`, `update_mode=future`). Context:
  `issue-565902eed8a7`, `docs/handoffs/2026-12-19-creative-rpg-perf-fix-handoff.md`.

### R-NPC-IDLE-ANIM-01 — Authored NPC idle animation uses the animation owner (2026-12-19)

- Owner: existing `AnimationOverrideRegistry` / `AvatarAnimationRegistry` /
  `player-animation.cpp` pose pipeline; template `animation` names the idle
  clip expected for the template avatar.
- Good events: `anim.editor.override.saved` for the template avatar/idle clip,
  `anim.override.loaded`, bounded `anim.override.applied` on sampled pose, and
  `anim.npc.ticklocked` with the idle clip id while stationary NPCs tick-lock
  playback after spawn and after save/reopen. A zero-aggression behavior
  profile (the authored `idle` profile) holds `NpcState::Idle` with zero
  movement input so the shared animation owner selects the idle clip instead
  of `Patrol`/walk; template-bound actors keep their scripted behavior profile
  through NPC adoption, respawn, and mode profile sync. Server physical-contact
  actor poses backed by an NPC set `Player::isNpcActor` so they share the same
  NPC tick-locked clip path and evidence rather than running a non-NPC pose
  proxy.
- Bad events: `anim.override.base_mismatch`, `anim.override.rejected`,
  `anim.npc.ticklocked` with a moving/jump clip for a stationary idle NPC, or
  `process.crash`.
- Decision log (2026-12-19): Reuse the existing animation override registry
  and editor commands instead of adding an NPC-only animation system. The
  animation clip file remains the animation owner's authored asset; the NPC
  template records the chosen idle clip id for spawn evidence and verification.
  Runtime clients apply the override through the existing avatar/clip lookup,
  so no parallel replication protocol is added. Falsifiable check: in a pinned
  run, a stationary template NPC logs `anim.override.loaded`, `anim.override.applied`
  and `anim.npc.ticklocked` for the authored idle clip both before and after
  fresh-process reopen. Context: `issue-565902eed8a7`; slice 6 proof scenario.
- 2026-12-22 remote replication update (`R-ANIM-EDITOR-CLIP-01` in
  `docs/specs/animations/animations.md`): the live NPC snapshot carries the
  map preset index (`255` = none) in the compact entity reserved byte; clients
  resolve the preset's assigned animation through the already-synced map
  config and apply it as the remote NPC's idle clip from its avatar animation
  set. This keeps one template/preset owner and one animation sampler; proof
  requires two clients rendering the same assigned clip on the same NPC.

## Object insertion and continuous simulation decision (2026-12-20)

Issue `issue-1fde7fee00b1` requests a searchable Add Object menu, opened by
click or 15 client ticks of hover. Group entries alphabetically by category.
Attachments are selectable transform points in the object hierarchy. Objects
can have many children, including nested values. F focuses the selected point.
Rope endpoints reference attachments and physical parts own anchoring.

Play and Pause control the same authoritative world while the editor remains
usable. Pause holds the simulation at its current tick and permits editing,
camera movement, communication and saving. Resume continues from that state.
The existing freeze flag needs verification against this contract. GUI and
command callers share validated operations and undo. See the linked issue and
[implementation plan](../../handoffs/2026-12-20-map-editor-objects-play-materials.md)
for required evidence and remaining work.

### R-MAP-EDITOR-OBJECT-01 — Typed object tree and Add Object registry

- Owner: `MapConfigRegistry` attachments/ropes arrays, `MapEditor::createAuthoredChild`,
  reparent/unparent/transform, and the shared `editor` request bridge.
- Schema: every child has a stable `id`, `type`, `parent_kind`, `parent_id`,
  `local_position` (metres), `local_rotation` (degrees), `local_scale`
  (unitless) and optional `value`. Supported registry entries are Constraints
  (`Attachment`, `Rope`, `Spring`, `Rod`, `Weld`, `Motor`), GUI (`ScreenGui`,
  `Frame`, `Label`, `Button`) and Utilities (`Script`, `Tag`, `BoolValue`,
  `IntValue`, `StringValue`). Entries are ordered by group then type.
- Parenting rejects missing parents, duplicate IDs and parent cycles without
  partial mutation. Any object may have many children; nested attachments and
  typed values persist in the existing `attachments` map section.
- Add Object opens instantly on click or after 15 consecutive client ticks
  hovering the arrow; leaving resets the timer. Search is case-insensitive and
  searches group and type names.
- Good events: `map-editor.object.spawned`, `map-editor.add_object.opened`,
  `map-editor.add_object.search`, `map-editor.add_object.result`,
  `map-editor.transform.committed`, `map-editor.camera.focus`.
- Bad events: unknown child type, duplicate id, missing parent, parent cycle;
  each returns a structured reason and changes no record.
- 2026-12-22 Slice 7 update (issue `issue-1fde7fee00b1`): right-click on empty
  Object Explorer list space opens the world-root context menu
  (`map-editor.context_menu` subject `world`) with a root Add Object list
  (`Create`: Block, Spawn Point, Monster Zone); row right-clicks retain
  child-menu behavior. Reparent/unparent rebase `local_position` so the
  child's world position is preserved and emit
  `map-editor.object.reparented`; delete/context-remove cascade attachment
  descendants and dependent ropes in one undo transaction; auto IDs use
  `MapConfigRegistry::uniqueId` across blocks, entities, vehicles, sites,
  routes, ropes, attachments, groups, chunks, zones, presets and
  interactions. Nested folders/models/actors/triggers, copy/paste of child
  trees, and object-bound Script runtime execution remain open.

### R-MAP-EDITOR-SIM-01 Play/Pause and authoritative pause gate

- Owner: `MapEditor::setSimulationPaused` and the shared
  `MimitaEditor::simulationPaused()` gate consumed by the physical entity fixed
  step. Pause skips physical body/constraint integration and keeps transport,
  editor input, camera, selection, chat, saves and file transfer running.
- Rope endpoints are attachment or block IDs. Constraint anchors are resolved
  from attachment local frames; unanchored authored blocks of box or sphere
  shape enter the existing physical entity owner. Runtime sync preserves
  surviving bodies and their pose/velocity across unrelated edits.
- Good events: `map-editor.simulation.paused`, `map-editor.simulation.playing`,
  `editor.runtime.spawned`, `editor.rope.sample` with `simulation_paused`.
- Bad events: `invalid_rope_endpoints`, `rope_endpoint_not_found`,
  `invalid_rope_length`, `parent_cycle`; no body or constraint is changed.

### R-MAP-EDITOR-CONSTRAINT-01 Authored physical constraints

Owner: `MapConfigRegistry` (`AuthoredConstraint` records and
`resolveAuthoredEndpoint`), `MapEditor` shared validation/undo/UI operations,
`editor.request` (`world.constraint_create/set/delete`, `world.connect`),
`creative-authoring` runtime synchronization, and the single shared
`ConstraintSystem` solver. No second physics or attachment solver is allowed.

- One record has a stable `id`, `kind`, two stable endpoint ids `from`/`to`,
  `enabled`, and kind-specific parameters. Supported kinds are `rope`, `point`,
  `rod`, `spring`, `hinge`, `motor`, and `weld`. Ropes are the same record kind;
  legacy map `ropes` arrays are loaded into it and a rope compatibility mirror
  remains in saved map JSON.
- Endpoints are authored blocks or attachment nodes. Attachment frames compose
  the full block/attachment translation and rotation chain once through
  `resolveAuthoredEndpoint`. `from` and `to` must resolve to two distinct
  authored blocks and at least one must be dynamic. Self, missing, duplicate,
  cyclic, invalid-parameter, and no-dynamic-endpoint requests are rejected with
  `map-editor.constraint.rejected` and leave map data, revision, and undo state
  unchanged. Initial authored constraint graphs reject closed loops.
- Parameters: rope `length > 0`; point none; rod `rest_length >= 0` (0 uses the
  authored endpoint separation); spring `stiffness > 0`, `damping >= 0`,
  `rest_length >= 0`, finite non-negative `max_force`/`break_force`; hinge
  non-zero `axis`; motor non-zero `axis`, finite `motor_speed`, and
  `motor_max_force > 0`; weld none. Motor means a hinge with an angular motor.
- Runtime mapping: rope/rod/spring preserve endpoint separation constraints;
  point is a ball joint; hinge is point plus shared axis; motor adds the hinge
  angular motor; weld/fixed preserves both relative position and orientation.
  Anchors and local axes are resolved into each body's authored local frame.
  Deleting an endpoint removes dependent constraints in the same undo step;
  loading preserves dangling records for repair but creates no runtime
  constraint for them.
- Positive finite inverse effective mass remains solvable even for very heavy
  dynamic Parts. A geometric epsilon must not classify a heavy body as static.
  The 3,658,651.75 kg authored sphere on a 20 m rope must remain within
  20.25 m during Play Test, with active, unpaused samples after a save/reopen.

Decision 2027-01-01, context ctx-ceeea6d6b159. The solver previously compared
inverse effective mass to a geometric epsilon, treating a heavy dynamic sphere
as immovable. Accept finite positive inverse effective mass for solving.
Increasing the rope tolerance would conceal the missing constraint response.
Falsifier: the authored 3,658,651.75 kg sphere exceeds 20.25 m on its 20 m rope
in active Play Test samples.
- Good events: `map-editor.constraint.created`, `map-editor.constraint.updated`,
  `map-editor.constraint.removed`, `editor.runtime.spawned` with
  `constraint_count`/`constraints`, and `editor.constraint.sample` with
  constraint id/type, endpoint positions, target/current distance, anchor and
  axis errors, relative linear/angular speed, orientation error, tick,
  `simulation_paused`, and `playtest_active`. Rope also keeps
  `editor.rope.sample` and its existing fields.
- Bad events: `map-editor.constraint.rejected` with reason and unchanged
  revision; runtime samples with NaN/non-finite values, an enabled constraint
  missing from the runtime map, anchor/axis error outside tolerance, or motion
  that continues after a settled criterion. Failure cases must be asserted
  before any claim.
- Proof contract: create through real editor controls and through
  `editor.request`, save, reopen, enter actual Play Test, and sample for many
  fixed ticks with `playtest_active=true` and `simulation_paused=false`. A
  "settled" window is the final quarter of Play Test samples before the return
  reset.
  - Point: settled anchor error at most 0.02 m; an isolated peak during the
    fastest initial swing stays at most 0.05 m.
  - Rod: distance error at most 0.05 m over all Play Test samples while the
    bodies rotate freely.
  - Spring: endpoint distance reverses direction at least three times, then
    varies by at most 0.05 m across the settled window (oscillation then
    position settling; per-tick solver residual velocity is reported but not
    the settling criterion).
  - Hinge: settled anchor at most 0.02 m and axis error at most 1 degree;
    free rotation is allowed.
  - Motor: settled anchor at most 0.02 m, settled axis error at most 1 degree,
    and mean relative angular speed in the settled window within 5% of target.
  - Weld: settled relative anchor drift at most 0.02 m and orientation error at
    most 0.5 degrees. Collision-impact transients may briefly reach 0.10 m and
    5 degrees, but must recover to the settled bound without separation.
  - Rope retains its 0.25 m limit tolerance.
  Editor-preview movement is not Play Test proof. Remote-client agreement is
  required before the issue is closed; single-client server/local samples do
  not satisfy that clause.
- Decision log (2026-12-31, `issue-eb696e143a41`): one authored constraint
  collection normalizes ropes and all new kinds; `ConstraintSystem` gains
  `Rod` (two-sided distance) and `Fixed` (point plus reference orientation)
  instead of a second solver; `Motor` is authored as a motorized hinge because
  the solver's motor is a hinge property. Point/hinge velocity solving uses
  zero Baumgarte position bias after run `20261231_024251` showed bias energy
  injection and persistent anchor error on hanging offset joints; a direct
  translational projection removes residual anchor error without adding
  kinetic energy. Break limits are not exposed for impulse constraints until
  reaction force/torque reporting exists. Falsifier: any accepted constraint
  has no runtime solver, any rejected request mutates state/revision/undo, any
  preview sample is used as Play Test evidence, or the existing rope limit
  proof regresses.

### R-MAP-EDITOR-MATERIAL-01 Material properties and surface footsteps

- Block material properties include `density` (kg/m^3), optional explicit
  `mass` (kg), `friction` (raw solver coefficient) and `restitution`
  (bounciness, raw solver coefficient), persisted per authored block. Material
  presets and surface sound mapping live in `config/materials.json`.
- One shared surface selector (`playSurfaceFootstep`) is used by local players,
  remote players and NPCs. Walking on the actual supporting authored block
  resolves its material surface and plays the configured asset once, falling
  back to the generic walk set for unknown surfaces. Emits one
  `surface.sound.played` event per step.
- Decision log (2026-12-20, issue `issue-1fde7fee00b1`): use the shared
  `ConstraintSystem` rope and physical entity owner rather than a visual rope;
  keep pause inside the existing physical fixed step gate so chat, networking
  and editor remain alive. Persist editor child nodes in the existing
  `attachments` array for backward compatibility. Falsifier: a 20 m rope fails
  to constrain a falling box, a paused body changes position across ticks, an
  edit clears unrelated physics pose, or a footstep selects a sound other than
  the supporting material mapping.

### R-MAP-EDITOR-TEXTURE-01 — Multi-selection assignment

Picking a texture in the material picker applies it to every selected compatible block and chunk part. Other selected object kinds remain unchanged. The operation is one undo step and updates the rendered map. The existing surface-applied event identifies each changed target.

Decision log (2026-12-21, ctx-150699c731c0, issue-238ddda80522): apply the picked texture to all selected compatible objects so creators can change their appearance together. Falsifier: any selected compatible object keeps its previous texture, an unselected object changes, or undo fails to restore the previous values.

Setting UV scale in the properties panel applies both axes to every selected
block and chunk part, clearing per-face UV overrides so all faces use the new
scale. Other object kinds and unselected objects remain unchanged. The edit is
one undo step and updates the rendered geometry.

Decision log (2026-12-23, ctx-2127a8760fe2): extend the existing selection
property behavior to UV scale so creators can edit parts together. The current
UV setter changes only the primary selection. Falsifier: a selected compatible
part retains its previous effective UV scale, an unselected part changes, or
undo fails to restore the prior scales and overrides.

### R-MAP-EDITOR-SPAWN-01 — Spawn enabled property

Each authored spawnpoint and chunk spawn has its own persisted Enabled property. The inspector can change it on selected objects. Disabled points remain selectable in the outliner and are excluded from spawn and respawn candidates. Existing actors remain where they are. Use the same authored spawnpoint for initial spawn and respawn.

Decision log (2026-12-21, ctx-86fdc3ae7994, issue-7425e50880e8): make availability an individual object property so creators can leave only the desired locations enabled. Proof requires disabling one of two points, spawning and respawning at the remaining point, then saving and reopening with the same flags.

For whole-object material assignment, clear the selected object's per-face material overrides so all faces show the chosen material. Per-face editing remains available separately.

Evidence for R-MAP-EDITOR-SPAWN-01 uses `map-editor.object.enabled` with map_id, kind, id, enabled and revision. The next spawn must use an enabled eligible point. A disabled point must never be selected.

The mapeditor commands selection_material <material> and selection_enabled <0|1> use the same selection setters as the inspector. They allow live editor workflows and journal verification of multi-selection and enabled state.
### R-MAP-EDITOR-ACTOR-01 — Select and inspect live actors

The map editor lists live NPCs and locally available player actors as objects.
Clicking an actor in the outliner or its visible body in the viewport selects
that actor. The inspector provides expandable identity, health, limbs, and
inventory sections. Values come from the actor's current local state. Show
unavailable data explicitly when the client has no authoritative value.

Live actor inspection is read-only. Selection follows actor identity, never a
pointer into a changing collection. Remove a selection when its actor leaves.
Inspection must not save transient actors into the map or modify simulation.
Authored NPC presets remain separate from live instances.

The existing map editor owns selection and outliner rendering. The NPC system,
player state and shared actor body state own the displayed values. Reuse these
owners without introducing a second actor model.

Good evidence includes an actor selection and a refreshed inspector for the same
identity. Bad evidence includes a stale selection resolving to another actor,
an unavailable value displayed as real, or a map save containing a live actor.
The runtime check must cover selection, expansion and removal after despawn.

Decision log (2026-12-21, context `ctx-6f974a1a9025`, issue
`issue-1dda9a0f7b11`). Expose live actors in the existing editor as read-only
objects. This keeps runtime lifetimes separate from saved map data. The user
requested selectable actors and expandable information.

### R-MAP-EDITOR-STARTER-01 — Minimal blank creation defaults (2026-12-22)

New blank world-project creations start with one textured 50 x 50 x 1 authored
floor block (top surface at z=1), one editable spawn point at approximately
`(0, 0, 10)`, and no hidden mode actor zone. New-project defaults must not
change existing projects or mode templates; inherited base-map spawns remain
subject to the shared spawn selection owner.

Good evidence: `world-project.created` plus map JSON showing the single starter
floor, material, and single spawn; playtest/respawn uses the authored spawn.
Bad evidence: hidden `monster_zone` in a blank creation or inherited mode spawn
selected before the authored spawn. Visual proof: floor texture and spawn
marker visible, and Play Test arrives at the authored spawn. Decision log:
user request in issue `issue-0c4715a0004c`; starter JSON owner is
`src/mapeditor/map-editor-projects.cpp::starterMapJson`.

### R-MAP-EDITOR-AUTHORED-ACTOR-01 — Authored actor placement vs live actors (2026-12-22)

Map authors may place durable authored actor records in `map.json` under
`authored_actors` (`id`, `name`, `preset_id`, `behavior_profile`, `avatar`,
`position`, `yaw`, `enabled`). Authored actors are separate from read-only live
actors (`EditorObjectKind::Actor`): they persist in project drafts/versions,
support selection, rename, position/yaw edits, delete/undo, outliner rows, and
root Add Object `Actor` creation. They never store runtime health, pose,
inventory, live actor IDs, or transient preview data. IDs come from
`MapConfigRegistry::uniqueId`.

The selected authored actor's inspector cycles its reusable map-local
`preset_id` (default plus enabled `NpcPreset` ids), optional
`behavior_profile` (validated against `BehaviorProfileRegistry`), `avatar`
(validated against `AvatarSystem::listAvatars`), and persisted `enabled` state,
and edits its name/position/yaw through the shared property panel. Invalid
references are rejected and emit no change; a valid change pushes undo, marks
the map dirty, and records before/after plus resolved preset role, movement,
appearance, and animation for evidence. Empty fields mean inherit from the
preset/role/default at runtime rather than writing another preset copy.

Good events: `map-editor.actor.authored.added`, `map-editor.actor.field.changed`
(with `field`, `before`, `after`, `preset_role`, `enabled`, `revision`),
`map-editor.entity.transform.applied` for position/yaw, `map-editor.object.spawned`
(for other children), `map-editor.object.deleted` kind `authored_actor`, and
save/reopen preserving `authored_actors`. Bad events: live actor selection
becoming writable map data, runtime IDs written into authored records, an
authored actor substituting a second preset store, or an unknown
preset/behavior/avatar id being stored. Decision log (2026-12-22, issue
`issue-848a5ba01470` / `issue-1dda9a0f7b11`): reuse `NpcPreset`,
`BehaviorProfileRegistry`, `AvatarSystem`, and existing avatar/body owners; keep
runtime binding and preview body separate. Chosen option: store only references
and a small override set, validate against each owner, and record resolved
preset fields in the event instead of duplicating preset data in the actor.
Falsifiable check: cycle preset/behavior/avatar/enabled and edit yaw on a
pinned run, save/reload, and verify the same `authored_actors` values plus
events; an invalid id must fail without changing map revision.

**In-world authored actor preview (2026-12-22).** While the Map Editor is
active and one enabled authored actor is selected, the editor renders that
actor's body at its persisted position/yaw through the shared
`MenuAvatarPreview` player, `AvatarSystem::applyAvatarToPlayer`, and
`renderNetworkPlayer` path. The preview avatar resolves in this order:
`AuthoredActor.avatar`, then the referenced `NpcPreset.appearance`, then the
current session avatar. Applying an avatar through `AvatarSystem` includes its
authored cosmetics; the preview does not persist runtime health, animation
state, or live IDs into `map.json`, and it yields to the Animation Editor when
that editor owns the preview player for an in-world animation preview. A
throttled `map-editor.actor.preview.rendered` event records actor_id, preset_id,
resolved avatar, cosmetic_count, position, and `source=map_editor_preview`; an
unloadable avatar emits `map-editor.actor.preview.failed` and does not mutate
the saved actor record. Bad events: preview renders a different avatar than the
resolved reference, or the preview creates a new runtime NPC/actor ID.

**Play Test authored actor binding (2026-12-22).** On the first authoritative
server tick of a creator Play Test/map session, each enabled `authored_actors`
record spawns exactly one server NPC at its saved position/yaw through the
shared `NpcSystem::spawnNpc` → `finalizeServerNpcSpawn` → `admitServerNpc`
lifecycle. Authored actors use a reserved high actor-ID namespace
(`0x40000000+`) rather than mode-roster IDs, so a later mode round-reset
cannot replace the authored identity, avatar, or behavior with a default
goblin/roster NPC. The spawn resolves `preset_id` against map `npc_presets` and the
existing `MatchRoleRegistry`/`BehaviorProfileRegistry`; `authored_actor.avatar`
and `behavior_profile` override the preset values, and empty fields inherit the
preset/role/default. The runtime NPC is bound to the map preset id/revision via
`MimitaNpcTemplate` where a preset exists; no authored health, pose, inventory,
or live actor ID is written back to `map.json`. Disabled records are skipped
with one `map-editor.actor.playtest.skipped` event (`reason=disabled`), and a
successful spawn emits `map-editor.actor.playtest.spawned` with actor_id,
npc_id, preset_id, role_id, avatar, behavior_profile, position, team, and
`source=playtest`, followed by the shared `server.npc.admitted` evidence. The
spawn map resets on server map/restart boundaries so repeated ticks cannot
duplicate an actor. Bad events: duplicate runtime NPCs for one authored actor,
a disabled record spawning, a mode roster overwriting the authored avatar/
preset identity after the shared finalize boundary, or `map.json` gaining
runtime IDs.

Falsifiable check: on a pinned Play Test run, selecting an actor whose preset
appearance has cosmetics emits `map-editor.actor.preview.rendered` with the
resolved avatar and `cosmetic_count > 0`; leaving the record's `avatar` empty
and changing only its preset changes the preview avatar/cosmetic count; a
saved/reloaded `authored_actors` record spawns on Play Test with
`map-editor.actor.playtest.spawned` once and appears in server NPC snapshots at
its authored position with the authored avatar/preset; a disabled record emits
the skip event and no NPC. Remaining slice work: per-actor cosmetic hierarchy
overrides and rig editing beyond the avatar-owned cosmetic list.

**GLB actor parts binding (2026-12-24, issue-d5ecfe5fe7ec).** Authored actor
parts are bound to actual GLB mesh nodes through a shared catalog read from the
loaded preview `Player` (`nodes`, `restLocalTransforms`, `physicalBody.parts`,
`physicalBody.extraParts`), never a second mesh store. Bound records use
`ActorPart` (legacy `ActorLimb` upgraded in place, IDs preserved) and store
source node name/index/path, parent source node, source avatar/model identity,
rest position/rotation/scale relative to the nearest ancestor part, and a
mesh-local pivot at the center of the node's total mesh bounds. Attachment
local position is the pivot position in parent space; rotation/scale compose
around that pivot; authored transforms are absolute rest-space transforms with
the stored loader rest as the zero-delta baseline, so default binding preserves
source animation. Any number of parts and nested part hierarchies are allowed;
six humanoid roles are optional `role` shortcuts only. Duplicate node names get
stable unique display names and remain distinct by node index/path. Matching
is by exact node path where possible; ambiguous legacy/role matches remain for
the creator to assign. Preview applies position/rotation/scale (scale marked
preview-only). Editor preview and Play Test runtime share one transform owner
(`src/entities/actor-part-transforms.*`): editor preview applies authored
position/rotation/scale to its loaded preview player, and Play Test runtime
applies authored position/rotation to the client-rendered remote NPC replica
skeleton (and the server NPC skeleton when loaded) before animation/render.
Collision and skinning runtime consumption remain follow-ups. Viewport picking uses each bound part's actual
posed collider bounds and selects the same stable part ID as Object Explorer.
Explorer rows carry type badges/icons plus text labels for models, actors and
parts. Legacy actors with placeholder limbs are upgraded by an undoable
binding action or initial preview bind; unmatched legacy records are marked
`legacy_unbound` rather than silently deleted. Good events:
`map-editor.actor.parts.bound`, `map-editor.actor.parts.runtime.applied`,
existing selection/transform/save/undo events. Bad events: placeholder binding
kept with zero transforms, source GLB modified, duplicate names collapsing
into one part, pick selecting a different identity than Explorer, or runtime
claiming unsupported scale/collision/skinning.

**Authored actor model hierarchy and object authoring (2026-12-24,
issue-e449b56a4e8b).** This extends `R-MAP-EDITOR-AUTHORED-ACTOR-01` without a
second hierarchy store. An authored actor is the parent object; its six limb
objects (`head`, `torso`, `leftArm`, `rightArm`, `leftLeg`, `rightLeg`) and one
`ActorObject` are entries in the existing `MapAttachment` list with stable IDs
and `parent_kind`/`parent_id` references. `ActorObject` owns authoring setup:
`health` (`maxhp` nullable override, `starting_hp` nullable starting value,
`heal_delay_ticks`, `heal_amount`, `heal_interval_ticks`, all integer fixed
60 Hz ticks/HP, with `heal_amount=0` disabling) and child `InventoryEntry`
objects referencing existing `WeaponRegistry` weapon IDs (`weapon_id`, `count`,
`slot`). Live `currenthp`, live inventory, pose and runtime IDs are never saved
into `map.json`. Animated limb transforms are editor-preview cosmetic deltas
(position metres, rotation degrees, scale multiplier in actor-local space),
never edits to avatar files or animation clips. Weapon overrides are
`WeaponModel` children referencing an existing weapon ID plus optional
`model_path` and `WeaponPart` children (`grip`, `blade`, `hilt`, `effectPart`);
scripts/effects remain existing `Script`/`CosmeticEffect` attachments owned by
the Luau and effect owners. Invalid IDs, duplicate roles/IDs, cycles, non-finite
transforms and invalid health values reject with no revision/undo mutation and
emit a rejected event. Good events: `map-editor.actor.model.spawned`,
`map-editor.actor.model.field.changed`, `map-editor.actor.field.rejected`,
`map-editor.actor.preview.limb.applied`, `map-editor.actor.playtest.spawned`,
`map-editor.actor.runtime.heal`, and existing script/effect events. The
Animation Editor exposes a Spawn Actor action selecting avatar/preset and
placing the actor in front of the camera like block placement. Slice 1 persists
and previews the hierarchy; Slice 2 binds health/inventory at Play Test spawn;
Slice 3 applies weapon model overrides through the existing weapon definition
copy path; custom named part runtime binding, non-weapon tool inventory, and
actor-limb physical rope endpoints remain explicit follow-ups where the
existing owner has no consumer.

**Primitive-part actor MVP (2026-12-31, context `ctx-e38c5aa8cf20`,
issues `issue-e449b56a4e8b` / `issue-95ed539d592d`).** This is the first
complete primitive-part actor slice under the existing actor model and reuses
the existing `MapAttachment`, `Player` geometry/skeleton, `PhysicalBodyPart`,
`LuauAnim`, server NPC spawn, snapshot and render owners. No second actor store,
mesh database, movement kernel or pose writer is created.

- An authored actor becomes a primitive-part actor when at least one primitive
  `ActorPart` descendant exists. Primitive metadata lives in the existing
  `MapAttachment.value` JSON: `primitive=true`, `shape="box"` (MVP shape),
  `size=[x,y,z]` metres, `offset=[x,y,z]` mesh centre relative to the part
  joint origin, `color=[r,g,b(,a)]`, `visible`, `collision`, `part_name` and
  optional canonical `role`. Attachment `local_position`, `local_rotation`,
  `local_scale` remain the part joint transform in actor-local space. Nested
  primitive parts are supported through the existing parent chain. The default
  humanoid is centred on the shared `Player` capsule origin (about 3.4 m tall,
  feet near local z=-1.62 and head top near +1.70) so Play Test containment,
  rendering and the editor preview agree. Non-finite transforms, non-positive
  or out-of-range sizes, duplicate node names, out-of-range colours and
  unsupported shapes reject atomically with no revision change and
  `map-editor.actor.field.rejected`. The `collision` authoring field is stored
  and editable; insufficient runtime consumption of `collision=false` for
  primitive parts remains an explicit follow-up (MVP parts collide).
- `MapAttachment` layout and the resident `MapConfigRegistry` schema do not
  change; primitive records persist through the existing attachment save/load
  path. Existing GLB-bound `ActorPart` records and legacy `ActorLimb` records
  keep their current behavior and are not claimed as primitive parts.
- The editor adds `mapeditor actor_primitive_spawn [actor_id]` which creates the
  actor, `ActorObject` health setup, default inventory entry and six editable
  primitive parts (`head`, `torso`, `leftArm`, `rightArm`, `leftLeg`,
  `rightLeg`). Existing real editor interactions edit them: `actor_select`,
  `actor_transform` and `actor_field` (`shape`, `size_x/y/z`, `color_r/g/b`,
  `offset_x/y/z`, `collision`, `visible`, `material`, `name`, `role`), plus
  undo/redo and project save/reopen. `actor_add ActorPart` adds another
  primitive part. Editor preview builds the same primitive rig on the shared
  preview `Player`, renders it through `renderNetworkPlayer`, and exposes its
  actual posed collider bounds to the existing viewport pick path
  (`map-editor.actor.pick.probe`).
- Runtime conversion is one owner (`ActorParts::buildPrimitiveRig`): it replaces
  the `Player` geometry with a synthetic root skeleton plus one named node and
  one `PhysicalBodyPart` (box render mesh + box collision triangles + collider
  bounds + authored colour) per authored part. Node name is `role` when set,
  otherwise `part_name`/attachment name. The same builder runs for editor
  preview, server Play Test NPCs, and client runtime replicas, so the rendered
  mesh, server `ServerNpcBodyPartSample` hitboxes, client hitboxes and
  `combat.raycast` part hits come from one authored definition. Primitive rigs
  are marked by skeleton root `__primitive_root`; legacy animation is skipped
  so no other pose writer moves them. Play Test continues to spawn the authored
  actor through `NpcSystem::spawnNpc` → `finalizeServerNpcSpawn` →
  `admitServerNpc` with a reserved high NPC id and `avatar="primitive_actor"`
  so the client resolves the authored actor from the snapshot display name and
  skips avatar GLB loading.
- Luau ownership extends the existing `animation.rig_info` / `animation.claim` /
  `animation.set_pose` API to primitive rigs: `rig_info` reports the actual
  primitive part node names and a hash of their rest hierarchy; `claim` and
  `set_pose` validate part names and local rotation/translation/scale channels
  against that rig; invalid part names/values reject atomically and keep the
  previous pose. The server applies the accepted pose to the primitive skeleton
  every fixed tick before NPC body samples/snapshots are built, so collision and
  hit validation follow the animated actor. MVP replication uses the existing
  `RagdollStatePacket` mode-5 six-slot path: for primitive rigs slots follow
  `rig_info.nodes` order (root excluded), `position` carries local translation,
  `orientation` carries the local rotation quaternion, and `hitCenter` carries
  local scale; clients interpolate and apply the same local pose. Primitive
  rigs with more than six parts reject claim with
  `primitive rig exceeds 6 replicated parts` until a wider wire slot exists
  (explicit open gap; the six-part humanoid is the MVP).
- Good events: `map-editor.actor.primitive.spawned`,
  `map-editor.actor.model.field.changed`, `map-editor.actor.primitive.preview.built`,
  `map-editor.actor.preview.rendered`, `map-editor.actor.pick.probe`,
  `map-editor.actor.playtest.spawned`, `map-editor.actor.primitive.rig.built`,
  `server.npc.bodypart.sample` (or snapshot body sample), `anim.script.activated`
  with the primitive rig hash, `anim.script.pose_applied`,
  `luau.pose.received`, client `anim.primitive.pose.applied`, and
  `luau.combat.raycast` part hits. Bad events: duplicate rig nodes, zero/NaN
  transforms saved, legacy double-applied part transform, client avatar
  fallback standing in for a primitive actor, collision hitboxes differing from
  rendered part bounds, a rejected pose changing a node, or a claim accepted for
  unsupported shapes/part counts while claiming support.
- Decision (2026-12-31): choose a synthetic primitive rig on the existing
  `Player` geometry/skeleton/`PhysicalBodyPart` owner instead of adding a new
  mesh/actor system or wrapping a hidden avatar GLB. Rejected alternatives:
  (a) bind primitives to GLB node indices — no GLB exists for authored boxes
  and scale/skinning gaps would remain; (b) a separate actor render/collision
  object — duplicates render, hit validation, movement containment and
  replication owners; (c) client-only rendering — violates two-client/server
  hitbox agreement. Falsifiable check: on a pinned two-client Play Test run of
  an authored primitive actor, the editor preview and both clients show the
  six authored boxes at the saved pose; a Luau script claims the NPC by
  `rig_info` names, animates a continuous walk/attack pose, both clients apply
  matching interpolated part transforms without a snap; `combat.raycast` hits
  the head/torso at the rendered part bounds while a ray through empty space
  beside the actor misses; save/reopen preserves the parts; an invalid part
  field and pose leave map/pose unchanged.
- Implementation/proof state (2026-12-31, generation 1760): Play Test scenario
  `map_editor_actor_primitive_v1` passed 27/27 in run `20261231_190242`
  (primitive spawn/edits/rejects/preview/pick/save/reopen, Play Test NPC rig,
  Luau claim/pose negatives, raycast torso/head hits and walk deflection,
  screenshots). Two-client run `20261231_190212` passed with both clients
  binding/rendering the primitive actor, no avatar GLB fallback, steady-state
  max angular rate 365/373 deg/s (script analytic peak ~336 deg/s) with 30 Hz
  applied samples, and 0.0 deg held-pose difference at `source_tick=499`
  between clients. Primitive parts render with solid authored colours
  (`uUseColor=1`); authored primitive actors zero the shared spawn impulse and
  mode-5 interpolation samples one clamped packet interval (60–120 ms) behind
  the newest packet. The shared `RagdollReplicationState::sample` fallback for
  other modes is filed as `issue-c3e55bcb26e8`. Durable evidence:
  `docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md`.
  Human visual acceptance remains separate and unclaimed; primitive
  `collision=false` runtime consumption remains the explicit follow-up above.

**Playable primitive actor correctness — collision=false, rig order, server
part hitboxes, 16-part replication (2027-01-01, issues `issue-e449b56a4e8b`,
`issue-95ed539d592d`).** This extends the primitive-part actor contract above
without a second actor, collision or pose owner.

- `collision=false` on an authored primitive `ActorPart` keeps its render mesh,
  authored colour, node transform and editor-pick bounds, but its shared
  `Collider` carries no collision triangles. Every movement-containment,
  hit-validation, body-sample and weapon/melee trace owner skips triangle-empty
  parts, so `collision=false` removes physical collision and damage volumes
  while the part stays visible and animatable. `collision=true` keeps the
  existing box collision path.
- Primitive rig node order and hash are defined once by
  `ActorParts::primitiveRigLayout` (depth then attachment id, matching
  `buildPrimitiveRig` and `computeRigHash`). Dedicated-server player claims and
  `animation.rig_info` use the authored primitive layout for the playable
  character instead of the virtual canonical six-limb order, so replicated
  slot `i` maps to the same named part on server and clients.
- The server validates player hits against boxes derived from the authored part
  definitions + the owned Luau pose + the rewound root position/yaw
  (`ActorParts::buildPlayerCharacterPoseBoxes`), excluding `collision=false`
  parts, instead of the static humanoid template. Bounded evidence event:
  `map-editor.actor.primitive.server_boxes` (box count/names/centres/halves,
  player id, tick, source `server_attack_validation`).
- Mode-5 Luau rig pose replication supports up to 16 parts
  (`kMaxLuauRigParts`, matching the server body-part sample cap). Rigs of at
  most six parts emit the unchanged single `RagdollStatePacket` (reserved=0,
  count≤6). Larger rigs emit chunks for the same actor/source tick with
  `PacketHeader::reserved` as the zero-based six-slot chunk index and `count`
  as total parts; the client assembles all chunks before pushing one
  `LuauRigPose` buffer sampled on the shared server-tick render clock. Claims
  above 16 parts reject atomically. Extended client evidence:
  `anim.primitive.rig.pose.applied` (all parts with local translation/quat);
  six-part-first evidence stays `anim.primitive.pose.applied`.
- Primitive bind calls `Player::clearCosmetics()` so legacy avatar hair or
  other cosmetics do not render on a primitive character.
- Good events: `client.player.primitive.bind` with the 8+ part names,
  `playable_character.anim.claim` with node_count/hash, 8-part
  `anim.primitive.rig.pose.applied`, `map-editor.actor.primitive.server_boxes`
  with `collision=false` parts omitted, `primitive_tool.use` wound/heal. Bad
  events: a named part receiving another part's channel, `ghost_hat` appearing
  in server boxes while `collision=false`, `cosmetic.render` after primitive
  bind, claim rejected above six parts, or >16-part claim accepted.
- Implementation/proof state (2027-01-01): generation 1783
  (`d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196`)
  single-client run `20270101_013103` 42/42 operator steps (8-part character
  `antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`, claim
  node_count=8 rig_hash `8aac5c082f0f5687`, 55 extended pose events, named
  mapping correct, cosmetic renders stop before first bind, tool wound/heal,
  stable position 15 s under limb animation); two-client run
  `20270101_020804` on generation 1785
  (`fdf3577a9588cb8c0f53fde3c7bd755bff114f68084d8b823ec75430c3f74140`,
  which includes 1783 plus the server yaw degrees->radians fix) 11/11 steps:
  host Play Test on fallback port 24567, both clients bind/pose all 8 named
  parts (max 0.036° / 0.0 m on 51 matched server ticks), server boxes
  `box_count=7` excluding `ghost_hat` and including `antenna`, tool wound/heal
  for both players, HUD 31/24 both clients. Evidence:
  `docs/evidence/playable-character/20270101-actor-correctness-proof.md`,
  `20270101-actor-correctness-metrics.json`, operator JSONs and clips
  `20270101-013103-8part-pose.mp4`,
  `20270101-020804-two-client-tool-a.mp4`,
  `20270101-020804-two-client-move-b.mp4`. Human visual acceptance remains
  separate and unclaimed.
- Follow-up proof state (2027-01-01): generation 1788
  (`3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a`)
  includes AimTools server raycast parity (`actorBodyBoxes` consumes
  `ActorParts::buildPlayerCharacterPoseBoxes`; player yaw/forward use degrees
  correctly). Two-client run `20270101_033637` probe script
  `attach_anim_script` (sha256 `c2ee2107462f2442b8b2fc9190772243b00db67178b27d1b784ef9dfead029ec`)
  through server `combat.raycast`: at target root (12.1608,-12,2.31) yaw -90°,
  z=root+2.10 through collision=false `ghost_hat` gives 0 actor hits,
  z=root+1.75 through collision=true `antenna` gives one hit at 4.875 m
  (expected antenna entry), z=root+0.40 gives one hit at 4.10 m (`leftArm`).
  Evidence `docs/evidence/playable-character/20270101_033637-raycast-probe.json`;
  nonstandard part names still map to the nearest `ActorBodyPart` enum
  (`antenna` reported as `torso`) while geometry/distance is exact. Locked
  primitive-NPC drift probe run `20270101_034326` (project
  `actor_npc_drift_v4`, `npc.set_move_input(0,0,5s)` each 60 ticks with 6-part
  limb swing ±1) sampled 53 `npc_drift.probe` events over 26.106 s: every
  sample at (6,0,2.31), one distinct position, claim rig hash
  `0183bd70f8d31821`; no root drift under locked limb animation (earlier
  unlocked movement was AI navigation). Evidence
  `docs/evidence/playable-character/20270101_034326-npc-drift-probe.json`.
  Client raycast proof (2027-01-01, generation 1790, run `20270101_053933`,
  project fixture `actor_client_raycast_probe_v1`, evidence
  `docs/evidence/playable-character/20270101_053933-client-raycast-probe.json`):
  with the host client's revolver fired through the normal client local weapon
  path (`agent.shoot` -> `weapon.attack.local_request`/`weapon.attack.command`,
  no `weapon.blocked`), a muzzle-parallax-corrected ray verified to pass
  through the `collision=false` `ghost_hat` box (ray-center distance 0.00075 m,
  box entry 32.188 m) claimed **0** remote hits and 0 target id, while a ray
  through the `collision=true` `antenna` box (distance 0.0141 m, entry
  31.889 m) claimed remote target 2 with 1 hit and 15 damage. For this isolated
  client check the fixture moved `ghost_hat` to local z=8.0 so it sits outside
  the revolver's 2.0 m beam thickness from other colliders, posed only the
  host's right arm above the floor, reset target id 2 to (-20,0,2.31), and
  measured the muzzle offset with one calibration shot; the target was left
  unclaimed at rest pose. Decision: encode collision=false as
  empty collision triangles with preserved render/pick bounds, derive server
  player boxes from the authored rig + pose, and chunk existing mode-5 frames
  via the reserved header byte instead of growing the packet schema (avoids
  ~166-source packet header fanout and keeps six-part wire bytes identical).


**Implementation state (2026-12-24).** Slice 1 authoring UI and persistence,
Slice 2 Play Test health/inventory binding with fixed-tick healing and damage
reset, and Slice 3 weapon model path override plus Script/CosmeticEffect child
attachments are implemented and proven by scenario
`map_editor_actor_model_v1` in run `20261224_185513` on generation 1555 (20/20
assertions). Remaining explicit follow-ups: issue-187589fea113 (runtime named
WeaponPart transforms), issue-584a0c67d3b3 (per-limb material rendering), and
issue-fda17e0de6a2 (physical rope endpoints on animated actor limbs).

### Continuation 2026-12-22 — property animation, view presets, cycling, script attachments

- **General property animation (`R-MAP-EDITOR-PROPERTY-ANIM-01`).** A
  `PropertyTrack` attachment (`type=PropertyTrack`, parent object kind/id,
  `value` = canonical `MimitaCreative::PropertyTrack` JSON) binds a typed
  property track to an authored block/entity/authored actor. `mapeditor
  prop_track <position|rotation|scale|opacity> <target_id>` creates the track;
  `mapeditor prop_key <track_id> <time_us> <value...> [interp]` inserts a
  keyframe through the shared `insertPropertyKeyframe` owner. `MapEditor::tick`
  evaluates all tracks at the fixed 60 Hz simulation tick and applies values to
  the same map-config object fields (`map-editor.property.track.created`,
  `map-editor.property.keyframe`, rate-limited `map-editor.property.applied`).
  Bad/unsupported tracks emit `map-editor.property.rejected` and change
  nothing. Open gap: the applied value currently overwrites the live map field,
  so saving mid-animation can bake the sampled value; a non-destructive runtime
  overlay/base-value split remains open.
- **View presets and X-ray.** `mapeditor view <front|back|left|right|top|
  bottom|iso>` aligns the editor camera and emits `map-editor.view.changed`
  (`preset`, `yaw`, `pitch`, `front`, `projection=perspective`,
  `grid_visible`). `mapeditor xray <0|1>` toggles the shared overlay X-ray and
  emits `overlay.xray.changed`. Orthographic projection remains open.
- **Repeated-click selection cycling.** `MapEditor::pickAllAtCursor` reuses the
  single pick path with a minimum-distance cursor; clicking the same cursor
  point again cycles nearest-to-farthest overlapping objects, selects the next
  object, and emits `map-editor.pick.cycled`. Normal first click still selects
  the nearest object.
- **Executable Script attachments.** A `MapAttachment` with `type=Script` and
  inline Luau in `value` is appended to the active world project's script
  document list (`attach_<id>`) and runs through the existing Luau runtime on
  server/client according to its script header. `map-editor.script.attachment.
  loaded` records attachment id, parent kind/id, script id, context, and source
  hash. Object-bound callbacks/events remain the existing Luau API surface.
- **Rig joints.** `rig_editor_select` accepts any named skeleton node base name,
  not only the five canonical sockets; saved socket JSON entries are applied to
  arbitrary nodes on load and restored by `rig_editor_reset`.

### R-MAP-EDITOR-SESSION-01 — Hot-reload editor session continuity (2026-12-22)

A whole-game generation swap must preserve the active Map Editor authoring
session rather than resetting it. The durable session lives in the resident
host object store: `StateObjectId::MapEditor` contains active state, selection,
clipboard, undo/redo, camera speed/flyover, overlay flags, animation draft and
durable project-explorer expansion; `StateObjectId::MapConfigRegistry` contains
the authored map document including unsaved draft and revisions. Camera remains
the resident `Camera` object and project identity recovers from the resident
active map path. A generation whose expected schema/layout does not match the
resident object rejects that object (`map-editor.session.rejected`) and falls
back to a fresh local editor rather than misreading memory. Restored selections
are revalidated against the resident map/world and stale references emit
`map-editor.session.selection-pruned`. Registry preview pointers are rebound to
the resident animation/procedural/weapon draft after attach.

Good evidence: `game.generation.activated` followed by
`map-editor.session.attached` in the new generation journal with the same
active/freeze/selection/undo/explorer counts, no reset of authored map draft or
animation draft, and continued editing/saving on the same PID. Bad evidence:
`map-editor.session.created` replacing an active session on a normal swap, a
stale selection still driving transforms, a layout mismatch read as valid, or
a failed build/import leaving the working editor document replaced. Decision
log (2026-12-22, issue `issue-d73c3dfb4d78`): reuse the existing host resident
object capability instead of inventing a file-backed editor snapshot; bump
`mResidentSchema` whenever the resident MapEditor layout or nested resident
state type changes. Runtime proof must show a real same-PID generation swap
retaining session state; compile/link alone is not proof.

### Continuation 2026-12-23 — authored/animated property separation, orthographic view, project GUI, effect zones, child tree paste

- **Property track authored-vs-animated overlay (`R-MAP-EDITOR-PROPERTY-ANIM-01`).**
  When a `PropertyTrack` first evaluates on a target property, the map editor
  captures the authored base value (`map-editor.property.authored.captured`).
  Track evaluation writes the sampled value to the live map object only, while
  `map-editor.property.applied` carries both `value` (runtime preview) and
  `authored_value` with `overlay=true`. All map serialization paths (editor
  save, autosave, world-project create/save/fork/version snapshot) temporarily
  restore authored base values and emit
  `map-editor.property.serialized_authored`; the live overlay is then
  re-applied without dirtying the saved revision. Removing a track releases its
  authored value. Bad evidence: saved `map.json` or a project version contains
  a sampled animation value instead of the authored base.
- **Orthographic editor projection.** `mapeditor ortho <0|1> [half_height_m]`
  switches the shared `Camera::getProj` between perspective and orthographic
  projection through the low-fanout `camera-projection.h` owner and emits
  `map-editor.projection.changed` plus `projection=orthographic|perspective` on
  `map-editor.view.changed`. Bad evidence: changing projection alters gameplay
  FOV/camera authority outside the local editor camera.
- **Persistent project GUI objects.** `Frame`, `Label`, `Button`, and
  `ScreenGui` map attachments authored in the Explorer (`gui_add` or
  `child_add`) render through the shared Luau app UI host as a persistent
  project layer; `map-editor.gui.rendered` reports the rendered attachment ids
  once per set. `map-editor.gui.button.clicked` records a real pointer click.
  Optional Luau `mimita.object.on_click(fn)` (`object.on_click` capability,
  client/editor contexts) receives `{id, event="click"}` and emits
  `luau.object.click`. Bad evidence: authored GUI disappears after save/reopen
  or a click mutates gameplay/profile authority.
- **Cosmetic effect zones.** A `CosmeticEffect` map attachment stores bounded
  JSON `{x,y,z,radius,label,color,lifetime,cooldown_ms,max_triggers,enabled}`.
  The client runtime spawns one presentation effect through the existing
  `EffectPartSystem` owner when the local actor enters the radius and emits
  `creative.effect.zone.triggered`; it re-arms only after leaving and respects
  cooldown/max triggers. Bad evidence: per-frame unbounded spawns, server
  authority/damage mutation, or effects that outlive their authored lifetime.
- **Hierarchy copy/paste and multi-line script values.** `mapeditor child_copy
  <parentId>` captures a bounded attachment subtree; `child_paste <parentId>`
  recreates it with fresh ids and remapped parent links
  (`map-editor.object.copied`/`pasted`). `child_set_value` and `child_add`
  decode `\n`/`\t` escapes so multi-line Luau Script attachments (with
  `-- @context`/`-- @capabilities` headers) can be authored from commands and
  persist through save/reopen; `map-editor.object.value.changed` records the
  byte/line count. Bad evidence: pasted children point at old parent ids,
  duplicate ids, or script headers lost on save.

### Continuation 2026-12-23 (second) — extended property targets, synchronous collision parity, selection fade, world-space GUI, effect presets

- **Extended property tracks (`R-MAP-EDITOR-PROPERTY-ANIM-01`):** `prop_track`
  accepts blocks, map entities, authored actors, vehicles, GLB object
  overrides, chunk parts (`<chunkId>/<partId>`), and attachments (including
  persistent GUI objects). Supported properties are `position`, `rotation`,
  `scale` (where the target owns a size/scale) and `opacity` (blocks, chunk
  parts, attachments). Overlay reads/writes reuse the same authored-base
  capture and serialization restore path.
- **Property editor controls:** `mapeditor prop_list [target_id]`,
  `prop_info <track_id>`, `prop_delete <track_id>`,
  `prop_key_delete <track_id> <time_us>`,
  `prop_key_move <track_id> <from_us> <to_us> [interp]` and
  `prop_key_interp <track_id> <time_us> <interp>` edit tracks/keyframes through
  the shared `MimitaCreative::PropertyTrack` primitives and emit
  `map-editor.property.track.list/info/deleted` and
  `map-editor.property.keyframe.deleted/moved/interp`. The properties inspector
  shows `ANIM <property> authored=<json> live=<json>` and emits bounded
  `map-editor.property.inspector.capture` while an overlay is active.
- **Synchronous live geometry/collision parity:** when a property track changes
  `position`, `rotation`, or `scale`, the authored render geometry and
  collision mesh are rebuilt in the same fixed tick (`rebuildGeometry`) and
  `map-editor.property.collision.synced` records target/property/value, tick,
  `render_revision`, `collision_triangles`, and `synchronous:true`. Opacity-only
  changes refresh render geometry only (`rebuildAuthoredRenderGeometry`).
  Bad evidence: `collision_probe` sees the old solid at the live position after
  `map-editor.property.applied`, or a second property change is throttled out.
- **Per-object selection fade:** the Map Editor block, vehicle, entity, GLB,
  attachment-marker, rope, and transform-gizmo overlays resolve through
  `EntityVisibility::applyFade(MapObjects, selected, distance, color)` so the
  existing `selected`/`other` fade groups and `entity_visibility.fade.sample`
  events cover per-object selection overlays, not only remote actor/entity
  markers.
- **World-space persistent GUI:** `gui_world <id> <x> <y> <z>
  [max_distance_m]` marks a persistent project `Frame`/`Label`/`Button` as
  `space:"world"` with an authored `world_pos`; `gui_screen <id>` returns it
  to screen space (`map-editor.gui.space.changed`). The shared `LuauAppUi`
  host projects the world anchor through `DebugVis::projectToScreen` each
  render, culls behind-camera/beyond-distance labels, converts to design space,
  and emits changed-projection `map-editor.gui.world.rendered` samples.
- **Object callbacks (`object.on_click`, `object.on_hover`):** clicks and
  hover enter/leave dispatch to Luau callbacks for persistent map-authored
  `Button`, `Frame` (panel), and `Label` objects. Click events remain
  `luau.object.click` (with `map-editor.gui.button.clicked` or
  `map-editor.gui.object.clicked`); hover transitions emit
  `luau.object.hover` with event `hover`/`leave` and
  `map-editor.gui.hover`. Callbacks have no gameplay/profile authority.
- **Reusable cosmetic effect presets (`R-CREATIVE-EFFECT-PRESET-01`):**
  `spark_burst`, `heal_glow`, `ring_pulse`, and `confetti_pop` are one
  presentation-only preset owner (`effects/cosmetic-effect-presets`) used by
  both map `CosmeticEffect` attachments (`preset` key) and Luau
  `mimita.effect.spawn({preset=...})`. Each spawns a bounded composite through
  the existing `EffectPartSystem` pool and emits
  `creative.effect.preset.spawned` (`source=map_attachment|luau`, `spawned`,
  lifetime, position) plus the existing `luau.effect.spawn` or
  `creative.effect.zone.triggered` event; unknown presets emit
  `creative.effect.preset.rejected` and spawn nothing. Bad evidence:
  unbounded per-frame composites, an unknown preset spawning, or preset state
  changing gameplay authority.

## Animation editor implementation notes (2026-12-22)

The animation editor part target list includes both simulated
`physicalBody.parts` and render-only `physicalBody.extraParts`; runtime already
animates both through the same clip overlay. Clip asset creation/duplication,
timeline key editing, arbitrary rig authoring, and general property animation
remain tracked as separate slices in the RPG creative authoring plan and are
not claimed complete by exposing extra parts.


### 2026-12-23 — Object labels and copyable references

Decision: Under R-MAP-EDITOR-OBJECT-01, display the authored child type in Object Explorer and provide Copy Path for the selected object. The copied locator contains map ID, storage kind and stable object ID, separated by slashes. Child storage continues to use the existing attachment owner. This preserves saved IDs and parenting. See issue-e20d192e3519. Verify distinct child labels and a copied block locator in a live editor run.

### 2026-12-23 — Object Explorer completeness, paths, folders, transactions, live updates, collision owners

Context: issue-dc2a22c7ef0a, issue-e922aa742fc6, issue-2c04d341647e, issue-f042f294edb2. These rules extend the existing `EditorObjectRef`, `MapConfigRegistry`, `object_groups`, `MapAttachment` parenting, snapshot undo, `editor.request` and `CollisionMeshCache` owners. No second object store is created.

#### R-MAP-EDITOR-EXPLORER-02 — Complete addressable world projection
Every interactable world object is discoverable by stable identity in Object Explorer, including inherited meshless GLB spawn nodes, disabled authored objects, deleted/disabled GLB nodes where addressable, collision-only geometry, attachments/constraints and read-only runtime actors. Internal-only data is labelled explicitly rather than silently omitted. Search, focus, selection and inspection cover the same projection. Good events: `map-editor.outliner_layout` count matches the authoritative registry/world set; `map-editor.object.inspected` returns kind, id, source, state and relationships. Bad events: a present authored/inherited object is missing; disabled objects disappear; a row has no stable id; duplicate rows for one identity after reload/hot reload.

#### R-MAP-EDITOR-PATH-01 — Stable canonical path and Copy Path
Every addressable object has a canonical path derived from stable IDs and folder IDs, independent of display name: `world/folder:<folderId>/<kind>:<id>` with path-safe encoding; rename or folder move does not change the object's stable ID. Copy Path is available in the properties panel and object context menu and uses the host clipboard. GUI, terminal and Luau resolve the same canonical path through one resolver; ambiguous legacy raw IDs reject with `ambiguous_id`. Deleted/unknown objects reject with `object_not_found` and no mutation. Good events: `map-editor.object.path_copied` with path/kind/id; terminal/Luau `select` and `inspect` resolve the copied path to the same object. Bad events: path depends on duplicate display name, rename breaks resolution, or GUI and command resolve different objects.

#### R-MAP-EDITOR-SCRIPT-01 — Editable scripts attached to world objects
Every `Script` child under a supported authored object MUST be discoverable,
selectable, and editable through the same in-game Luau editor as a project
script. Double-clicking its Explorer row opens the document. The project's
working `scripts/attach_<attachment-id>.luau` file is the single editable
source; the attachment ID and parent relationship remain in the map document.
Saving in the in-game editor and editing that file externally update the same
script identity through the existing project revision and live-reload path.
Copy Source Path exposes the absolute path to that UTF-8 file. A child Script
uses the same declared execution context and world runtime as a service script;
the parent object does not prevent the script from running. Adding a child
Script MUST be available under every parent kind accepted by the child-object
registry. Good events: `code_editor.script.document.opened` and
`code_editor.script.document.persisted` carry the same `script_id`, path and
source hash; `code_editor.external_change.applied` after an external save;
`luau.script.started` for the same `script_id` and declared context. Bad events:
editor saves only to a second source, attachment and project documents start
duplicate VMs, an external edit is ignored, parent kind changes execution, or
attachment documents load into an unrelated runtime project such as
`updater-ui-runtime`.
Decision log 2026-12-31 (issue-df8a47013261): append map attachment documents
only when the polling runtime project equals the project that owns the current
map (or the server map's project id). Rejected filtering by context alone
because the updater runtime would still start a duplicate client VM and emit
duplicate item events; rejected removing the updater runtime because it is the
shared settings app owner. Falsifiable check: an item with a client Script
starts exactly one VM under its own project and zero attachment VMs under
`updater-ui-runtime`, while the settings app still renders.
The script attachment may retain authored transform properties; whether a
separate non-spatial script mode is needed remains an open design question.

#### R-MAP-EDITOR-ITEM-01 — Inspectable Model and Tool items

Reusable authored items use the existing `MapAttachment` hierarchy: a `Model`
child groups an item's Tool and Script children, and a `Tool` child is an
inspectable descriptor whose `value` carries bounded item configuration. A
Model may sit under an authored actor/block model (whose parts provide the
visible gameplay geometry) or contain further authored children. `Model` and
`Tool` rows and their nested Script children are discoverable, selectable and
expandable in Object Explorer with their authored type shown. Adding either
type through the Add Object menu or the shared `editor.request`
`world.create_child` operation uses the same parent validation, duplicate-id
check, undo record and save/reopen path as other child objects. Child Scripts
under a Model or Tool execute through the existing `R-MAP-EDITOR-SCRIPT-01`
project document and world runtime; no second item runtime or script host is
created. Good events: `map-editor.object.spawned` with `type=Model|Tool`,
`map-editor.explorer.selection`, `code_editor.script.document.opened` and
`code_editor.script.document.persisted` for `attach_<id>`, `luau.script.started`
for each declared context, and owner gameplay events emitted by those scripts
(for example `luau.actor.heal`). Bad events: unknown child type accepted,
missing parent or duplicate id mutating the map, Script child not running,
one attachment producing two project documents, or a Model/Tool child lost
after save/reopen.

Decision log 2026-12-31 (contexts `ctx-afe4c0e9fefc`, `ctx-f9d51469739a`): use
the existing MapAttachment/Script hierarchy and actor model parts rather than
adding a native item registry. Rejected a new C++ item/object store because it
would duplicate Explorer identity, save/reopen, scripting and rendering owners.
Falsifiable check: open an authored Model in Explorer, edit its server and
client Script documents live, run Play Test and observe the authoritative
owner event and visible client presentation; save/reopen keeps the hierarchy.

#### R-MAP-EDITOR-FOLDER-01 — Organizational folders and relationships
Existing `object_groups` own organizational folders. Folders may be empty, contain one object, and nest inside folders via a parent folder reference. Right-click empty Explorer space → Add Object → Utilities → Folder creates a folder. Outliner supports expand/collapse, nesting, drag/drop into folders and back to root, and rejects self/descendant cycles and invalid parenting with `map-editor.folder.parent_rejected`. Organizational folder membership never changes world transforms and stays distinct from physical `MapAttachment` parenting, which continues to preserve world transforms on reparent/unparent. Good events: `map-editor.folder.created`, `map-editor.folder.moved`, `map-editor.object.reparented` only for physical parenting. Bad events: cycle accepted, folder drop changes a spatial object's world transform, or folder membership mutates physical parent references.

#### R-MAP-EDITOR-DELETE-03 — Effective deletion of inherited objects

Delete applies to compatible authored objects in a mixed selection. Live actors
remain untouched and are reported as skipped. A selection containing only live
actors is rejected without creating an undo entry. Inherited GLB nodes receive
a deleted, invisible, non-colliding override and leave the Explorer. Deleting
an inherited spawn removes its entry from the complete per-world spawn manifest
and its Explorer row. An empty complete manifest stays complete on reload and
never restores raw GLB spawns. Disabled points remain editable and visible in
Explorer until deleted. Save and reload retain these changes; undo restores the
previous effective geometry and spawn policy.
The spawn debug overlay also uses the complete map-local manifest, excluding
deleted, disabled and orphaned inherited points. Legacy maps without a complete
manifest may still display raw GLB points.

The original GLB remains unchanged.

Good evidence is a single delete transaction, an object-deleted event for each
changed object, no actor mutation, and no collision or spawn selection for the
deleted IDs after reload. A surviving collider or selected disabled spawn is a
failure. Decision 2026-12-27, ctx-5eab745bb7b9, issue-4199383d09ad.
Allow compatible deletion when a live actor is included because the editor
can safely preserve the actor while applying the requested authored changes.

Decision 2026-12-30, ctx-ef57e4a29b98. Creators must be able to remove all
default spawns from a creation. Use absence in the complete map-local manifest
as deletion, preserving the shared GLB and ordinary Enabled toggles. Retaining
disabled entries for deletion leaves unwanted rows and allows accidental reuse.
The falsifier is a deleted row or spawn returning after save/reload, including
after deletion of the final inherited point.

#### R-MAP-EDITOR-UNDO-02 — One operation, one undo transaction
Every editable operation applies to all compatible selected objects and produces exactly one undo entry: rename, transform, material, UV, collision, visibility, enabled state, deletion, physical parenting, folder membership and spawn edits. Validation runs before mutation; failed operations leave map data, selection and world unchanged. Undo/redo restores authored map data, folder membership, selection when valid, and rebuilds geometry/collision once. Good events: one `map-editor.undo.applied`/redo record with transaction label and revision; selection preserved by stable id. Bad events: N selected objects create N undo entries, partial mutation on rejection, or undo loses selection/geometry.

#### R-MAP-EDITOR-LIVE-01 — Shared live authoring operations
GUI, terminal and Luau `editor.request` call the same validated MapEditor/MapConfigRegistry operations. Script-created, moved, renamed, deleted, enabled/disabled or visibility/collision-edited objects update Explorer through the registry revision without duplicate rows; selection is preserved by stable id when still valid and pruned with a diagnostic otherwise. Good events: bounded object lifecycle events and post-reload identity/count match. Bad events: duplicate rows, stale selection targeting another object, or Luau bypassing shared validation/undo.

#### R-COLLISION-OWNER-01 — Effective collision and owner attribution
Every collision triangle carries or resolves to one stable owner kind/id and source provenance through mesh creation, static union, covered-face removal and rebuilds. Deleted or `collision=false` GLB nodes, including open/non-closed geometry such as a two-triangle floor, are excluded consistently on client, headless server and snapshots; intentional collision-only geometry (`visible=false`, `collision=true`) remains collidable. Player/NPC contact events include contact point, normal, 0-based triangle index, solid id, owner kind/id and generation, with no per-query allocation. A toggleable overlay shows collision geometry and owners. Good events: `collision.actor-world` resolves contact to owner id; deleting `node:0` stops floor contact; intentional invisible collider reports its owner. Bad events: deleted floor still blocks, owner is `unknown` for authored/GLB geometry, or union/rebuild loses identity.

#### R-MAP-EDITOR-SPAWN-02 — Per-world inherited GLB spawn overrides
Implement the existing spawn manifest direction without modifying the shared GLB: map JSON records map-local spawn entries with source node identity, enabled, position/orientation and tags. A complete manifest excludes disabled inherited points from initial join, respawn, map change and NPC selection; legacy maps without a complete manifest retain raw-GLB fallback. Save/reload preserves overrides without duplicates; other worlds are unaffected; remote edits are server-authorized. Good events: server spawn selection records chosen id/source and disabled exclusions for join/respawn/NPC/reconnect/reload. Bad events: disabled spawn selected, GLB asset modified, duplicate manifest rows, or client-only edit changing server selection.

#### R-MAP-EDITOR-EXPLORER-PERF-01 — Measured Explorer and attribution budgets
Explorer projection is cached by registry/world revision and not fully rescanned every frame/input call; visible rows are virtualized. Bounded rate-limited window summaries record enumeration, invalidation/update, selection lookup and collision attribution p50/p95/max, memory and frame impact. Budgets are set from measured baselines before optimization and verified on small (`rpg2012`) and large worlds while preserving 240 FPS rendering / 60 Hz simulation viability. Good events: revision cache hits on unchanged frames; p95 within stated budget. Bad events: per-frame full scans, per-contact allocations, or unmeasured performance claims.

Decision log (2026-12-23, issue-dc2a22c7ef0a): choose existing `MapObjectGroup` for folders, `EditorObjectRef` + path resolver for identity, snapshot undo with one transaction wrapper, registry revision invalidation for Explorer, and parallel owner metadata on `CollisionMeshCache` because these preserve authoritative owners without a duplicate object database. Falsifiers are the bad events above: missing/changed identity, duplicate rows, cycle/transform loss, double undo, wrong contact owner, or disabled spawn fallback.

Decision log (2026-12-23, issue-e3ffc99a9dd8): keep logical object identity in
`R-MAP-EDITOR-PATH-01`, and expose a separate Copy Source Path for Script
attachments so VS Code opens the same project-owned `.luau` file used by the
in-game editor and runtime. Child scripts retain their map attachment identity
and parent; project script storage owns source text. This avoids maintaining
inline map JSON and a project script file as competing editable sources.
Falsifier: saving through either editor does not produce the same source hash
and runtime script ID.

### 2026-12-23 — Map Editor Boolean Geometry

Context: issue-20f3784f85bc. This is the first vertical slice: block minus/union sphere (including Boolean-of-Boolean), preview/cancel/apply, exact baked-mesh collision preservation, save/reload and undo/redo. Analytic parameters are preserved in the source tree; runtime collision uses the stored closed triangle mesh and is explicitly approximate on curved surfaces.

#### R-MAP-EDITOR-BOOLEAN-01 — Boolean preview, apply, history and persistence
Select a base block and an operand block, choose `boolean subtract <base> <operand>` or `boolean union <base> <operand>`, and preview the candidate. Preview replaces the two operands only in render geometry; it never mutates the map document, revision, undo history or collision mesh. `boolean_apply` revalidates and commits one new selectable block with a stable id, consumes the two operands, clears preview, and produces exactly one undo transaction; `boolean_undo`/normal undo restores both original blocks and redo restores the custom part. `boolean_cancel` clears preview with no history mutation. Saved maps store Boolean blocks under `boolean_parts` with geometry format version 2 and required feature `boolean_parts_v1`; a reader that does not support the declared version/feature rejects the map before replacing the active map. Good events: `map-editor.boolean.previewed` with `collision_changed:false`, `map-editor.boolean.applied` with new part id/mesh hash, `map-editor.boolean.cancelled`, `map-editor.undo.applied`/`map-editor.redo.applied`, and `map-authored-geometry.applied` after reload. Bad events: `map-editor.boolean.rejected` with stage/reason, or a preview saving/mutating collision/document state.

#### R-MAP-EDITOR-BOOLEAN-02 — Source retention and bounded evaluation
The complete Boolean expression tree is retained in the resulting custom part after Apply: primitive parameters, object transforms, operation order and per-node material names remain available for future Edit Boolean and repeated Boolean operations. Nested Boolean parts are evaluated from their canonical source tree, not from a sewn output triangle cache. Evaluation rejects unsupported shapes, non-finite transforms, cycles, excessive depth/node count, invalid/empty/no-change results, triangle cap violations and stale source/baked hashes. Sources must contain a valid `source_hash` and `mesh_hash`; map load extracts and validates every Boolean part's baked data before replacing the active map, and rejects unsupported versions/features or a changed/corrupt baked cache with `map.geometry-format.rejected` so the previous valid map remains active instead of silently dropping geometry. Good events: repeated `map-editor.boolean.applied` with increasing node depth and preserved hashes; `map.geometry-format.rejected` on corrupt loading and the prior map/collision remaining intact. Bad events: `map-editor.boolean.rejected` reasons for invalid input without changing the previous valid part, or a corrupt baked mesh loading and disappearing from render/collision.

#### R-MAP-EDITOR-BOOLEAN-03 — Full-fidelity collision and material behavior
Baked Boolean triangles are authoritative for both rendering and collision. Their solid ids are marked full-fidelity so collision vertex-cluster LOD, static solid union and covered-face removal do not erase or close authored holes or thin walls; concave Boolean solid containment is classified by signed volume rather than an AABB-center orientation heuristic that a hollowed center would invert. Client and headless server build the same triangles from the same validated baked mesh. Original faces retain their source material/UV; faces introduced by a cutter use the cutter material and deterministic projected UVs; later cuts retain earlier material assignments. Good events: `map-entity.loaded` with matching `content_hash_fnv1a64` on client/server, `map-authored-geometry.applied` on client/server with matching `collision_triangles` and saved Boolean `mesh_hash`, `collision.probe` showing open through-hole rays while surrounding solid rays report `inside_solid:true`, and stable player traversal. Bad events: visible hole is blocked in collision, server/client collision counts differ, phantom floor or NaN appears, or material assignment changes after save/reload.

Decision log (2026-12-23, issue-20f3784f85bc): choose a versioned source-expression tree plus validated baked closed mesh for the first slice because the current collision engine is triangle-based while analytic source retention preserves the exact primitive definitions for future analytic collision and Edit Boolean. Reject stale cached meshes at map-load time before swapping active state, and reject unsupported map geometry formats; mark Boolean collision solid ids as full-fidelity and classify their interior with signed volume so concave holes remain valid solids for containment. Falsifiers: a preview mutates authored data, Apply loses the source tree, a valid through-hole is blocked after reload, corrupt baked data is accepted or drops a previously valid part, or an unsupported format is silently accepted.

### Actor selection and transform follow-up — 2026-12-24

Rule R-MAP-EDITOR-AUTHORED-ACTOR-01. Placed actor previews retain authored
facing during Animate Rig. Viewport clicks select the nearest visible authored
limb through the existing attachment identity, with the actor root available
when no limb is hit. Explorer auto-reveal is configurable and expands ancestors
and scrolls to the selected row. Selection remains usable with reveal disabled.
Legacy placed actors without children offer an explicit undoable rig-children
creation action. Live network actors retain read-only authority.

Actor root rotation currently supports yaw. Limb transforms use their existing
local transform records. Full root scaling requires a separate contract for
runtime collision, animation, attachments and network replication before it can
be enabled. The editor must avoid showing an unsupported scale handle.

Decision: reuse the existing preview, attachment, selection and transform owners.
Reject a second hierarchy and camera-relative preview facing. Verify the same
actor ID before/after camera orbit, viewport limb selection, expanded and scrolled
Explorer rows, undo and save/reopen. Record selection and transform events with
the resolved IDs. Reject unsupported root scale without mutation.


### Actor GLB part conversion and Explorer presentation — 2026-12-24

Rule R-MAP-EDITOR-AUTHORED-ACTOR-01. Context ctx-d2e971343403,
issue-e449b56a4e8b. The desired actor editor exposes real, individually
selectable body parts with readable names such as head, torso, leftArm,
rightArm, leftLeg and rightLeg. A generic ActorLimb type alone is insufficient.
Model and part rows in Object Explorer display recognizable type icons with
text labels. Viewport selection and Explorer selection resolve the same part.

The conversion reads the existing model loader's node identities, mesh
geometry, bind/local transforms and hierarchy. Preserve source GLB bytes,
animation and skin weights. Store stable per-asset part bindings and per-actor
overrides through the existing authoring owners where possible. Resolve each
part's actual pivot and coordinate space; identical node origins do not imply
identical geometry or a usable pivot. Apply transforms once. A semantic role
may bind multiple mesh nodes. Six roles are convenient defaults and do not
limit arbitrary imported parts. Expose unmatched or ambiguous nodes and allow
explicit assignment. Never silently guess left/right from a posed world position.

The editor must show the same part identity through selection, local transform
editing, undo/redo and save/reopen. Runtime support must be demonstrated for
each supported override, with unsupported changes clearly marked. Existing
actors require an explicit, undoable binding or migration that preserves IDs.
Preview-only changes must be identified as such until runtime ownership exists.

Decision log — 2026-12-24. Record the user's requested named, editable parts and
Explorer icons. Prefer shared loader and attachment identities over a second
mesh database to preserve animation and saved references. Exact automatic
mapping policy, pivot generation for merged meshes, hierarchy presentation and
runtime collision/scale semantics remain open for review. Verify with rigid and
skinned assets, duplicate names/shared origins, viewport picks, transform
round trips and visible icons. A mismatched node, double transform, lost skin
weight, missing row or silent unsupported runtime change falsifies the result.


Decision log — 2026-12-24, issue-d5ecfe5fe7ec implementation.
Problem and evidence: actor creation produced six zero-transform ActorLimb
placeholders (first incorrect step in `ensureActorRigChildren`/`spawnActorModel`)
and preview/picking scanned only the six canonical `physicalBody.parts`, while
`abusivegirl3` has no skins and six rigid GLB nodes with distinct translations
and `monstergriever` has 19 mesh nodes. Chosen option: treat the loaded GLB
nodes and loader rest transforms as the single source catalog; bind one
`ActorPart` per mesh node (nested parent links by nearest mesh ancestor,
duplicate display names suffixed deterministically, arbitrary count/names) and
keep six names only as optional `role` shortcuts. Authored transforms are
absolute rest-space transforms relative to the nearest parent part with the
stored loader rest as zero-delta baseline, which preserves animation at
default binding. Pivot defaults to the center of the node's total mesh bounds
and stays editable; editing the pivot shifts parent-space position so geometry
does not jump. Ambiguous names remain creator-assignable; default binding uses
exact node identity/path, and legacy six-limb actors are upgraded in place with
unchanged IDs and undo retained. Alternatives rejected: keeping six fixed
channels or a second mesh/catalog database (duplicates source data and breaks
arbitrary/nested rigs); forcing a single combined pivot (wrong for duplicate or
shared origins); applying authored values as animation deltas (drifts from
saved rest pose). Chosen runtime scope for this pass is position/rotation on
editor preview and Play Test replica skeletons shared through
`src/entities/actor-part-transforms.*`; scale/collision/skinning runtime is
explicitly labeled unsupported and tracked by issue-95ed539d592d. Falsifier:
a zero-transform placeholder replaces a source node, a duplicate name collapses
two parts, default binding changes source animation, a pick selects a different
ID than Explorer, or runtime claims scale/collision/skinning support without
observed consumption. Proof: pinned scenario `map_editor_actor_glb_parts_v1`
asserts humanoid, griever 19-part, nested/duplicate/shared-origin fixture,
legacy migration, pivot/name/transform edits, undo/redo, save/reopen, pick
identity, Explorer icon screenshot, and runtime applied events.

Decision log — 2026-12-24, ctx-3c330259b08f, issue-d5ecfe5fe7ec.
The user confirmed actors support any number of parts. Six humanoid roles are
optional shortcuts. Arbitrary named parts and nested hierarchies must be
supported throughout binding, selection, editing and persistence. Include
non-humanoid actors and multiple meshes per part. Report resource limits
explicitly and reject invalid data without silently dropping parts. Verify an
actor with more than six parts and nested custom parts through save/reopen,
undo/redo and animation. Runtime support remains subject to the documented
ownership and proof for each edit.


### R-MAP-EDITOR-OBJECT-OPERATIONS-01 — Shared object operations

The Map Editor exposes a consistent set of operations for every kind available
through Add Object and for other selectable authored world objects. GUI,
Explorer drag/drop, terminal commands and Luau editor requests call the same
validated operation owner. Use existing map registries and kind-specific
runtime owners as storage and execution authorities. The common layer resolves
stable kind/ID references and dispatches to them.

For each kind, declare supported operations and relationships in the shared
registry. Cover create, inspect/select, rename, enable/visibility, transform,
parent/unparent, duplicate/delete, undo/redo and save/reopen as applicable.
Declare accepted parent kinds, whether it accepts children, spatial capability,
organizational membership and constraint endpoints separately. A kind with an
unsupported operation returns a specific reason without mutation. New Add
Object kinds require a capability declaration and coverage of every operation.

Explorer drop on a compatible spatial parent invokes the same parent operation
as commands. Dropping on a folder changes organizational membership only.
Dropping on root unparents or removes folder membership according to the
visible drop action. Show the intended action and rejection reason in the UI.
Rope endpoints remain distinct from hierarchy parents. Define which parent
frames a rope supports and how endpoint references behave before enabling it.

For spatial reparenting preserve the child's world transform by computing
inverse(new_parent_world) * old_child_world in the existing transform convention.
Reject singular or unrepresentable transforms without mutation. Validate
missing IDs, kind compatibility, cycles, permissions and constraints before
mutation. A successful action creates one undo transaction and updates the
registry revision; undo/redo restore relationships, transforms and selection.
Delete handles children and dependent constraints according to their owner
policy, and save/reopen retains stable references.

Evidence contract
- Record bounded operation results at the actual mutation or rejection owner,
  including kind/ID, parent before/after, revision, transaction ID, reason and
  measured world transforms where relevant.
- Verify each declared operation against independently read resulting state.
  Exercise GUI drag/drop and command/Luau paths with the same fixtures. Include
  rotated/scaled parents, cycles, missing IDs, folder membership, rope
  endpoints, undo/redo and save/reopen.
- A disabled or bypassed operation must fail the verifier. A rejected operation
  leaves data, selection and undo unchanged. Verify runtime effects through
  the owning subsystem and visible GUI state separately.

Decision log — 2026-12-24, issue-1fde7fee00b1,
source codex-general-object-operations-20261224.
The user requests general object operations for consistent authoring. Reuse
existing storage and runtime owners with shared validation and capability
routing. Current drag/drop handles folder organization only, while child
reparenting handles MapAttachment and ropes use separate endpoint records.
This contract is a target for implementation. Verify all registered kinds
through the operation matrix and live Explorer interaction.


### Universal authored hierarchy clarification — R-MAP-EDITOR-OBJECT-OPERATIONS-01

Every authored object exposed by Add Object can be a hierarchy parent and a
child of any other authored object, including Rope, Rod, Attachment and actor
parts. Support arbitrary nesting and multiple children with stable IDs.
Reject self-parenting, cycles, missing references and invalid transforms.
Explorer drag/drop on an object changes the hierarchy through the shared
operation. Folder membership remains an explicitly separate organizational
action. Show the intended action before committing a drop.

Actor limbs are general editable parts with an optional rig/GLB binding.
Their names, local transforms, pivots, hierarchy, selection and undo use the
shared part operations. Preserve the source rig, animation and saved IDs when
migrating legacy ActorLimb records. An actor can contain any number of parts.

Rope and Rod retain their independent endpoint references and constraint
owners while participating in the same hierarchy. Parenting a constraint
changes its hierarchy relationship and applicable coordinate frame. It does
not silently rewrite its endpoints. Define and verify how parent-frame edits,
endpoint movement and deletion affect the runtime constraint. Non-spatial
parents expose an inherited hierarchy frame so any valid child can be nested.

Decision log — 2026-12-24, issue-0ab11baa2e13,
source codex-object-hierarchy-clarification-20261224.
The user explicitly requests general parts and arbitrary parent/child nesting
for every authored object, including ropes and rods. Use one hierarchy
operation with kind-specific runtime dispatch. Verify mixed-kind nesting,
world-transform preservation, endpoint integrity, cycle rejection, undo,
save/reopen and actual Explorer drag/drop.

### Decision log — 2026-12-31, primitive-part actor UI and attached script editing

Context `issue-e449b56a4e8b` / `ctx-1048a126bcd1`. The bounded operator must
author a primitive-part actor through the real Map Editor UI rather than only
terminal commands. Map Editor now exposes root Add Object `Part Actor`
(`mapeditor_add_object_PartActor`), primitive ActorPart inspector fields
(shape, size, color, offset, collision toggle) as tracked text inputs, and a
Script child inspector with Add Script/Open Script. `commitActorFieldInput`
strips the full `"actorfield:"` prefix and a focused field commits/blurs sibling
fields; inspector buttons convert screen rects to design coords before
`uiButton`. `addActorChildForSelected("Script")` accepts an `AuthoredActor`
parent. Saving an `attach_<id>` buffer syncs the Script attachment `value` so
save/reopen preserves the source. Good evidence: tracked `Part Actor` click
emits `map-editor.actor.primitive.spawned`, typed fields emit
`map-editor.actor.model.field.changed`, invalid values emit
`map-editor.actor.field.rejected`, Add/Open Script emit
`map-editor.actor.script.added/opened`, save sync emits
`map-editor.actor.script.synced`, reopen dump retains parts and source. Bad
evidence: stale `value` on reopen, silent non-commit, selection loss on button
click or untracked text inputs. Proof: run `20261231_221119` 35/35 and run
`20261231_221858` two-client complete (evidence in
`docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md`).


### Decision log — 2027-01-01, playable primitive-part character and authored Tool

Context issue-e449b56a4e8b. An enabled AuthoredActor may set
player_character=true (Map Editor inspector toggle/ctor_field
player_character; only one allowed). Play Test skips spawning that actor as an
NPC duplicate; clients bind the local Player and remote ENTITY_PLAYER
replicas to the same authored primitive hierarchy via ActorParts::buildPrimitiveRig
and emit client.player.primitive.bind. Server Luau animation claims the
player actor id (6-limb rig) and replicates poses to both clients. Authored
Model/Tool/Script children execute through the existing item/script
owners; server on_attack callbacks observe accepted AttackRequests because
server attack counters reset at end of publish, not before the Luau phase.
Good events: map-editor.actor.field.changed player_character,
client.player.primitive.bind built true parts 6,
playable_character.anim.claim/pose, primitive_tool.use wound/heal, tool
HUD gui.rendered on both clients. Bad events: duplicate playable actor,
player/remote replica avatar fallback, on_attack silently missing, dry-fire
without weapon. Proof runs 20270101_003028 (38/38) and 20270101_004053
(11/11), generation 1780; evidence
docs/evidence/playable-character/20270101-playable-primitive-character-proof.md.
Open: collision=false consumption, server per-part collision parity, residual
avatar hair cosmetic on primitive bind.

### R-MAP-EDITOR-LIVE-PART-01 — Live editable Parts, exact picking and stable unanchoring (2027-01-01)

Context `issue-5810e023e925`, user contexts `ctx-c1add7e4095c` and the
preceding live-parts mission. One authored Part has one stable object ID from
Map Editor through Play Test, constraints, scripts, save/reopen and
multiplayer. Editing position, rotation and size updates the authored record
once through the shared operation owner and is reflected by render and
collision owners; rejected non-finite or non-positive edits leave the previous
valid state intact.

Picking: bounding volumes are broad phase only. The final hit uses the same
authored shape triangles as render/collision (`buildAuthoredBlockWorldTriangles`
/ `mapBooleanTriangles`), so a ray through empty bounding-box space beside a
cone, sphere, cylinder or wedge is a miss, holes stay open, and the selected ID
is the hit surface. Selection outlines/gizmo handles may still use a bounding
frame.

Anchoring: while the Map Editor is in editing mode the authored static preview
is the only representation; no second simulated/rendered runtime body exists.
While simulation is active (Play Test or editor Play), an unanchored enabled
colliding Part is mapped explicitly to one runtime body:
`persistenceId = "authored-block:" + authored_id`, `networkId = runtime_body_id`.
The mapping is recorded by `map-editor.authored.body.spawned` with authored ID,
runtime body ID, network ID, shape, transform, anchored and collision state.
The runtime body uses the authored shape triangles (box/sphere analytic when
exact, otherwise `PhysicalEntityShape::TriangleMesh` with the shared local
triangles) so dynamic render and collision match the authored Part rather than
a crate fallback. Authored transform/size edits while simulating update the
same runtime body ID and emit `map-editor.authored.body.updated`. Re-anchoring,
deleting or disabling removes exactly that body but keeps the authored ID
(`map-editor.authored.body.removed`); static geometry returns. Repeated toggles
never create duplicate bodies. Constraint endpoints stay stable authored IDs.

Good events: `map-editor.pick` at the surface distance; `map-editor.authored.body.spawned`,
`map-editor.authored.body.updated`, `map-editor.authored.body.removed`;
`editor.runtime.spawned` with authored entities; `editor.constraint.sample`.
Bad events: `map-editor.pick` on empty bounding-box space; duplicate runtime
bodies for one authored ID; static and dynamic collision copies active together;
box fallback for cone/sphere/cylinder/wedge; stale body after re-anchor;
non-finite transform accepted.

Decision log (2027-01-01, issue-5810e023e925): gate authored dynamic body sync on
active simulation instead of running it during Map Editor editing, map
non-box authored shapes through `PhysicalEntityShape::TriangleMesh` using the
shared triangle generator, and render that triangle mesh directly. Reuse
`MapConfigRegistry`, `MapEditor`, `PhysicalEntitySystem` and `ConstraintSystem`
without adding a parallel registry, transform store, or physics engine.

Falsifier: a click inside a cone/sphere/wedge bounding box but outside its
surface selects it; unanchoring in editor creates a second visible body;
Play Test renders a cone as a crate box; re-anchoring leaves a body or loses
the authored ID; two clients disagree on the mapped body's authoritative pose.
