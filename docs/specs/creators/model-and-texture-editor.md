# In-game model and texture editor

Status: **DRAFT — for review. No implementation is authorized until this spec is
agreed.**
Owner: creator tools / asset pipeline. Companions:
[3d models](../creator-tools/3d-models.md) (intent note this replaces),
[map entity editor](../entity-editor/entity-editor.md) (GLB overrides and
material assignment),
[materials and surface sounds](materials-and-surface-sounds.md) (appearance and
surface identity),
[avatar editor](../avatar/avatar-editor.md) (per-part body color),
[monster authoring](monster-authoring.md) (rig, attacks, animation timeline),
[animation editor](../animations/animation-and-weapon-pose-editor.md)
(animation/IK/pose/hitbox GUI),
[world projects](../world-projects/world-projects.md) (package and versions).

## Purpose

Let a creator build a 3D model from primitives or a default actor, import a
model, edit its mesh points/edges/faces and rig, assign textures and materials,
preview it on a real actor, and save/export the result — entirely inside
MiMITA, without leaving the game to see the result. Imported Blender/glTF rigs
and animations use the same editable project and preview path as in-engine
content.

This spec owns the **model/texture authoring surface and its document model**.
It does not own material appearance data (materials spec), animation clips
(animation editor), monster attack data (monster authoring), or collision
physics (collision owners).

## Scope / does not

Does:

- create primitive-based models and import/validate supported model packages
  into an avatar or entity asset folder without destroying the source file;
- create a starter actor from the default rig, or build a new mesh and rig from
  primitives;
- edit arbitrary mesh topology in point, edge, and face selection modes,
  including transform, add, duplicate, extrude, inset, bevel, merge, split, and
  delete operations, with undo/redo and stable element identities;
- use Object, Vertex, Edge, Face, and Bone selection modes in the in-game
  viewport and hierarchy; pressing A selects all visible/selectable targets in
  the current mode, and the selection count and mode remain visible;
- organize objects in an outliner with folders/collections and transform
  groups; folders organize without changing geometry, while group parenting is
  explicit and preserves each child's local transform;
- edit each object's origin/pivot and local/world transform independently;
- create and parent arbitrary rig bones, bind mesh vertices to bones, and edit
  skin weights so multiple arbitrary parts move together under animation;
- show the node tree, meshes, part names, transforms, and warnings;
- edit vertices with snapping and face-constrained dragging; weld parts; group
  selected parts with Ctrl+J; and ungroup them again while preserving stable
  part and attachment identities;
- map nodes to semantic parts (six body parts plus render-only/attachment
  roles) and choose a collision representation per part;
- import image textures, assign them per part/face, and edit the assignment's
  UV scale/rotation/offset;
- paint texture layers on a live model and edit which faces use each layer;
- compose material layers (base color + ordered overlays) through the material
  registry;
- preview on a spawnable actor, save a revision, undo/redo, fork the model, and
  export/import a portable package;
- report every step through bounded events (below).

Does not:

- replace Blender's entire application or workspace model;
- own damage, hitbox timing, movement, or collision response;
- replace the avatar editor's per-part color UI (it calls the same material
  assignment);
- redefine the GLB parser or the runtime pose stack.

## Spec as a magic wand

Desired behavior: a creator can import a model with a texture, map its parts,
assign and tune materials/UVs, save it, restart, and see the exact same look and
part mapping — with no gameplay change and no file loss. Engineering chooses the
mechanism (loader, document store, atlas layout, upload strategy). If every good
event below is observed with its fields, no bad event appears outside a defined
failure path, and the creator confirms the visual result, this spec is
implemented.

## Evidence contract

All events use the common envelope in
[network event contract](../networking/network-event-contract.md) and are
bounded (edge or sampled), never per frame.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `model.editor.opened` | editor document opens | `document_id`, `source_path`, `revision`, `mode` | the editor has one identified document, not ad-hoc state |
| `model.editor.selection.changed` | selection or selection mode changes | `document_id`, `selection_mode`, `target_kind`, `selected_count`, bounded `target_id_sample`, `revision` | viewport and hierarchy selection refer to stable targets |
| `model.editor.hierarchy.changed` | folder, collection, or transform-group edit commits | `document_id`, `operation`, `folder_id`, `group_id`, `affected_count`, bounded `target_id_sample`, `revision` | organization and transform parenting are saved distinctly |
| `model.import.completed` | GLB import validated and staged | `document_id`, `source_path`, `source_hash`, `node_count`, `mesh_count`, `part_count`, `warnings` | the import succeeded and the source was preserved |
| `model.part.mapped` | node mapped to a semantic role | `document_id`, `node`, `part`, `collision` | part identity is authored, not inferred from filename |
| `model.mesh.operation` | topology edit commits | `document_id`, `operation`, `element_kind`, `affected_count`, bounded `element_id_sample`, `vertices_before/after`, `edges_before/after`, `faces_before/after`, `revision`, `topology_hash` | point/edge/face edits change the actual saved mesh |
| `model.rig.bone.saved` | bone or parent relationship changes | `document_id`, `rig_id`, `bone_id`, `parent_bone_id`, `revision` | arbitrary hierarchy is authored and stable |
| `model.rig.weights.saved` | vertex skin weights change | `document_id`, `rig_id`, `bone_id`, `vertex_count`, `unweighted_count`, `invalid_count`, `revision` | mesh deformation is bound to the intended rig |
| `texture.imported` | image decoded and registered | `document_id`, `texture_id`, `path`, `width`, `height`, `bytes`, `format` | the texture is real and its cost is known |
| `texture.assigned` | texture/material assignment changes | `document_id`, `target_kind`, `target_id`, `texture_id`/`material_id`, `face`, `uv`, `revision` | per-face/part assignment is explicit and revisioned |
| `material.uv.changed` | UV transform edits | `document_id`, `target_id`, `scale`, `rotation_deg`, `offset` | UV is stored per assignment, not baked into the asset |
| `model.editor.preview.started` | preview actor spawned | `document_id`, `actor_id`, `revision` | preview uses the real render/pose path |
| `model.editor.saved` | save succeeds | `document_id`, `revision`, `path`, `content_hash`, `part_count`, `texture_count` | the document round-trips durably |
| `model.editor.exported` | portable package written | `document_id`, `revision`, `path`, `bytes`, `content_hash` | the model can leave MiMITA |
| `model.editor.undo` / `.redo` | history step | `document_id`, `from_revision`, `to_revision` | edits are reversible revisions |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `model.import.rejected` | unreadable/unsupported input | `path`, `reason`, `detail` | the import must not half-apply |
| `model.part.unmapped` | imported node has no role | `document_id`, `node`, `mesh` | the model is not usable as a body until mapped (render-only is allowed) |
| `model.import.duplicate_node` | duplicate/missing semantic nodes | `document_id`, `nodes` | the loader must not guess |
| `model.mesh.operation.rejected` | invalid topology operation | `document_id`, `operation`, `element_ids`, `reason`, `revision` | invalid edits leave the last valid mesh intact |
| `model.rig.invalid` | missing parent, cycle, or invalid weights | `document_id`, `rig_id`, `bone_id`, `reason` | malformed rigs cannot publish |
| `texture.decode.failed` | image unreadable/unsupported | `texture_id`, `path`, `reason` | no silent fallback that looks authored |
| `texture.upload.over_budget` | upload exceeds the per-frame slice | `texture_id`, `upload_ms`, `budget_ms` | the editor is stalling the frame |
| `material.asset.missing` | referenced texture/material absent | `document_id`, `target_id`, `reference`, `fallback` | authored data is incomplete |
| `model.editor.save.rejected` | validation or conflict | `document_id`, `reason`, `revision`, `detail` | last valid revision stays active |
| `model.editor.document.stale` | on-disk revision changed underneath | `document_id`, `loaded_revision`, `disk_revision` | concurrent edits are detected, not overwritten |
| `model.editor.gameplay_state_changed` | any collision/damage/movement delta while previewing | `document_id`, `field`, `before`, `after` | **must never fire**: preview is presentation-only |

### Accuracy indicators

- Save → reload → `model.editor.saved.content_hash` is identical and part/node/
  texture counts match exactly.
- Mesh operations preserve valid references: every edge endpoint and face
  index resolves to a live vertex; topology counts and stable IDs round-trip
  through save, reopen, undo/redo, and supported export/import.
- `A` selects every visible/selectable target of the active mode and no targets
  from other modes; the reported count matches the selected stable IDs. Folder
  operations do not change topology or local transforms; group operations
  preserve the saved parent/child transform result.
- Object origins and local/world transforms round-trip exactly through save,
  reopen, undo/redo, and portable export/import.
- Every skinned vertex has normalized weights within the declared numeric
  tolerance; parent-child transforms produce the same sampled world pose in the
  editor and runtime.
- `model.part.mapped` covers 100% of nodes declared semantic; unmapped nodes are
  render-only and counted.
- Assigned UV values round-trip with zero drift (store numbers, not re-derived).
- Per-face texture assignment resolves to exactly one visible texture per face.
- Texture decode and upload run off the fixed 60 Hz tick; measured upload slice
  stays within budget.
- Preview tick sampling equals the authored animation/texture state at that tick.

## Current state (facts)

- `docs/specs/creator-tools/3d-models.md` is a 28-line intent note: in-game
  modeling, import/export anywhere, no subscription. It has no data model and is
  superseded by this spec for scope; keep it as the intent reference.
- The map editor supports GLB object overrides and a material-assignment data
  layer (`entity-editor.md` "GLB object overrides", "GLB material assignment
  (data exists; the editor applies it through this document revision)").
- The avatar editor owns per-part body color/face data (`avatar.json`,
  `setPartColor`); the authored per-part color is not yet wired to every render
  path (`outfitPartColors` is unpopulated). This spec must route per-part color
  through the material registry, not a parallel color field.
- `config/materials.json` currently stores **destruction** properties (density,
  strength, cut resistance) by material id; appearance data does not exist yet.
  Appearance must extend the same identity without changing destruction fields.
- The GLB loader normalizes player-model node transforms and already reports
  `avatar.model.normalized-node` / `raw-node`; semantic parts are the six body
  parts (`head`, `torso`, `leftArm`, `rightArm`, `leftLeg`, `rightLeg`).
- The game module boundary is host-owned document services plus a presentation/
  input UI (map editor precedent); there is no second runtime.
- The network receive buffer is currently 32768 B and `SnapshotPacket` exceeds
  it; this spec must not add per-edit network payloads. Sharing happens through
  world-project content blobs, not live snapshots.

## Terms

- **Asset**: the imported source model plus its textures, stored under an
  avatar/entity folder.
- **Document**: the editable project over an asset (part map, assignments, UVs,
  collision choices) with a revision and undo history.
- **Part**: a semantic body role, or a render-only/attachment role.
- **Material**: a stable appearance id owned by the materials spec.
- **Assignment**: (target kind, target id, face) → material/texture + UV
  transform.
- **Face**: a renderable primitive group that can carry its own assignment.
- **Content hash**: the hash used to detect stale documents and to share.

## Design

### Entry and modes

One editor document per open asset, reachable from the Avatar Editor
(`Import Model`), the Map Editor GLB inspector, and a monster draft. Modes:
**Rig**, **Model**, **Texture/UV**, **Material**, **Preview**. The editor is a
mode inside the existing editor shell (map/avatar), not a new application.

Model mode has Object, Vertex, Edge, and Face selection; Rig mode adds Bone
selection. The viewport and outliner share selection by stable object, element,
and bone ids. The outliner can create, rename, nest, and move folders and
transform groups. A folder changes organization only. A transform group changes
parentage and exposes each child's local transform. `A` selects every visible
and selectable item in the active mode; hidden or locked items are excluded and
the selection count is shown. The creator can set each object's origin/pivot
and edit its local or world position, rotation, and scale without applying that
transform to unrelated objects.

### Import

1. Choose a GLB. Validate container, meshes, node count, part names, and size
   limits before staging anything.
2. Copy the source into the asset folder (never overwrite an existing file);
   record `source_hash`.
3. Show the node tree, meshes, transforms, duplicate/missing-node warnings, and
   texture slots. Unmapped nodes are render-only by default and counted.
4. Rig mode preserves the complete imported bone hierarchy and skin weights.
   Stable bone IDs and parent IDs are editable; the six semantic body roles are
   convenience mappings, not a limit on animatable bones. Each collidable part
   chooses a collision representation independently from its render mesh.
   Attachment nodes carry stable socket names (`hand_right`, `muzzle`,
   `attack_origin`, …) so weapon pose and attack attachment target the same node.
5. In-engine rig mode can create, rename, parent, and weight arbitrary bones.
   Every vertex's normalized weights are saved with the rig; an explicitly
   unweighted vertex is reported rather than silently assigned to a bone.

### Model mode

Node position/rotation/scale deltas, visibility, and part role are stored in the
document over the imported asset. Mesh topology edits are validated operations
against stable vertex/edge/face identities and produce a revisioned editable
mesh; rig and skin-weight edits are revisioned with it. The source GLB bytes
never change. This keeps export and re-import deterministic and lets a creator
reset or undo an edit.

### Texture/UV mode

- Import PNG/JPEG textures (bounded dimensions and bytes); register by
  `texture_id`; show size, memory, and a preview.
- Select a part/face and assign a texture or material. The assignment stores
  `material_id`, optional face selector, and UV transform (`scale`, `rotation`,
  `offset`).
- Assignments are resolved through the material registry so a block face, a GLB
  part, and an avatar part can share one material id.
- The UV editor edits the **assignment**, never the source asset UVs; existing
  values are preserved when adding a texture or layer.
- Material mode edits base color, ordered layers, opacity, and surface id owned
  by the materials spec; this spec only supplies targets and preview.
- Texture layers are painted on the live model and assigned per face through
  undoable document revisions.

### Preview

Preview spawns one actor on an isolated local test area using the same render and
pose path as gameplay, with pause/reset and revision display. Preview must not
spawn a permanent map entity or touch a public session. A `Play Test` handoff may
promote the document into a local world project revision.

### Save, undo, export

- Edits accumulate in memory with undo/redo; `model.editor.saved` writes one
  atomic revision (temp file + replace) and keeps the last valid revision on any
  failure.
- A changed on-disk content hash while editing is `model.editor.document.stale`
  — the editor must not silently overwrite another creator's save.
- Export writes a portable package (asset + document + textures) with a content
  hash; imported packages are re-validated, never trusted.

### Authority and live application

Local editing and local Play Test are host-owned. A shared session receives only
the resulting **assignment revision** through the world-project/override path;
the server validates it and applies at a safe fixed-tick boundary. A late joiner
resolves the current revision before presenting the asset. No editor action
changes collision, damage, or movement.

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| document revisions, undo, save, export | host document service (this spec) |
| source asset bytes and import validation | asset loader |
| material identity, layers, base color, surface | `materials-and-surface-sounds.md` |
| per-part body color UI | avatar editor, routed through materials |
| UV/render sampling | render owner; editor previews the same values |
| collision geometry | collision owner; editor selects a representation |
| animation clips and joints | animation editor / monster authoring |
| shared distribution | world projects (content-addressed blobs) |

Application order: validation → stage → atomic replace → reload at a fixed-tick
or load boundary → client resolve. Never apply a half-valid document.

## Failure modes

- Corrupt/unsupported GLB: reject with one event, keep the previous asset.
- Missing/duplicate semantic node: allow rig with render-only defaults, list the
  warning in the clip/part UI; block "monster ready" status only.
- Texture too large or undecodable: reject that texture; keep the assignment
  unresolved and visible as missing, never substitute a different texture.
- Stale document: refuse the save, offer reload/diff.
- Undo across a save: undo restores a new revision; history is append-only.
- Export partial: write nothing until all files are staged; on failure keep the
  previous package.

## Performance budgets and evidence

- Import/decode/upload happen off the fixed 60 Hz tick.
- Textures/materials resolve from cache by id+revision; no JSON parse or image
  reopen per draw or per tick.
- Uploads are sliced (proposed ≤ 8 ms per frame from the editor budget) and
  report `texture.upload.over_budget` when exceeded.
- Bounded limits (proposed, tune in review): ≤ 32 MB per imported GLB,
  ≤ 2048×2048 and ≤ 8 MB per texture, ≤ 8 layers per material, ≤ 64 materials
  per document.
- Document save/export is measured and reported; no network payload per edit.
- Evidence: `model.editor.saved` timing, upload slices, resolved-cache hit rate
  (sampled 1 Hz), and preview frame cost.

## Acceptance

1. Import a multipart GLB with a texture; node tree and warnings are correct and
   the source file is byte-identical afterwards.
2. Map all six parts and one attachment; save, restart, reopen: part map and
   content hash match, and an unmapped node remains listed as render-only.
3. Assign a wood material to one face and a second layer to another; edit UV
   scale/rotation; save/reload shows identical values and identical look on the
   preview actor and in a level.
4. A bad texture and an unknown material each produce one rejection/missing
   event, keep the last valid look, and do not change collision or damage in the
   same run.
5. Save while a second writer changed the file: `model.editor.document.stale`,
   no overwrite, last valid revision intact.
6. Export, delete the working copy, re-import the package: same content hash and
   same visual result.
7. Human visual acceptance of the model, texture, and UV result is recorded
   separately from the events.
8. In the live GUI, exercise Object/Vertex/Edge/Face/Bone selection and `A` in
   each applicable mode; verify visible counts and stable ids. Create a folder
   and a transform group, move objects between them, edit an origin and local
   transforms, save/reopen, and verify hierarchy and transforms round-trip.
   `model.editor.selection.changed` and `model.editor.hierarchy.changed` must
   identify the observed operations without changing topology for folders.

## History: attempts and related regressions

- 2026-11-17: `3d-models.md` recorded the "Blender-like, import/export anything,
  no subscription" intent. No implementation followed.
- Map editor GLB overrides established the node/part property surface; material
  assignment is a data layer without a picker/UV UI.
- The avatar per-part color path exists in data but is not rendered everywhere;
  the fix is to route through the material registry, not to add a color field.

## Implementation questions tracked by the RPG issue

Brush controls, texture memory/compression, collision representation defaults,
portable export encoding, and undo-history storage are implementation choices
for `issue-f671d8d149fd`. The target remains in-game model/vertex/texture
authoring, non-destructive source preservation, reversible revisions, and
portable round-trip; implementation choices must preserve those outcomes.

## Review checklist

- [ ] Read `materials-and-surface-sounds.md`, `entity-editor.md`,
      `avatar-editor.md`, `monster-authoring.md`,
      `animation-and-weapon-pose-editor.md`, `world-projects.md`.
- [ ] Confirm event names/fields against the network event envelope.
- [ ] Confirm no gameplay/collision authority is introduced.
- [ ] Confirm the packet budget is respected (no per-edit snapshot payloads).
- [ ] Confirm the source asset is never overwritten and failures are atomic.
- [ ] Track engineering questions and implementation dependencies in
      `issue-f671d8d149fd`; do not narrow this target to match a phase.

## Complete authoring flow

The same in-game editor supports primitive/default-actor construction, import,
point/edge/face topology editing, arbitrary rig and skin-weight editing,
animation-ready node/socket mapping, grouping/welding, texture painting,
material/UV assignment, preview, save/reopen, undo/redo, fork, and portable
export/import. All edits are
non-destructive document revisions over their source assets. A weapon, monster,
or world model can be created from primitives or imported and revised without
leaving MiMITA. The RPG implementation order and status live in
`issue-f671d8d149fd`; no authoring capability above is deferred from this
target.

## Decision log

- 2026-11-29 — Historical limited-scope decision, superseded by the 2026-12-08
  and 2026-12-13 decisions below: the target then excluded freehand painting
  and mesh editing. It no longer limits the complete authoring target.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-11-29 — source assets are never rewritten; edits are document deltas over
  the imported bytes. Rationale: deterministic export, safe undo, no data loss.
- 2026-12-08 — the in-game authoring target includes vertex editing, snapping,
  face-constrained dragging, grouping/ungrouping, and live texture painting.
  This supersedes the earlier decision to exclude vertex editing and defer
  painting. Rationale: creator-built weapons and monsters must be editable and
  forkable in-game; the RPG issue records implementation order.
  Context `ctx-1e88c5f7b76c`, issue `issue-f671d8d149fd`.
- 2026-12-13 — the in-game model target includes arbitrary point/edge/face
  topology editing, primitive and default-actor starts, and editable arbitrary
  bone hierarchies with skin weights. Six semantic body roles remain shortcuts,
  not a limit on parts or bones. Rationale: creators need to build and animate
  complete game assets in MiMITA rather than being restricted to imported fixed
  body parts. Evidence/context: `issue-f671d8d149fd`.
- 2026-12-14 — this specification describes the complete desired model editor,
  including topology editing, rigging, animation-ready assets, save/reopen, and
  portable project export/import. It is not an implementation schedule; ordered
  delivery and current gaps belong only in the linked issue. Rationale: the
  target must describe the full creator outcome from the beginning.
  Evidence/context: `issue-f671d8d149fd`.
- 2026-12-14 — the in-game model editor includes an outliner, folders,
  transform groups, mode-specific selection and select-all, independent object
  origins, and local/world transforms. Folders organize assets without changing
  geometry; transform groups own explicit parent-child transforms. Rationale:
  the user requested the practical Blender-style selection and hierarchy flow
  as part of the full editor target. Evidence/context: `issue-f671d8d149fd`.

## Map editor Part appearance cross-reference — 2026-12-18

The Map Editor Part appearance inspector and compositing contract are specified
in `docs/specs/entity-editor/entity-editor.md` (`R-MAP-EDITOR-APPEARANCE-01`
through `R-MAP-EDITOR-UV-TOOL-01`). Shared material/asset identity and ordered
layers remain owned by this model/material surface and the materials spec; the
map editor must reuse them rather than create parallel appearance storage.
