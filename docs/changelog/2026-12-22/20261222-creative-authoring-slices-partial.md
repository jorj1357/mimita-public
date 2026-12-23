# RPG creative authoring slices: starter world, depth ordering, overlay visibility, animation targets

- Task ID: creative-slices-impl
- Session ID: session-ac76172a4a77
- Owner: creative-slices-impl
- Issues: issue-848a5ba01470, issue-0c4715a0004c, issue-b7a20b157571, issue-d73c3dfb4d78, issue-5810e023e925
- Status: implementation partially landed; build/runtime validation recorded below after verification.

## Summary

Implemented the first safe source slices from the expanded RPG creative authoring plan:
- New-project starter JSON now creates a textured 50 x 50 x 1 starter floor and one editable spawn near `(0, 0, 10)`, without the hidden starter monster zone.
- World rendering now separates opaque and transparent batches and sorts transparent batches back-to-front, with explicit depth/blend state and state restoration.
- Debug/editor overlays are depth-tested by default with an explicit `overlay_xray` toggle, and overlay line/triangle passes restore renderer state.
- Added `config/entity-visibility.json` and `EntityVisibility` policy loading for distance-based overlay alpha, category selected/other groups, depth-occlusion setting, and shared map gizmo sizing.
- Entity-visibility overlays apply configured distance fade to existing actor capsule, weapon hitbox, NPC, and map-object overlays without touching material opacity.
- Animation editor part selection now includes render-only `physicalBody.extraParts` as well as simulated body parts.
- Project identity is recovered from the resident active map path after hot reload when its working map exists.

# Decision record

- Problem and evidence. The starter JSON disagreed with the requested 50 x 50 x 1 floor/spawn design; transparent batches were submitted inline in mesh order and `flushDebugLines` always disabled depth; overlay configuration had no fade/scale policy; animation part enumeration omitted render-only rig parts; module globals lost project identity after reload.
- Options considered. Rewriting all editor/rendering systems in one pass was rejected because it would cross too many dirty shared files and cannot be safely proven in one build. A global always-X-ray toggle was rejected because normal viewing should be depth-tested with deliberate X-ray. Changing authored material opacity for overlays was rejected because overlay and material alpha are separate owners.
- Chosen option. Small source changes at existing owners, a local JSON policy using the existing `PlayerVisualsConfig` validation/hot-reload conventions, depth-tested overlays with an explicit X-ray command, and a shared gizmo size helper.
- Why this option: This lands the independent high-value slices first while preserving unrelated work and leaving larger animation/rig/GUI slices for subsequent slices.
- Falsifiable check: A new creation has floor size 50 x 50 x 1, grass material, one spawn at z=10 and no `starter_actor_zone`; an opaque block occludes an object behind it; transparent batches are sorted; `overlay_xray 0` hides a selected outline behind an opaque block while `overlay_xray 1` shows it; editing `entity-visibility.json` to near 1 m / far 100 m changes overlay alpha live and preserves material opacity; `anim_part` can select an extra rig part.
- Decision log. Added 2026-12-22 entries to `docs/specs/visuals/visuals.md` (`R-OVERLAY-VISIBILITY-01`), `docs/specs/graphics/graphics-presentation.md` (`R-RENDER-DEPTH-01`), and `docs/specs/entity-editor/entity-editor.md` (`R-MAP-EDITOR-STARTER-01`).

## Changes and validation

| Path | Change |
|---|---|
| `src/mapeditor/map-editor-projects.cpp` | Starter floor/spawn/removal of hidden actor zone; resident-map project recovery after hot reload. |
| `src/render/render-world-mesh.cpp` | Explicit world depth/blend state; opaque pass first; transparent batches sorted back-to-front with depth writes disabled. |
| `src/debug/entity-visibility.h` | Overlay fade/depth/scale policy API and X-ray mode. |
| `src/debug/entity-visibility.cpp` | Config validation, hot reload, fade curve, shared gizmo sizing, config events. |
| `src/debug/debug-visuals-lines.cpp` | Depth-tested line overlay by default, explicit X-ray, blend for alpha fade, state restore. |
| `src/debug/debug-visuals-tris.cpp` | Depth-tested overlay triangles by default, explicit X-ray, state restore. |
| `src/debug/debug-visuals-config.cpp` | Loads entity visibility config at startup. |
| `src/debug/debug-visuals-scene.cpp` | Polls config and applies category fade to actor capsules, weapon hitboxes, NPC markers, map objects. |
| `src/mapeditor/map-editor.cpp` | Shared gizmo world length; animation part list includes extra parts. |
| `src/terminal/debug-commands.cpp` | `overlay_xray <0|1>` command. |
| `config/entity-visibility.json` | Sample local overlay policy with 1 m -> 1.0, 100 m -> 0.0 fade. |

- `src/mapeditor/map-editor-projects.cpp`: starter floor/spawn/removal of hidden actor zone; resident-map project recovery after hot reload.
- `src/render/render-world-mesh.cpp`: explicit world depth/blend state; opaque pass first; transparent batches sorted back-to-front with depth writes disabled.
- `src/debug/entity-visibility.cpp`, `src/debug/entity-visibility.h`, `config/entity-visibility.json`: local overlay fade/depth/scale policy, validation, hot reload, config events.
- `src/debug/debug-visuals-lines.cpp`, `debug-visuals-tris.cpp`, `debug-visuals-config.cpp`, `debug-visuals-scene.cpp`: depth-tested overlays, X-ray toggle, fade application, config load/poll.
- `src/terminal/debug-commands.cpp`: `overlay_xray <0|1>` command.
- `src/mapeditor/map-editor.cpp`: shared gizmo world length; animation part list includes extra parts.
- Build/runtime source evidence:
  - Approved request `build-request-36383e8cb06f`, attempt `game-dll-20261222T185346260114Z-bdf699`, generation 1494 published (DLL SHA-256 `5e00578dd9959a9b775a1b0554401473d988816248e528c7600040d3facd5a68`); 12 compiled, 780 skipped, total 46.466 s, compile 32.217 s, link 2.546 s, no compile/link errors.
  - Pinned isolated run `20261222_185605`, profile `rpg-grasslands`, launch mode 82, generation 1494. Client journal `logs/2026-12-22/20261222_185605/client-01/events.jsonl`.
  - `world-project.created` created `slice3_starter_probe`; its working map at `C:\Users\guita\AppData\Local\Mimita\WorldProjects\slice3_starter_probe\working\map.json` has one block `floor_starter` size `[50,50,1]` at `[0,0,0.5]` material `grass`, one spawn `spawn_player` at `[0,0,10]`, and no `monster_zone`.
  - `entity_visibility.config.applied` loaded `config/entity-visibility.json`; `overlay.xray.changed` recorded `xray=true, depth_tested=false` and then `xray=false, depth_tested=true`.
  - A screenshot was captured at `logs/2026-12-22/20261222_185605/client-01/screenshots/slice3_starter.bmp`, but it showed another application covering the game window; it is not visual proof of floor texture/spawn or depth/X-ray behavior. Human visual proof for opaque/transparent occlusion, X-ray, and texture visibility remains open.
- Build postmortem: resource pressure peak CPU 100% and minimum free memory 1628 MB; suggestion was to keep concurrent work off the critical path. Header fanout for `src/debug/entity-visibility.h` was 2 measured dependents.

## Specification alignment

Changes follow the new rule notes above and preserve existing map/config ownership. Full animation editor asset creation, rig authoring, general property keyframes, persistent GUI/shop flow, and cosmetic contact effects remain open tracked slices, not claimed complete.

## Remaining slices

Slices not completed in this activation are explicitly open: full clip lifecycle/assignment/Luau playback, timeline/key editor, rig authoring, general property keyframes, persistent GUI/shop RPG proof, cosmetic contact effects, and deeper live-transform/orthographic viewport work. Their detailed plan is in the Plan-mode research above and must be implemented under the existing specs and issue threads.
