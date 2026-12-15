2026 12 15 1205 jorj

this mkae it liek krita
and blender
how u can do animations
but
pla testing is neededdddd ehre
sothat we can get super duper good flow of it 
so that u can maek cool aniamtions 
and its like
intuitive 


# Image editor and shared painting surface

Status: **DRAFT — for review. No implementation is authorized until this spec is agreed.**
Owner: creator tools / image documents. Companions: [in-game model and texture editor](model-and-texture-editor.md), [materials and surface sounds](materials-and-surface-sounds.md), [Creator Studio](../creator-tools/creator-studio.md), [world projects](../world-projects/world-projects.md), and [asset management](../../operations/asset-management/asset-management.md).

## Purpose

Define MiMITA's general-purpose 2D image editor as a familiar, Krita-like raster painting workspace. The editor is both a complete image tool people can open directly and a reusable painting surface that other MiMITA tools can open with a particular image or texture.

The same canvas, brush, selection, layer, color, undo, and save behavior is used for ordinary drawings, game art, UI images, and textures. A model editor may add UV and 3D preview context around that shared painting surface; it does not create a separate paint engine.

## Scope / does not

This spec owns the user-visible 2D image document and painting interaction: canvas navigation, pixel edits, layers, brush tools, selections, image import/export, and document history.

It does not own mesh geometry, UV generation or assignment, model-part mapping, material identity, runtime texture sampling, rendering algorithms, or Blender's scene/model editing. Those concerns remain with the companion owners listed above.

## Evidence contract

Proposed bounded events use the common envelope in [network event contract](../networking/network-event-contract.md). Events are emitted on document/tool transitions or sampled at no more than 1 Hz, never once per brush dab or pixel.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `image.editor.opened` | A new or existing document opens | `document_id`, `project_id`, `path`, `revision`, `entry_point` | The workspace has one identifiable image document and records whether it was opened directly or by another editor. |
| `image.document.imported` | An image is decoded into a document | `document_id`, `source_hash`, `format`, `width`, `height`, `color_profile`, `bit_depth` | Imported pixels and their interpretation are known. |
| `image.edit.committed` | A user action creates one undoable revision | `document_id`, `revision`, `operation`, `dirty_bounds`, `layer_id` | The edit is represented as a reversible document change. |
| `image.document.saved` | A document revision is durably saved | `document_id`, `revision`, `path`, `content_hash`, `width`, `height`, `layer_count` | Save persisted the exact editable document. |
| `image.document.exported` | A flattened or layered output is written | `document_id`, `revision`, `path`, `format`, `content_hash`, `width`, `height` | The image can be used outside its editor project. |
| `image.editor.undo` / `image.editor.redo` | History moves between revisions | `document_id`, `from_revision`, `to_revision` | Undo and redo restore the intended document state. |
| `image.texture.session_opened` | A model editor opens an image in painting context | `document_id`, `asset_id`, `texture_id`, `uv_set`, `projection_mode` | The image editor is editing the model editor's identified texture through shared document ownership. |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `image.document.decode_failed` | An input cannot be read | `path`, `format`, `reason` | The input was rejected without replacing an existing document. |
| `image.document.save_failed` | A revision cannot be written | `document_id`, `revision`, `reason` | The last valid on-disk revision must remain intact and unsaved changes stay visible. |
| `image.document.stale` | Another writer changed the document | `document_id`, `loaded_revision`, `disk_revision` | A conflicting save was detected rather than silently overwritten. |
| `image.history.revision_missing` | Undo/redo references unavailable history | `document_id`, `revision`, `operation` | History integrity failed; the editor must preserve the current valid image and report the gap. |
| `image.texture.projection_mismatch` | A model-space stroke and resulting texture pixels disagree beyond tolerance | `asset_id`, `texture_id`, `uv_set`, `max_pixel_error`, `affected_triangles` | UV projection or seam handling is incorrect. |
| `image.editor.frame_over_budget` | Painting or canvas presentation exceeds its agreed editor budget | `document_id`, `operation`, `elapsed_ms`, `budget_ms` | Editing work is disrupting interactive use or the game. |

### Accuracy indicators

- Save, close, and reopen preserve the editable document hash, layer order, visibility, blend settings, and pixel values exactly at the document's declared precision.
- Undo followed by redo returns to the same document content hash and active selection/tool state.
- A brush stroke painted on a 3D surface maps back to the same texels when viewed in 2D, within the reviewed pixel tolerance; mirrored, overlapping, and seam-crossing UVs have explicit test cases.
- Exported texture dimensions and color interpretation match the selected export settings; no silent resize, channel removal, or color-profile conversion occurs.
- The editor records interaction latency and frame cost under a fixed image size, layer count, brush size, and zoom workload. Numeric targets remain proposed until measured on supported hardware.

## Current state and facts

- `docs/specs/creators/model-and-texture-editor.md` already owns model texture import/assignment, UV assignment, and painting on a live model. It currently does not define a standalone Krita-like 2D painting application or shared image-editor API.
- `docs/specs/creators/materials-and-surface-sounds.md` owns material identity, appearance layers, and surface identity. It explicitly excludes per-texel painting.
- Existing image-related code includes `src/host/host-image-decode.cpp`, `src/host/host-image-decode.h`, `src/avatar/avatar-editor-image.cpp`, `src/avatar/avatar-editor-image.h`, `src/world/texture-store.cpp`, `src/world/texture-store.h`, `src/map/texture_manager.cpp`, and `src/map/texture_manager.h`. These are decode, storage, display, or runtime texture owners; none is yet established here as a complete layered image document and paint engine.
- This spec records the target and ownership boundary. It does not claim these capabilities are implemented or that the current code has been fully reviewed.

## Existing owners / reuse map

| Concern | Existing owner or required owner |
|---|---|
| Host-side image decoding | `HostImageDecode` in `src/host/host-image-decode.cpp`; reuse for validated decoding where it supports the needed formats. |
| Runtime texture storage and lookup | `TextureStore` in `src/world/texture-store.cpp` and `TextureManager` in `src/map/texture_manager.cpp`; these remain runtime asset/texture owners, not editor documents. |
| Avatar preview image surface | `src/avatar/avatar-editor-image.cpp`; review and reuse applicable canvas/UI pieces, but do not assume it owns general raster editing. |
| Image document, layers, pixel edits, undo/redo, import/export | No complete owner identified in this spec review; this spec proposes one shared image-document service. |
| Model import, UV editing, model preview, model-to-texture projection | `docs/specs/creators/model-and-texture-editor.md`; model editor owns the mesh and UV context and calls the shared image surface. |
| Material identity and runtime sampling | `docs/specs/creators/materials-and-surface-sounds.md` plus the runtime render/texture owners. |
| Project folders and revisions | The owning project provider; image editor stores the image document in its project and must not invent a second project/version system. |

## Terms

- **Image document:** an editable raster image plus its dimensions, color interpretation, layers, selections, and revision history.
- **Painting surface:** the reusable canvas and editing tools opened by the image editor or invoked by another editor.
- **Texture asset:** an exported or project-linked image consumed by a material or model.
- **UV set:** a model-owned mapping from surface coordinates to texture coordinates. The image editor may display UV guides but does not author mesh UVs.
- **Projection context:** the selected model, mesh, material slot, texture, UV set, and projection options supplied by the model editor while painting on a 3D preview.
- **Flattened export:** a rendered image output; it does not replace the layered source document.

## Rules

### R-IMAGE-DOC-01 — One editable raster document

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | image editor and callers | `image-editor.md`; proposed image document service | - | 2026-12-08 |

Every image opened for editing has one stable document id, revision, source link, and pixel interpretation. Callers pass a document reference and context; they do not copy pixel state into a parallel editor-owned document.

Numbers: `proposed:image_editor_max_dimension_px`, `proposed:image_editor_max_decoded_bytes`, `proposed:image_editor_interaction_budget_ms`.

Good events: `image.editor.opened`, `image.edit.committed`, `image.document.saved`.
Bad events: `image.document.save_failed`, `image.document.stale`, `image.history.revision_missing`.
Falsifier: two editor surfaces show different pixels for the same document id and revision, or save/reopen changes the declared document content.
Pending: `issue-2fdc23e19756`.

### R-IMAGE-PAINT-01 — Shared paint behavior

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | 2D images and texture painting | `image-editor.md`; model/texture integration in `model-and-texture-editor.md` | - | 2026-12-08 |

Brushes, erasers, selections, color selection, layers, undo/redo, and canvas navigation have the same meaning whether the user opens a normal image or paints on a model texture. Model-space paint changes the linked image document through its UV projection context.

Numbers: `proposed:image_editor_brush_sample_tolerance_px`, `proposed:image_editor_undo_roundtrip_pixel_error`.

Good events: `image.edit.committed`, `image.texture.session_opened`.
Bad events: `image.texture.projection_mismatch`, `image.editor.frame_over_budget`.
Falsifier: an equivalent brush operation produces different image edits because the model editor uses a separate paint implementation, or the 3D stroke cannot be located at the corresponding 2D texels.
Pending: `issue-2fdc23e19756`.

## Design

### Krita-like 2D workspace

The workspace provides a central pannable and zoomable canvas, a brush/tool area, foreground/background color controls, layer and document panels, and a status area for dimensions, zoom, active layer, and save state. The user can open the editor directly to create or edit an image, or open a particular image from another MiMITA editor.

The core painting workflow includes a freehand brush, eraser, color picker, fill, line and basic shape tools, rectangular/elliptical selections, move/transform, crop, and text placement. Brushes expose size, opacity, flow, spacing, hardness or equivalent edge control, and tablet pressure where available. Brush presets and custom presets are saved with the user profile or project according to the reviewed preset policy.

Documents support multiple named layers with visibility, opacity, blend mode, reorder, duplicate, merge, and lock. Undo and redo are revision-based and cover pixel edits and document-structure operations. The canvas supports pan, zoom, fit-to-view, guides, grid, and optional symmetry. A user can save an editable project document and export a flattened image without discarding the layers.

The UI should feel familiar to someone who has used Krita, but this target does not require copying Krita's branding, exact layout, proprietary file format, or every advanced feature. The required baseline is direct, responsive raster painting and reversible layer-based editing.

### Shared surface for other editors

Other editors open the same image document and paint surface with a caller context such as `source_kind`, `source_id`, `texture_slot`, `uv_set`, and `preview_target`. The context controls which image opens and what preview is shown; it does not create a second copy of the image or a second source of truth. Edits are visible to all open views of that document revision.

The video editor can use the surface for still-image assets, overlays, and title cards. The audio editor or map editor may open cover art, icons, and image assets. Such callers use image document and export APIs and do not own brush or pixel-edit behavior.

### Texture painting and UV workflow

The model editor owns the model, material slots, UV sets, and 3D preview. It asks the image editor to open the exact linked texture document in either 2D UV mode or a split 2D/3D painting view.

In 2D UV mode, the editor shows the texture pixels with the selected mesh's UV islands as a non-destructive overlay. Users can toggle the overlay, isolate a material slot or mesh, display island borders, and paint directly on the 2D image. UV lines are guides only and never become part of the exported texture.

In 3D painting mode, the user paints on the model preview. The model editor supplies a ray hit and projection context; the shared paint surface maps the stroke into the linked image document using that mesh's UV set. Paint updates the same revision shown in 2D. A stroke crossing a seam, mirrored island, overlapping island, or texture boundary follows an explicit reviewed policy and is visible in the preview. No hidden UV unwrap or UV mutation occurs during painting.

The initial target is paint on existing UVs. Creating, unwrapping, packing, or editing UVs stays in the model editor and its UV owner. A future UV tool may call into image-editor selection/paint facilities, but UV coordinates remain model data.

### Blender and external interchange

MiMITA treats Blender as a compatible external content tool. The workflow imports a model/texture package or links to supported source assets, preserves originals, and records source hashes. MiMITA exposes referenced texture images and material slots for editing. Export produces normal image files and a portable model/material package whose paths and material-to-image references can be resolved by the receiving tool.

Texture export settings explicitly state dimensions, file format, channel handling, alpha behavior, color space/profile, and bit depth when supported. Blender-specific project data is not required to edit an ordinary image. Blender project interchange and exact model formats are owned by the model import/export spec and remain open decisions here until reviewed with that owner.

### Save, history, and conflict behavior

An image document has a stable project-relative identity, revision, and content hash. Save writes an atomic new revision; failed saves leave the previous revision intact and keep the dirty document open. If another writer changes the saved revision, the editor reports a conflict and offers reload or save-as/fork; it never silently overwrites. Undo/redo restores exact pixel content and layer/document structure for the supported precision.

## Ordering / authority / ownership

1. The caller resolves the owning project and image document.
2. The image service decodes and validates the selected image and establishes its declared color interpretation.
3. Paint, selection, and layer edits create reversible image-document revisions.
4. For 3D paint, the model editor supplies projection context; the image service applies pixels to the linked image document and reports the resulting revision.
5. Material and render owners resolve that texture revision for preview/runtime use.
6. Save/export writes an atomic project revision or portable image output.

The image editor owns pixels and painting behavior. The model editor owns meshes, UV coordinates, slots, and 3D-to-2D projection context. The material system owns material identity and slot-to-texture references. Runtime rendering consumes the resolved image and material state; it does not edit the document.

## Failure modes

- Unsupported or corrupt image: reject import, show the reason, and leave current documents unchanged.
- Out-of-memory or allocation failure: cancel the current operation without losing the last committed revision; keep the last valid image available.
- Save conflict: preserve both the open unsaved revision and the changed disk revision; require explicit reload, fork, or save-as.
- Unsupported color profile or bit depth: state the exact conversion or rejection before editing; never silently reinterpret pixels.
- Invalid UV or missing material slot: keep 2D editing available, disable 3D projection for that context, and emit a bounded mismatch/missing-context diagnostic.
- Projection seam/overlap ambiguity: follow an explicit per-session policy and indicate affected islands; do not silently paint an unrelated overlapping surface.
- Export failure: do not replace a previous valid export with a partial file.

## Performance budgets and evidence

Painting is interactive and must not stall fixed 60 Hz gameplay when opened in-game. Decode, thumbnail generation, save compression, and export run outside the fixed tick. Large image operations use bounded work slices and preserve responsive input. Image data is cached by document id and revision; callers do not decode the same unchanged image for every frame.

The exact supported dimensions, memory budget, undo storage strategy, stroke latency, and frame-cost targets are open until measured on the supported hardware and reconciled with the performance owner. Record document size, layer count, brush settings, zoom, CPU/GPU, working set, p50/p95 stroke-to-visible latency, and frame time when establishing those targets.

## Acceptance

1. Create a blank image, paint on two named layers, hide/reorder a layer, undo and redo, save, close, and reopen. Pixels, layer state, and content hash match.
2. Import a supported image, make a layered edit, export a flattened texture, and verify the selected dimensions, channels, color interpretation, and pixel values.
3. Open a model texture from the model editor. The 2D and 3D views identify the same document and revision. Paint on the model and observe the corresponding texels update in 2D; paint over UV guides and observe the model update.
4. Test seam-crossing, mirrored, overlapping, and missing-UV cases. The agreed policy is observable and no unrelated texture or material changes.
5. Trigger a stale save and an export failure. Both preserve the last valid on-disk revision and keep edits recoverable.
6. Import and export a Blender-compatible model/material/texture package in the approved formats, reopen it in both tools, and compare the intended texture-to-material links. Human visual acceptance is recorded separately.
7. Confirm editing does not change collision, gameplay, or material identity; the preview shows the exact saved texture revision.

## History: attempts and related regressions

- The model-and-texture editor contract already specifies image import, per-part/per-face texture assignment, UV transforms, and live texture painting on a model, but it does not define a standalone layered raster editor.
- The materials contract explicitly excludes per-texel editing and assigns image/UV editing to the model-and-texture editor. This draft adds a reusable 2D paint owner without moving material identity or mesh/UV ownership.
- No standalone image-editor behavior or Blender end-to-end image round-trip was verified during this draft.

## Open decisions

- Which editable project format is MiMITA-native, and which external image formats are required for import/export?
- What color spaces, profiles, and bit depths must remain editable without conversion?
- Which baseline Krita-like tools are required at first review, and which advanced tools (masks, gradients, filters, vector layers, animation) belong in the target?
- What are the canonical brush engine controls, tablet-pressure behavior, brush preset format, and texture-stamp policy?
- Are live multi-user image edits required? If so, what conflict/merge model applies to pixel strokes and layer structure?
- Which Blender model/material interchange formats and PBR maps are required, and which owner approves that contract?
- What are the supported image dimensions, memory ceilings, stroke latency and frame-cost budgets on target hardware?
- For overlapping or mirrored UVs, should a 3D stroke affect every mapped island, only the hit island, or a user-selected policy? How are seams and padding handled on export?
- Does a texture project store linked source images, copied project assets, or both?

## Review checklist

- [ ] Review `model-and-texture-editor.md` so the shared paint surface does not duplicate model, UV, or projection ownership.
- [ ] Review `materials-and-surface-sounds.md` so image documents do not duplicate material identity or runtime texture references.
- [ ] Review `creator-studio.md`, `video-editor.md`, and `mimita-daw.md` for how other editors open image documents.
- [ ] Review `world-projects.md` and asset-management operations for project paths, revisioning, source preservation, and portable exports.
- [ ] Review host image decoding and texture stores named in the reuse map before implementation.
- [ ] Confirm event names and fields against the network event contract and the spec lint rules.
- [ ] Resolve every open decision with the affected owners before changing status from DRAFT.
- [ ] Measure image interaction and memory budgets before proposing numeric limits.

## Migration phases

1. **Owner agreement:** reconcile the shared image-document contract with model/texture, materials, project persistence, asset, render, and Creator Studio owners; close the open decisions needed for an agreed target.
2. **2D document workflow:** create/open/import/save/export an image document, with canvas navigation, layers, core paint tools, exact undo/redo, and visible failure recovery.
3. **Shared editor entry points:** open the same image document from the image editor and other editor contexts, with one revision source and conflict detection.
4. **UV inspection and 2D texture painting:** open model-linked images with non-destructive UV overlays and persist edits through the model/project asset owner.
5. **3D texture painting:** route model-surface strokes through the shared image document using supplied UV projection context; prove seam, overlap, mirror, and boundary behavior.
6. **External package round-trip:** validate the chosen Blender-compatible model/material/image exchange formats and preserve references and source assets.
7. **Performance and quality acceptance:** measure image sizes, layer workloads, stroke latency, memory, frame cost, save/export integrity, and visible end-to-end behavior.

Each phase is reviewable and independently provable; this order does not remove any capability from the desired final behavior.

## Decision log

### 2026-12-08 — Separate the raster paint core from 3D model/UV ownership

Decision: define a standalone Krita-like raster image editor and a reusable image painting surface. The image service owns image documents, pixels, layers, brush/selection operations, history, and image import/export. The model-and-texture editor owns meshes, UV data, material slots, and the context that maps a 3D stroke to the shared image document. The materials owner retains material identity and runtime references.

Rationale: MiMITA needs ordinary 2D art editing and texture authoring, while existing specs already assign UV and model authoring to the model editor and material identity to the materials system. A shared paint owner lets both workflows use one image document and avoids parallel paint engines or duplicated material records.

Evidence/context: user request preserved by `issue-2fdc23e19756`, context `ctx-4356cb690a3b`. Existing ownership reviewed in `docs/specs/creators/model-and-texture-editor.md` and `docs/specs/creators/materials-and-surface-sounds.md`.

Falsifiable check: open one model texture in both 2D and 3D views, make one stroke in each view, and confirm each view resolves the same document id/revision and corresponding texels, with no change to the model's UV coordinates or material identity.
