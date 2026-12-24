# issue-20f3784f85bc: Map Editor Boolean Union and Subtraction for Custom Parts

## Human report (verbatim, immutable)

> can u make a issue so that we have like union/boolean subtraction in this  so 
> 
> 2 partsin map editor
> 
> add  a
> idk
> in the issue we figure out how to do ti but the initial thing i had was modiffioer object but might nto be that 
> 
> but
> part A is liek 10x10x10 its a block
> part B is  
> 
> bx its parts
> so it works wahtevr shape ur doing
> 
> sphere, cone, wedge, corner wedge, ladder, block/cube, etc
> random .glb material
> 
> part B is a spehre or whatver and smaller
> put it in part A 
> part A modifier => boolean => select part B 
> preview = what it looks like if it was applied
> apply = actual applied it
> 
> then, it becomes  a new part in teh engine like its own custom thing 
> with like idk
> that triangles that describe it 
> mode 1 = triangle description liek a spehre cut outof a block is made of triangles
> mode 2 = exact where 
> a spehre cut out of a acube = an actual perfect radius sphere cut out u
> or a cone
> etc
> mode 2 i tihnk we should focus on bc if we doign primitves we can get the exact matha dn stuff to align 
> 
> so we can make hoels and stuff
> 
> and ensure that collisiosn aer good and no crashing wehn doing things liek that 
> like if u put ahole, you can walk direct thru the holeits not liek a fake hole 
> can u make a issue about this an initiail issue about ti


## Agent suggestion

### 2026-12-23T20:55:31.276Z — boolean-issue

Initial design discussion (proposal, 2026-12-23)

Workflow
- Select base part A, choose Boolean Union or Subtract, and pick operand B from the viewport or Object Explorer. Investigate a modifier stack. Preview, cancel and apply should be available. Preview leaves authored geometry and collision unchanged. Apply creates a selectable custom part with undo/redo and save/reload. Decide how B is retained or consumed and make the choice visible.
- Example: a 10 x 10 x 10 block A with a smaller sphere B. A minus B creates a cavity when enclosed. A through-cut requires B to intersect both sides. A union B adds occupied volume. Preserve material/UV assignment on original and newly exposed faces.

Representation research
- Prioritize analytic primitives where supported. Investigate a durable CSG expression with local transforms and exact box, sphere, cone and wedge parameters. Rendering may tessellate while collision queries use the same analytic solid definition. Define tolerances, nonuniform scale behavior and supported query shapes before claiming exactness.
- Compare a baked triangle mesh path for arbitrary closed GLB solids. Determine manifold requirements, winding, UVs, material boundaries, triangle budgets and deterministic output. Ladders may be traversal entities or compound geometry, so determine their semantics before treating them as solid cutters. Unsupported or invalid inputs must fail safely and preserve originals.
- Inspect src/map/map-static-union.cpp and its Manifold integration. The existing documented pass handles validated convex static solids for collision cleanup. Evaluate reuse for authoring and subtraction.

Acceptance and proof
- Preview and applied result agree. Save/reload preserves geometry, materials and collision. Undo/redo restores previous parts.
- Walk through a correctly sized through-hole while remaining blocked by surrounding solid surfaces. Test blind cavities, sphere/cone cuts, rotated operands, tangent/disjoint and fully contained operands, repeated operations and invalid meshes. Check sweeps, raycasts and contact recovery for phantom floors, tunneling, NaNs and crashes.
- Prove in a pinned live editor run with journal identity, bounded diagnostics and measured boundary error. Set budgets for regeneration time and collision query cost. Verify server/client agreement when the authored map is loaded by both.
- Investigate representation and ownership first, then specify a small vertical slice and its proof events before implementation. No runtime proof is claimed by this intake.

## User context

### 2026-12-23T21:02:00.512Z — opencode

<!-- user-context:ctx-631b2face2a3 -->
Context: `ctx-631b2face2a3`
Source reference: `ses_d5b4a0716ffeaMdeVi8QK3Ma7S:msg_2a4b5f8e5001yozpTKkUB3vMVk`

```text
Continue MiMITA development in C:\mimita-v9.

Task
Investigate and implement issue-20f3784f85bc
"Map Editor Boolean Union and Subtraction for Custom Parts."

Make the issue implementation-ready first, then implement and prove the feature.

1. Investigate
- Follow AGENTS.md and docs/ROUTER.md.
- Read the existing issue and relevant geometry, collision, map editor, serialization, and networking specs.
- Search the repo for existing CSG, primitive geometry, mesh generation, and collision systems.
- Inspect src/map/map-static-union.cpp and its Manifold integration.
- Identify what can be reused and what is missing.
- Record findings with exact files, functions, and evidence in the issue.

2. Strengthen the issue
Expand the existing issue with:
- Concrete user workflow.
- Architecture and ownership.
- Data representation options and tradeoffs.
- Dependencies and ordered implementation tasks.
- Acceptance criteria and runtime proof events.
- Failure cases, performance budgets, and rollback.
- Open decisions and their recommended resolutions.

3. Design the editor workflow
Example:
- Part A = 10×10×10 block.
- Part B = sphere placed inside A.
- Select A → Boolean → Subtract → select B.
- Preview the result.
- Apply creates a selectable custom part.
- Cancel preserves the original parts.
- Support Union too.
- Support undo/redo and save/reload.

Investigate whether a modifier stack or another existing editor pattern fits best.

4. Geometry representation
Prioritize exact primitive definitions where practical.
Investigate boxes, spheres, cones, wedges, and corner wedges.

Compare:
- Analytic CSG with exact primitive parameters.
- Baked triangle meshes for arbitrary geometry.
- Hybrid analytic collision and tessellated rendering.

Investigate imported GLB support and ladder semantics.
Document supported transforms, nonuniform scaling, material/UV handling, numerical tolerances, and unsupported cases.

5. Collision requirements
The visible hole must be physically open.

Prove:
- A player can walk through a sufficiently large through-hole.
- Surrounding solid geometry still blocks movement.
- An enclosed cavity does not become a through-hole.
- Raycasts and swept movement agree with the resulting geometry.
- No phantom floors, unstable contacts, NaNs, or crashes.
- Client and server load the same authored geometry.

Handle overlapping, disjoint, tangent, contained, and invalid operands safely.

6. Implement
Follow the project's spec-first rules for cross-system changes.
Name the owning rule IDs and define good/bad evidence events before code changes.

Preserve unrelated edits. Use the root shared checkout and approved dev-loop build workflow. Never invoke compilers directly.

Implement the smallest working vertical slice first, then expand according to the issue's acceptance criteria.

7. Verify in the actual game
Use the dev-loop to build and launch the exact candidate.
Exercise the map editor and inspect that run's events.jsonl.

Required proof:
- Select and preview Boolean operands.
- Apply and inspect the resulting custom part.
- Walk through a hole.
- Attempt to walk through adjacent solid geometry.
- Save, reload, and repeat collision checks.
- Verify undo/redo and invalid-input handling.
- Record build generation, run ID, journal paths, measurements, and failures.

A successful build alone does not prove the feature works.

8. Finish
Update the issue with actual evidence and remaining gaps.
Create the required changelog.
Report separately:
- Source implementation
- Build result
- Live runtime proof
- Remaining human visual review

Continue through implementation and verification wherever authorized. Do not mark unproven behavior complete.
```

## Assignment

### 2026-12-23T23:17:22.165Z — boolean-map-editor

Owner: boolean-map-editor

## Attempt

### 2026-12-23T23:27:14.628Z — boolean-map-editor

Source: build (build-request-953b8a5206f0:requested)
Hypothesis: Boolean map editor first vertical slice: block minus sphere preview/apply, collision preservation, save/reload, repeated boolean
Result: unknown
Files: src/impact/boolean-mesh.h, src/impact/boolean-mesh.cpp, src/map/map-boolean-geometry.h, src/map/map-boolean-geometry.cpp, src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/map/map-authored-geometry.h, src/map/map-authored-geometry.cpp, src/map/map-loader-collision.cpp, src/map/map-static-union.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-commands.cpp, src/physics/physics-types.h, src/map/authored-block-rebuild.cpp
Build: build-request-953b8a5206f0 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-23T23:31:57.622Z — boolean-map-editor

Source: build (build-request-20d0dd92bd0c:requested)
Hypothesis: Boolean map editor first vertical slice after fixing blockPlacement name collision
Result: unknown
Files: src/impact/boolean-mesh.h, src/impact/boolean-mesh.cpp, src/map/map-boolean-geometry.h, src/map/map-boolean-geometry.cpp, src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/map/map-authored-geometry.h, src/map/map-authored-geometry.cpp, src/map/map-loader-collision.cpp, src/map/map-static-union.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-commands.cpp, src/physics/physics-types.h, src/map/authored-block-rebuild.cpp
Build: build-request-20d0dd92bd0c generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-23T23:36:19.312Z — boolean-map-editor

Implementation ready vertical slice (2026-12-23): added MapBoolean source-expression + validated baked mesh module (src/map/map-boolean-geometry.*) using the shared Manifold wrapper; map JSON stores boolean_parts with geometry_format_version=2/required_features boolean_parts_v1 and source/mesh hashes; editor commands mapeditor boolean <subtract|union> <base> <operand>, boolean_apply, boolean_cancel; preview is render-only; apply consumes operands into a selectable block preserving the full source tree (repeated Boolean-of-Boolean works); Boolean solid IDs are full-fidelity so collision LOD/static union/face removal cannot close the visible hole; client/headless server use same baked triangles. Owning rules R-MAP-EDITOR-BOOLEAN-01..03 added to docs/specs/entity-editor/entity-editor.md. No runtime proof yet; build requested.

## Attempt

### 2026-12-23T23:48:54.703Z — boolean-map-editor

Source: build (build-request-5fe6a27bca60:requested)
Hypothesis: Fix Boolean baked mesh cache hash round-trip so preview/apply render and collision accept validated geometry
Result: unknown
Files: src/map/map-boolean-geometry.cpp
Build: build-request-5fe6a27bca60 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-23T23:54:27.425Z — boolean-map-editor

Source: build (build-request-fd6e10fde74f:requested)
Hypothesis: Fix concave Boolean candidate interior classification so collision containment and blocked wall checks are correct
Result: unknown
Files: src/map/map-loader-collision.cpp
Build: build-request-fd6e10fde74f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T00:01:38.987Z — boolean-map-editor

Source: build (build-request-f82f06a0f774:requested)
Hypothesis: Reject corrupt or stale Boolean baked data before replacing active map state
Result: unknown
Files: src/gamemode/map-config.cpp
Build: build-request-f82f06a0f774 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T00:07:59.631Z — boolean-map-editor

Source: build (build-request-4b783fb54b07:requested)
Hypothesis: Rate-limit rejected map reload loop so client/server stay quiet until the file changes
Result: unknown
Files: src/gamemode/map-config.cpp
Build: build-request-4b783fb54b07 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T00:25:03.196Z — boolean-map-editor

Fresh reload/traversal/rejection proof (final gen 1548, runs 20261224_000338 gen1547 and 20261224_000935 gen1548): both client and server map-entity.loaded report block_count 2, content_hash_fnv1a64 1014862931283875659; map-authored-geometry.applied reports collision_triangles 916 on client and server, server npc.collision-world.summary headless_triangles 916. Run 20261224_000935 journal logs/2026-12-24/20261224_000935: probes lower hole [0,0,2.2] and upper hole [0,0,6.5] inside:false with +-X rays miss (z/y hit cavity at 2.8 and 1.3); wall probes [0,4,2.2] and [0,4,6.5] inside:true. Player clean +X walk: teleport/aim/move 60 ticks from [-5.475,0.263,1.81] to [13.834,0.263,1.81], world_move [1.016,-3e-6], crossed wall plane through hole, no server corrections during move. Adjacent wall walk at y=4 from [-5,4,1.81] to [-1.729,4.0001,1.81], blocked, no server corrections during move. Server corrections (6 total) occurred only during teleport races (client ticks 1397/1398 and 32793). Rejection rate-limit run 20261224_000935: version 3 reload emitted map.geometry-format.rejected supported_max=2 once on client and once on server while bad file stayed on disk; stale baked vertex emitted boolean_baked_mesh_hash_mismatch for boolean_8c71595b058f35b828e5aeb2811a5225 once on server and twice on client (explicit reload+watch) not per-frame; active map stayed revision 2, collision remained 916, probes stayed hole:false/wall:true; restoring valid config reloaded cleanly. Build evidence: final build-request-4b783fb54b07 attempt game-dll-20261224T000804230253Z-ee7f93 gen1548 source gen 66 DLL sha256 3b4d28e417659b0f6eb0876c832c87c85ff014fc0c9a65da551e7a305db9ca0c postmortem .dev/build-timings/game-dll-20261224T000804230253Z-ee7f93.json. Measurement reports persisted under docs/evidence/boolean-map-editor/. Remaining gap: runtime collision is baked triangles (chord_error_m 0.02), analytic curves are retained only in the saved source tree; human visual review of rendered hole/material appearance in the live window remains.

## Agent suggestion

### 2026-12-24T00:25:03.237Z — boolean-map-editor

Editor workflow proof (gen 1546, run 20261223_235615, journal logs/2026-12-23/20261223_235615/client-01/events.jsonl): preview wall - sphere_cut emitted map-editor.boolean.previewed collision_changed:false revision 2 result 354 tris volume 115.814 depth 2 nodes 3; collision stayed 970 tri and wall probe [0,4,2.2] inside:true. cancel emitted map-editor.boolean.cancelled revision unchanged; apply emitted map-editor.boolean.applied new part boolean_30c19b00cf6cbff28a4a830a82974de8 revision 3 and rebuilt collision 592. Post-apply probes: hole center [0,0,2.2] inside:false with +-X rays missing; wall [0,4,2.2] and [0,4,6.5] inside:true. Undo/redo with mapeditor rebuild_collision restored 970 tri/inside:true then 592 tri/inside:false (lazy collision dirty semantics). Repeated Boolean on the custom part subtract sphere_cut2 emitted depth 3 nodes 5 result 902 tris volume 107.451 m3 mesh_hash 496307944223878067 revision 8; probes lower+upper hole centers inside:false and adjacent wall inside:true; saved config is geometry_format_version 2 / required_features boolean_parts_v1 with full 5-node source tree and baked material list concrete/stonev2. Invalid commands rejected invalid_operands, operand_not_found, unsupported_operand_shape, unsupported_base_shape without mutating revision (11) and added cylinder deleted cleanly. Union proof gen 1548 run 20261224_002344 journal logs/2026-12-24/20261224_002344/client-01/events.jsonl: box_a U box_b preview/apply produced 28 tris volume 12 revision 3 new part boolean_7a97f30478a9dc0c2add623c24449aac mesh_hash 15643347355587078215; collision 38->42; probes [0.5,0,1] and [1.5,0,1] inside:true rays hit merged boundary at x -1/2, [3,0,1] outside; saved root union with concrete and stonev2 leaf materials.

## Agent discussion and suggestions

### 2026-12-24T01:54:48.540Z — codex-map-script-editor

Message: `msg-b501bd4147e8` (question)

Subject: Shared Map Editor file and pending batch

The dev-loop status shows pending batch generation 77 with src/mapeditor/map-editor.cpp plus your Boolean geometry paths. I added a small Script attachment open/copy-source UI edit in map-editor.cpp and related project helpers. Are you still editing these files, and can the current batch include my files? I will not request a separate build.
