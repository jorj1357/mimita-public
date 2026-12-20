# MiMITA 3D editor audit — 2026-12-18

Snapshot: `codex/creative-studio`, `85e1976acd007242b6e249a7585b5019dbb6f24d`. Initial working tree already had config/analytics.json, config/maps/grasslands.json, devscripts/blender-ai, issue records, entity-editor.md, deleted 3d-models.md, untracked 3d-map-editor-models.md and generation-1382 evidence. Preserved. No product code or existing specs edited.

Inputs: Pasted text(7).txt (libfile_210864dd06048191871f8d83615e7e3d), prompt; Pasted text (2)(1).txt (libfile_ac3b2e6cf9f48191837bb2aa4d5d7ee2), 778-line journal. The new untracked docs/specs/creator-tools/3d-map-editor-models.md starts with the same journal. Context ctx-6876d4e5b2fd. Canonical ledger: docs/specs/entity-editor/entity-editor.md:1746–1789; existing transform contract :1586. The matrix includes 283 individual rows, exact recursive search expressions, hit counts and sample source/spec references. Search-method JSON has the command and positive control. Searches are not proof of connection; this is a broad baseline with selected manual owner traces, not an exhaustive transitive-call-path proof of the entire engine. UNKNOWN is not absent. No fresh runtime launch; historical verification is scoped to pinned generation and assertion, not today's dirty tree or human acceptance.

## Area results

| Area | Current | Main gap |
|---|---|---|
| A Project | World and creative per-kind stores collected by catalog | Universal .mproj envelope, common object graph |
| B Viewport | Camera, raycast, grid and focus | Persistent per-project camera, independent ortho, visual checks |
| C Selection | Typed list and rectangle | Ctrl/Shift conflict, nested model/child selection |
| D Gizmos | Native move/scale/rotate, historical automated proof | Visual Gate 2 failed, pivot and axis policy |
| E Explorer | Typed object list and context operations | Arbitrary hierarchy, reparent, group, stable IDs |
| F Inspector | Hardcoded typed controls, partial multi-edit | Shared schema, mixed values and numeric widget |
| G Parts | Shapes, transforms, collision and appearance | Default placement/size differs from journal |
| H Texture | Material slots, RGB/opacity/UV scale | Face tool, thumbnail picker, UV offset/rotation, independent layers |
| I Physics | Gameplay rigid bodies/contact/damage exist | Generic material emergence, heat, bounded numerical domain |
| J Constraints | Native point/hinge/slider/spring and limited command path | Persistent attachments and connect-two-parts authoring |
| K Luau | Registered native capabilities and script reload | Universal tag/object/clone API, service object |
| L Actors | Native spawn/health/goals/presets | Script-owned templates, deep clone and arbitrary rig integration |
| M Animation | Part/key/scrub/gizmo/override panel | Generic rig authoring and shared timeline |
| N Timeline | C04 rational time and timeline core | Connect separate editor clock and history owners |
| O Play | Local authoritative sandbox and return | Explicit isolated lifecycle, pause/step/apply-back |
| P Save | Map JSON, versions/scripts/drafts | Full graph roundtrip and atomic revision transaction |
| Q Collaboration | WorldEditSession core with revisions/undo | Confirm end-to-end network and GUI editing, not just gameplay |
| R Interop | GLB world loader and project packages | Format-by-format authoring import/export proof |

## Important traced owners

1. **Project**: `src/gui/gui-main.cpp:1705` create, :1789 list, :1946/:1960 open; `src/mapeditor/map-editor-projects.cpp:304` create, :231 open, :486 route. `src/project/project-catalog.cpp:98` separately scans creative `project.json` and world-project store. `src/worldproject/world-project-store.cpp:650` create from map, :688 save version. Catalog is not a single mixed-media project. Focused recursive `rg -n 'mproj' src config` found no lines; docs describe it. Preserve storage owners and decide envelope before migrating.
2. **Input and selection**: `src/game/game-input-module.cpp:111–113` dispatch text/key; :174–176 scroll; `src/input/input-commands.cpp:132–134` also dispatch. `src/mapeditor/map-editor.cpp:7229` samples shared InputRouter, gates terminal/pause/chat/code editor; :7386 RMB pointer capture; :1075 ray generation, :1103 AABB, :1125 sphere, :1141 OBB, :1157 closest hit, :479–519 selection; :9680 world overlay, :10217 UI, :10416 search, :10459 rows. `src/engine/engine-tick-camera.cpp:1444–1467` camera movement. Current key dispatch :7869–7919: 1/2/3/4 select/move/scale/rotate; Ctrl+S/C/V/X/D/Z/Y/A save/copy/paste/cut/duplicate/undo/redo/select all, Ctrl+Shift+Z redo, F2 rename, Delete or X delete, F focus, G grid, V/B snap controls, brackets snap increment, PageUp/Down scroll. Escape closes context, cancels drag, clears selection then exits (:7972). Exact text focus and RMB pointer rules matter. Ctrl additive is ledger intent but `src/mapeditor/map-editor-module.cpp:554–563` uses payload->shift; fallback `map-editor.cpp:7550–7598` uses shiftNow. Both routes need proof.
3. **Gizmo math**: `map-editor.cpp:233` block matrix, :291 ray-axis nearest point, :1411 selection center and default world axes, quaternion-rotated local axes when single block/chunk part. Automatic local choice != user toggle. :1437 handle world length max(1,distance*0.18), approximate constant apparent size. :1509 surface ray, :1572 vertex candidate, :1768–1802 Shift XOR snap and Ctrl forces grid in applySnap. :1803 begin, :1963 update, :2345 end drag; :2504 snapshot undo, :2553 redo; rebuild authored geometry/collision. `src/game/map-editor-host-bridge.cpp:165+` command route. Gen1372 automation passed but visuals not accepted.
4. **Placement**: `map-editor.cpp:8295` creates size vec3(2) at camera.pos + camera.front*8, then selects and rebuilds. Journal asks 1m neutral part and surface placement. Existing rayEditorSurface not called in addBlock. This is a concrete mismatch, not generic physics missing.
5. **Object/appearance**: `src/mapeditor/map-editor.h:30–60` EditorObjectKind and kind+string id; `src/gamemode/map-config.h:218` AuthoredBlock has float transform, shape, face materials, no generic parent link. Map config :182/:277 serialize, :775/:896 load faces; six slots +X,-X,+Y,-Y,+Z,-Z. `map-editor.cpp:3278` material, :3411 visible, :3535 color, :3567 opacity, :3600 picker, :3645 UV; `src/map/map-authored-geometry.cpp:556` per-face fallback and :729 chunk copy. Color and opacity property event does not prove actual rendered pixels. Ledger separately documents layers, UV tool, face selection.
6. **Physics/constraints**: `src/physics/constraints/constraint.h:18–60` Point/Hinge/Slider/Spring, local anchors, limits, motor, break force; endpoint 0 fixed world. `constraint-commands.cpp:58–79` parse point/hinge/slider; :138 command registration. No verified attachment graph or complete two-selection authoring path. Native solver and material values are not a proof of general emergent heat/fracture/impact; float transforms cannot support literal unlimited numbers.
7. **Luau**: `config/luau/mimita-api.luau` explicitly generated completion stub. Actual host `src/luau/luau-script-host.cpp:1664` profile save, :2108 actor spawn, :2236 remove, :2264 heal, :2434 trigger touch, :3069 part physics, :4925 announce, :7941–7991 registration. requireServer and requireCapability; :8780 reloadRuntime, :8997 reloaded, :9006 state preserved. Generic service/tag/clone graph not established. NPC goal API does not mean all native decisions Lua-owned.
8. **Animation/time**: `map-editor.cpp:342` AnimationEditState, :5475 select part, :5903 ensure key, :6077 interpolation, :6146 save override, :7034 play, :7075 scrub, :7097 panel. `src/creative/creative-time.h:15` finite exact int64 rational (throws overflow), :46 clock domains; creative-timeline.h:15/24/60 clip/track/document. Separate animation draft and creative core; reuse instead of building a third timeline.
9. **Play/return**: `map-editor.cpp:8080` saves and snapshots camera/selection, disables editor/freeze, starts local listen server sandbox with startup NPCs disabled, then loopback mpInit. :8184 stop shuts down MP, stops listen server, reloads working config + GLB, destroys NPCs, restores camera/selection. Risk: return unconditionally stops listen server although startedServer flag exists; test ownership rather than claim observed defect. No selective runtime apply-back traced.
10. **Persistence/collab**: `src/worldproject/world-project-store.cpp:69` atomic file write, :253 script normalization, :304 blobs, :387 tree hash, :612 migration, :688 immutable version, :1118 export, :1225 import. `map-editor.cpp:8000` saves map then version; partial success warning if second fails. Not an atomic multi-file graph transaction. `src/worldproject/world-edit-session.cpp:103` begin, :167 authorize, :249 submit, :313 undo, :405 ack, :421 replay, :436 snapshot. Existing property revision core not proof of live client GUI path.

## Nine script use cases

| Use | Existing API | Remaining decision/gap |
|---|---|---|
| Tagged healing pool | trigger.add/on_touch/on_leave, actor.get_state | general part tags and persistent trigger/object reference |
| Percent heal | actor.get_state max_health + actor.heal | tick vs time rate, clamp and overlaps |
| Clone NPC | actor.spawn | deep object tree clone and remap references |
| Attachment spawn | actor.spawn | attachment world pose and offset resolver |
| New IDs | spawn runtime identity | template ID vs instance ID and all descendants |
| Message clients | ui.announce | audience/delivery and permission proof |
| Save inventory | profile.items/save/load, item pickup/drop | general instance inventory, scope, restart |
| Runtime edit | part.set_physics, actor.heal, creative schema | common document/runtime property owner |
| Lua reload | reloadRuntime | exact error/revision/runtime proof for authored project |

## Verification

| Command/evidence | Result | Scope |
|---|---|---|
| git branch --show-current; git rev-parse HEAD; git status --short | discovery complete | repo identity |
| python devscripts/quality/test_map_editor_slice.py | exit 0; PASS 11 mutations | static check |
| python devscripts/quality/test_map_gizmo_contract.py | exit 0; PASS | static check |
| python devscripts/check-control-coverage.py | completed, reference coverage output | declared domains, not all map controls |
| python devscripts/check-reference-coverage.py | exit 0, 31/31 consumed, 0 gaps/missing/no proof | declared domains |
| python devscripts/evidence-watch.py list --json | exit 0; processes [], diagnostics [] | no discoverable live run |
| recursive rg | see search-method JSON; positive control 2 hits exit 0 | discovery |

Historical `docs/evidence/map_editor_slice_v1-gen1383-result.json` run 20261218_045002, EXE SHA f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f, DLL SHA 573e4ab958335dba4b041598c1423f379e9fd53d56fe315a72de3444062de8e8; client/server pinned identity verified, 11/11, visibility false/true, opacity .5, RGB 1/0/0/1, UV 2/3, GLB delete, focus selection_count=1, paste success. `docs/evidence/map-editor-phase-a-slice-20261218.md` also documents gen1372 77/77 Gate 1 but failed Gate 2 and gen1381 usability. These are prior results, not reruns. No fresh run/build performed; a broad audit cannot substitute for targeted pinned runtime proofs, and no existing live run was available.

Confirmed mismatches: default size/placement, viewport selection modifier, and finite precision vs literal arbitrary magnitude. Architectural risks (not confirmed bugs): duplicate map/creative transaction history, separate timelines, return server ownership, partial save, approximate visual sizing, missing full graph serializability. Human acceptance open. See 20 questions and roadmap before implementing.
