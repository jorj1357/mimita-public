# Object Explorer slices 1–8 implementation and runtime proof

- Session: object-explorer-main
- Owner: opencode / object-explorer-main
- Status: implemented and runtime verified for shipped slices; remaining limitations recorded
- Date: 2026-12-23
- Issues: issue-dc2a22c7ef0a, issue-e922aa742fc6, issue-2c04d341647e, issue-f042f294edb2, issue-e20d192e3519

## Decision record

### Change: Object Explorer completeness, canonical paths/folders, collision ownership and spawn manifest

- Problem and observed evidence: Explorer skipped inherited meshless GLB spawn nodes (`world.spawnPoints`), disabled/blocked objects and some deleted/hidden GLB nodes; collision contacts had only triangle indices and could not resolve to owners; deleted `node:0` floor collision remained active because open geometry had no closed-solid id; per-world spawn overrides and one server spawn policy were missing. Live journal run `20261223_033855` seq `388028` showed grounded contact triangle 176 with no owner; map rev `e9b123...` had node:0 deleted/collision=false.
- Options considered:
  1. Add a second universal object database and duplicate collision/spawn state. Rejected because rejected because it would diverge from MapConfigRegistry, MapEditor selection, and CollisionMeshCache authorities.
  2. Reuse existing owners: `EditorObjectRef` + canonical path resolver, existing `object_groups` for nested/organizational folders, existing snapshot undo, `MapConfigRegistry` for per-world spawn manifest, and parallel interned owner metadata on `CollisionMeshCache`. Chosen.
- Why this option: it preserves one authoritative source per concept, keeps existing undo/autosave/replication/loaders, and adds only compact projection/provenance metadata.
- Falsifiable check: in an isolated run on a copy of rpg2012, Explorer lists both inherited spawn nodes, copied paths resolve after rename/folder moves, nested folder cycle is rejected, undo/redo round-trips one move, disabled spawn_blue persists after save/reload with no duplicate rows, server join reports manifest_complete=true disabled_manifest_excluded=1 and does not pick spawn_blue, collision.probe at the deleted floor location has no downward ground hit, and collision.actor-world reports an owning object id. All of these were observed in runs `20261223_232516`, `20261223_233057`, `20261223_233141`.

## Specification alignment

- `docs/specs/entity-editor/entity-editor.md`: added R-MAP-EDITOR-EXPLORER-02, R-MAP-EDITOR-PATH-01, R-MAP-EDITOR-FOLDER-01, R-MAP-EDITOR-UNDO-02, R-MAP-EDITOR-LIVE-01, R-COLLISION-OWNER-01, R-MAP-EDITOR-SPAWN-02, R-MAP-EDITOR-EXPLORER-PERF-01 and decision log.
- `docs/specs/creator-tools/code-editor.md`: extended R-EDITOR-AGENT-03 with canonical paths, selection tools, shared validation and undo.
- `docs/architecture/collision/collision.md`: added collision owner attribution section.

## Implemented source changes

### Collision and identity (subagent explorer-slice1)
- `src/physics/physics-types.h`: `CollisionOwnerKind`, `CollisionTriangleOwner`, `CollisionTriangleOwnerInfo`, interned owner table, per-triangle owner index and allocation-free lookup.
- `src/map/map-loader-collision.cpp`: effective collision excludes deleted/collision=false and authored-hidden GLB nodes including open geometry; populates per-triangle owners for GLB objects, clones, authored blocks, chunk parts and collision-only objects; resets stale solid ids.
- `src/map/map-authored-geometry.cpp`: mirrors effective GLB collision state into `object.collision`; passes owner indices through union/removal.
- `src/map/map-static-union.cpp/.h`: owner-preserving union per owner, removed-solid sentinel isolation, parallel owner index compaction.
- `src/physics/movement/physics-collision-core.cpp`: `collision.actor-world` now emits contact position/normal, 0-based triangle index, solid id, owner kind/id/name/source and bounded contacts array inside existing rate limit.
- `src/physics/movement/actor-final-pose.cpp/.h`: contacts carry owner identity.
- `src/world/world.h`, `src/world/world-gltf-loader.cpp`: SpawnPoint `nodeName`, `nodeIndex`, `stableId`; world asset path provenance; append/truncate owner alignment; spawn identity extraction.

### Paths, folders, Explorer and undo (subagent explorer-slice2)
- `src/gamemode/map-config.h/.cpp`: `MapObjectGroup::parentFolderId` serialized/parsed; empty and one-member folders allowed; nested folder validation; resident schema bump.
- `src/mapeditor/map-editor.cpp/.h`: canonical `world/folder:<id>/<kind>:<id>` paths with percent encoding, legacy ID/path resolution, Copy Path in properties/context menu, folder create/move/delete, nested folder rows, drag/drop membership, cycle rejection, organizational/physical separation, inherited GLB spawn rows (`spawn_glb_*`), disabled/deleted rows retained, revision/filter/expansion cache for Explorer enumeration with bounded `map-editor.explorer.enumerate` timing, one-transaction multi-selection property setters, undo/redo selection pruning and events, folder/path/operation lifecycle events.
- `src/mapeditor/map-editor-commands.cpp`: `inspect/object_info`, `path/object_path`, `copy_path`, `rename_object`, `folder/add folder`, `folder_move/reparent_folder`, `object_move_to_folder/move_to_folder`, `folder_delete`.
- `src/mapeditor/map-editor-module.cpp`, `src/modules/api/map-editor-api.h`: ABI v3 trailing optional callbacks and module command handlers with host fallback.

### Luau/terminal shared operations (subagent explorer-slice3)
- `src/editor/creative-authoring.cpp/.h`: `editor` request bridge supports path-ID selection/inspect/list/rename/delete/property/folder operations and selection snapshots; `world.selection`, `world.select`; `invokeEditorRequest`.
- `src/mapeditor/world-edit-commands.cpp`: `object selection/select/inspect/rename/delete/set/folder_create/move_to_folder/folder_move` facade over shared editor owner.

### Spawn policy and server/client consistency (subagent explorer-slice4)
- `src/network/server-gamemode.cpp`: shared `serverCollectSpawnPolicy`/`serverQuerySpawnManifest`/startup NPC selection; authored/entity + complete-manifest + legacy fallback selection; spawn policy window timing; map snapshot deferral until geometry applied; policy fields in spawn/join/rotation events.
- `src/network/server-players.cpp`: shared safe-spawn selection over policy candidates, excludes disabled authored/manifest points, does not resurrect disabled raw points in derived fallback, expanded spawn selected/no-safe events.
- `src/network/server-packets.cpp`: spawn validation for NPC requests, map-ready collision gating, rejoin/reconnect preserved-position events.
- `src/network/server-npcs.cpp`: navigation connectivity uses policy candidates.
- `src/network/server-world.cpp`: clears stale spawn state on reload; collision readiness helper and spawn timing.
- `src/game/server-policy-module.cpp`: startup NPC selection via shared policy; authored geometry failure surfaced.
- Main integration: `src/gamemode/map-config.h/.cpp` added `MapSpawnManifestEntry`, complete flag, serialization/parsing/accessors; `src/network/server-gamemode.cpp` `serverQuerySpawnManifest` wired to registry; `src/mapeditor/map-editor.cpp` Explorer spawn enable creates/updates complete per-world manifest and displays disabled state/source; `src/main.cpp` cold rebuild marker (classifier treats src headers as game-only).

## Build and runtime evidence

- Published game DLL: generation **1542**, attempt `game-dll-20261223T224109548703Z-2254b2`, request `build-request-323debd3f2b7`, built `2026-12-23T23:02:06Z`, DLL `build/game/generation-1542/game-g1542.dll`, revision `0ce27154038a260fe72550f4eff27081176a3e8ae2fe86993316fa16e086f09c`.
- Cold EXE artifact: **2026-12-23T23:23:29.341033Z**, build `2026-12-23T23:23:29.341033Z:bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b`, generated after World/CollisionMesh/MapConfig layout changes (previous pinned EXE crashed due layout mismatch).
- Isolated run `20261223_232516` (map copy `explorer_proof_rpg2012` of rpg2012 working map + arena1.glb, gen 1542): journal `logs/2026-12-23/20261223_232516/client-01/events.jsonl` and `server-01/events.jsonl`.
  - Explorer 72 rows, spawn_count 2; cache hit timings 4–13 us vs initial miss 87 us; `map-editor.outliner_layout object_count=72`.
  - Inspect `spawn_glb_spawn_blue`/`spawn_glb_spawn_orange` and `node:0` succeeded; node:0 deleted/collision=0.
  - Copy Path logged `map-editor.object.path_copied` for `world/block:block_1`, after rename/folder move for `world/folder:folder_8c.../block:block_1`; inspect/editor request resolved same path/ID; folder created, nested folder created, cycle rejected `parent_cycle`; block moved into folder with path updated; undo/redo logged `map-editor.undo.applied`/`redo.applied`.
  - `collision_probe -20,0,1` and `-20,0,0` found no downward ground hit (`ground_z=-1e6`), confirming deleted floor no longer collides.
  - `collision.actor-world` seq 522 attributed contact to `owner_id=block:block_1`, `owner_kind=authored_block`, `triangle_index=4`, contact position/normal, generation 1542.
  - Disabled `spawn_glb_spawn_blue` via `selection_enabled 0`; manifest saved complete with blue enabled=false; save/reload preserved enabled=0 and inventory had spawn_count 2, object_count 74 with no duplicate spawn rows.
  - Server `spawn.policy.window` ~300 calls/5s after reload, avg ~0.005–0.02 ms, disabled_manifest_excluded=1.
- Isolated run `20261223_233057` (saved proof map, gen 1542): journal `logs/2026-12-23/20261223_233057/server-01/events.jsonl`, `client-01/events.jsonl`.
  - Initial join `spawn.server-selected`: manifest_complete=true, disabled_manifest_excluded=1, candidate_count=2, selected authored spawnpoint `spawnpoint_ee8b...`, spawn_blue not selected.
- Isolated run `20261223_233141` (map `arena1`, gen 1542): journals `logs/2026-12-23/20261223_233141/server-01/events.jsonl` and `client-01/events.jsonl`.
  - Legacy fallback manifest_complete=false, candidate_count=2; spawn_blue/spawn_orange rows inspectable; collision owner `block:arena_floor` in seq 664.
- Temporary proof map files `config/maps/explorer_proof_rpg2012.json` and `assets/maps/explorer_proof_rpg2012.glb` removed after proof; user working project untouched.

## Remaining limitations / human review

- No human visual review of the new folder tree, drag/drop gestures, Copy Path button or collision-owner overlay; commands/bridge were runtime-proven headlessly.
- Toggleable collision owner overlay UI (drawing owners/geometry through existing debug overlay) is not yet wired; owner data and events are available.
- Luau direct script execution through `mimita.editor.request` and GUI drag/drop/multi-select mouse interactions were not separately exercised in a live scripted run; shared bridge/command paths were.
- Server reconnect/NPC-spawn/two-client remote-edit proof was not run; initial join + disabled spawn exclusion + reload were proven.
- Explorer timing window logs current-call/window aggregates (cache hit 4–13 us, miss 87 us on 72 rows); full p50/p95 memory/large-world benchmark remains to be done.
- Source changes from other agents after generation 2/1542 and during EXE build exist in the shared checkout; full final integration build remains subject to ongoing concurrent work.
