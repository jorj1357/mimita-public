# issue-e922aa742fc6: Invisible collision in rpg2012 Object Explorer

## Human report (verbatim, immutable)

> and im also hitting a invisible  like 
> a invisibel floor or wall idk waht it is but me and npcs
> and i cant see wher it si 
> it doens tshow in object explorerer


## Agent suggestion

### 2026-12-23T17:30:58.717Z — codex-map-editor-diagnostics

Run 20261223_033855 client-02 loaded rpg2012 working map and arena1.glb. The base GLB has one mesh node arena1_base_floor and two meshless spawn_blue/spawn_orange nodes. The working map deletes node:0 and sets collision=false; 11 authored blocks remain. The explorer lists mesh-bearing GLB nodes, authored objects and actors. No contact position was supplied, so the offending collider is unknown. Inspect with dbgvis 1, debug.collision 1 and debug_collisions 1, then correlate the reported location with the collision mesh. Avoid altering the shared base asset without a confirmed source.

## Agent suggestion

### 2026-12-23T20:25:13.699Z — object-explorer-intake

Investigation 2026-12-23. Run 20261223_033855 client-03 journal is actively updating for rpg2012. At 20:07:29Z collision.actor-world seq 388028 reports grounded=true, contact_count=1, source_triangles=[176,0,0,0]; no owning object ID is present, so the invisible floor is still unconfirmed. At 20:21:13Z scene.applied seq 472030 reports 19 rendered blocks and 424 collision triangles after delete. The working map deletes node:0 arena1_base_floor and disables its collision; block_1 is a large enabled collidable authored box. Inspect the contact triangle-to-object provenance at the reported location before attributing the floor. collectEditorObjects in src/mapeditor/map-editor.cpp enumerates mesh objects, authored entities and chunk spawns, but world-gltf-loader.cpp separately extracts named meshless spawn_blue and spawn_orange nodes into world.spawnPoints. Related issue-2c04d341647e covers inherited spawn controls. User requests all interactable things be discoverable in Object Explorer, including command access. Proposed acceptance: enumerate authored and inherited interactive objects with stable IDs, source, enabled/visible/collision state and relationships; allow search and inspection even when disabled or meshless, and identify collision-only surfaces from contact to owner. GUI and commands should resolve the same IDs and use shared operations. Align with docs/specs/architecture/nodes-and-connections.md and docs/architecture/ecs-entity-etc/ecs.md without assuming a wholesale ECS rewrite. Verify real runtime with spawn markers, disabled objects, collision owner and matching command lookup. No source edits or runtime control performed.

## User context

### 2026-12-23T20:25:44.215Z — object-explorer-intake

<!-- user-context:ctx-14eff4f7c4a4 -->
Context: `ctx-14eff4f7c4a4`
Source reference: `codex-object-explorer-20261223-live-rpg2012-01`

```text
how come ther is a invisible floor taht im landing on in this project live  that im in 

and spawn_blue and spawn_orange dotn show up in teh object explroere

can u make a issue and looka t events  live "C:\mimita-v9\logs\2026-12-23\20261223_033855\client-03\events.jsonl" 

and so that everything that u can possibl interact with 
the issue shoudlb elike object explorer what it shows = what is actuall there 
so u can see every single thing thru object exploreer

and prob stmh to do with cmds like 
idk

everthing become a objecet
we have like a fundamentals rule somewhere in docs like

object, rule, relation,  enetity, ID, etc
```

## User context

### 2026-12-23T21:14:24.817Z — opencode

<!-- user-context:ctx-3f945a3a831d -->
Context: `ctx-3f945a3a831d`
Source reference: `ses_d5b3eb2c8ffezAIJhYXRKortbc:msg_2a4c15093001wzM6GYURbkHkCT`

```text
You are a subagent spawned by another session.
Repository: C:\mimita-v9. You are subagent "explorer-slice1" for issues issue-e922aa742fc6, issue-dc2a22c7ef0a. Work in this shared checkout; preserve all unrelated uncommitted edits. Read AGENTS.md and relevant docs first. Do NOT compile, do NOT start dev-loop or any game process.

Ownership: ONLY edit these files (or add small helpers if unavoidable within these):
- src/map/map-loader-collision.cpp / .h
- src/map/map-authored-geometry.cpp / .h
- src/map/map-static-union.cpp / .h
- src/physics/physics-types.h
- src/physics/movement/physics-collision-core.cpp
- src/physics/movement/actor-final-pose.cpp / .h
- src/world/world-gltf-loader.cpp / .h
- src/world/world.h
Do NOT touch src/mapeditor/*, src/gamemode/map-config.*, src/editor/*, src/luau/*, network files. Another subagent owns map-editor.cpp.

Before first compiler-input edit: run `python devscripts/build-note.py --agent explorer-slice1 --changes "..." --why "..." --expected-seconds 240 --files <changed files>` (retry if coord db locked). Also try `python devscripts/agent-coord.py --agent explorer-slice1 begin --issue issue-e922aa742fc6` and `edit begin <file>`; if the DB is locked, retry a few times and proceed carefully, reporting the failure.

Implement as much of these confirmed defects/capabilities as possible cleanly:

1) Slices 1-2 invisible floor fix: working map rev9 deletes node:0 arena1_base_floor and sets collision=false, but collision.actor-world seq 388028 in run 20261223_033855 showed grounded contact on source_triangles [176] (0-based index 175), and client collision still contained open 2-triangle floor geometry. In `applyGLBObjectOverridesWithRecovery` `deleted`/`collision=false` is stored in MapGLBAuthoredState but `buildCollisionMeshFromRenderMesh` excludes via `MapGLBObject::collision` and hides only by nonzero `collisionSolidId`; open geometry has solidId 0 and remains raw tail after static union. Fix effective collision rules so deleted or collision=false GLB nodes (including open/non-closed meshes) do not collide on client or headless/server; preserve intentional collision-only objects (visible=false, collision=true). Keep existing hidden[] semantics compatible. Check `applyGLBObjectOverrides`, clones, and rebuild paths.

2) Collision owner attribution: add parallel per-triangle owner/source metadata to CollisionMeshCache (e.g. compact uint32 owner index + interned owner table; avoid strings/allocations in hot queries) populated for GLB objects, authored blocks, chunk parts, collision-only geometry. Ensure authored blocks get distinct owner ids; preserve ownership through `unionStaticSolidGroups` and covered-triangle removal and rebuilds (if global union loses identity, union per owner or carry owner provenance so every output triangle has one exact owner). Keep existing solidIds working for other features. Expose a cheap lookup API mapping triangle index -> owner kind/id/source asset/node/solid id.

3) In `solveActorWorldCorrection` / `collision.actor-world` event add useful bounded fields: contact position/normal, 0-based triangle index, solid id, owner kind, owner stable id, source object/node when available, generation, without allocating before the existing 1-second rate-limit gate. Keep old source_triangles field for compatibility.

4) Inherited spawn identity: world-gltf-loader extracts meshless spawn_blue/spawn_orange into world.spawnPoints. Add stable source identity fields to SpawnPoint (and ServerSpawnPoint if applicable) so Explorer/overrides can address these nodes (node name, node index, stable id e.g. glb_spawn:<name> with duplicate handling), without breaking existing spawn consumers. Keep extraction behavior.

5) Verify with `git diff --check` and inspect your changes for compile correctness; do not run compiler. Report: exact files/functions changed, API names the main agent/map-editor needs (owner lookup, spawn identity fields), build-note result, and remaining risks/unknowns.
```

## Agent suggestion

### 2026-12-23T21:30:51.804Z — object-explorer-main

Root cause identified from run 20261223_033855 seq 388028 + rev9 map e9b123...: node:0 arena1_base_floor deleted/collision=false lacks a nonzero closed-solid id, so client hidden[] by solid id and markNoCollision via object.collision do not remove its two triangles; static union leaves solid-id 0 raw tail and contact source_triangles=[176] is triangle index 175 near floor. Implementing shared effective-collision exclusion + per-triangle owner attribution; runtime proof pending build.

## Agent suggestion

### 2026-12-23T23:32:56.965Z — object-explorer-main

Confirmed fix in gen 1542/EXE 2026-12-23T23:23:29Z. Run 20261223_232516 proof map copy: collision_probe at [-20,0,1] and [-20,0,0] reports no downward ground hit/ground_z=-1e6 (deleted node:0 no longer collides); node:0 inspects as deleted/collision=0. Collision events now attribute owners, e.g. seq 522 run 20261223_232516 owner_id=block:block_1 kind=authored_block triangle_index=4 contact_position; arena1 run seq 664 owner block:arena_floor. Remaining: owner overlay toggle/UI and large-world perf not proven.
