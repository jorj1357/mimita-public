// 2026-12-14
/* purpose
* track complete in-game mesh, rig, and animation authoring in Creator Studio
* connect RPG monster/model tasks to this reusable capability
* do not claim the editor is implemented or runtime-proven
*/

# Creator Studio 3D authoring tracker scope

## Task

- Task ID: session-3935223e52c8
- Session ID: session-3935223e52c8
- Owner: Codex
- Focus: Creator Studio and RPG task dependencies
- Status: tracker updated; implementation and runtime proof pending

## Requested behavior

The user wants the complete in-game 3D authoring workflow tracked: primitives and actors; object, vertex, edge, face, and bone selection; grouping/folders; independent transforms and origins; arbitrary geometry and rigs; skeletal and per-vertex animation; color/material/face textures; GLB interchange; and reusable assets for custom RPG monsters. Adjacent environment, sound, Lua behavior, weapon, reward, inventory, and shared-door behavior remain connected through their owner specs and the RPG vertical.

## Decision record

- Problem and evidence: the existing Creator Studio issue tracks Lua-authored worlds, while the RPG issue tracks monster/model authoring, but the generic interactive mesh/rig/animation editor needed by both lacked a dedicated task and explicit task dependency. The current source audit found animation controls for only six semantic parts and no mesh/rig operation event emitters.
- Options considered: (1) create another broad project issue, rejected because Creator Studio and RPG parent issues already own these capabilities; (2) track generic authoring as a dedicated Creator Studio task and make RPG monster/model tasks depend on it, chosen to keep one reusable editor owner and preserve the RPG end-to-end goal.
- Falsifiable check: issue `issue-5534074d9309` lists task `creator-studio-3d-authoring`, with dependency on `creator-studio-integration-spec`; tasks `rpg-monster-library` and `rpg-model-library-export` depend on it. Runtime completion still requires pinned editor events, save/reopen and GLB round-trip, negative cases, mutation failures, and RPG composition proof.
- Durable target: `docs/specs/creators/model-and-texture-editor.md`, `docs/specs/animations/animation-editor.md`, and `docs/specs/creators/monster-authoring.md`.

## Exact changes

| Record | Change |
|---|---|
| Creator Studio issue `issue-5534074d9309` | Added the complete generic editor target and dedicated task proposal; created and linked `creator-studio-3d-authoring`. |
| RPG issue `issue-f671d8d149fd` | Added cross-issue dependency proposal for custom monsters, permanent Kingdom Key, shared door behavior, and proof integration. |
| Task dependency graph | `creator-studio-3d-authoring` follows `creator-studio-integration-spec`; RPG monster/model-library tasks depend on generic 3D authoring. |

## Validation and limits

- Confirmed the Creator Studio issue brief lists the new task as open with no proof.
- Repository read-only audit: current animation editor exposes six semantic part names; search for mesh/rig operation event emitters found no implementation hits.
- No build or runtime test was run. This tracker update does not prove feature behavior or human acceptance.
- Placeholder audio from the user-provided Roblox sound folder needs provenance and reuse-rights review before redistribution.
