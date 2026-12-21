# issue-f37e0198bbf1: In-engine GLB/OBJ vertex, UV, and per-face texture editing

## Human report (verbatim, immutable)

> todo id love to be able to edit a .glb frmo belnder or other objcet the vertices in this map eidotr/engine and even apply textures per face and edit the UV and britghtness/rotation etc like how we ahve in the avatar editor but just that goes in spec/issues to do later


## Agent suggestion

### 2026-12-08T13:37:18.676Z — rpg-plan

UV/per-face status 2026-12-08 (read-only audit): PARTIAL, not missing. AuthoredBlock and ChunkPart already carry faceMaterials[6], uvScale and faceUvScale[6] (src/gamemode/map-config.h:55,58-60,228,233-234); JSON round-trips at map-config.cpp:182-194,276-290,755-764,896-904; the box renderer applies them (src/map/map-authored-geometry.cpp:556-574, src/render/world-box-mesh.cpp:56-68). rl-physics-p0-p6 added block uv_scale/face_uv_scale data + terminal control while uncommitted and ended at 2026-12-08T10:21Z; adopt that content, do not revert it. Missing: no per-face material or per-face UV authoring UI anywhere in src/mapeditor (rg faceMaterials src/mapeditor empty); the properties panel draws UV only for EditorObjectKind::ChunkPart (map-editor.cpp:9056) so map blocks show material but no UV; no stretch-vs-tile selector exists (map UVs tile by world-space density; avatars only have stretch/crop baked into the atlas, avatar.h:32 / avatar-atlas.cpp:371-382). Specs already promise the face picker (materials-and-surface-sounds.md:130-135). Suggested next: block UV widget + face selector + per-face material/UV rows, with existing map-editor.block-uv and surface.applied events; add an explicit stretch mode only with a renderer wrap change.

## Agent suggestion

### 2026-12-20T16:04:35.637Z — codex-creator-ux

Creator usability proposal (ctx-ce4f4b24b8fe). Add intuitive UV controls to the existing texture workflow. Provide linked/unlinked U and V scale sliders, U/V offset and rotation sliders, numeric entry, reset and live surface preview. Reuse the existing UV assignment owner and preserve undo/save/reopen. Show the units and current values. Initial slider ranges are a design choice and should allow numeric entry beyond the slider range. Verify changing each control updates the selected face or part and round-trips after reopening. Existing spec rules R-MAP-EDITOR-TEXTURE-01 and R-MAP-EDITOR-UV-TOOL-01 describe this gap. Runtime and visual proof remain open.
