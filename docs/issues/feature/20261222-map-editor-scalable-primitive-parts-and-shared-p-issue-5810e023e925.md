# issue-5810e023e925: Map Editor scalable primitive parts and shared physics

## Human report (verbatim, immutable)

> can u  make or find or expand the issue where replacing blocks in map editor with parts?
> 
> a part can be any shape, block, wedge, corner wedge, ladder, cone, sphere, etc
> and u can stretch a shape on whatevr axis u want
> so stertch a spehre to 3,1,1 = its a elongated spehre
> stretch a cone to like 1,1,10 = its like a long thin spike bc Z is up/down
> 
> can u make an issue abt this and then give  aprompt for another agent to fully finish the issue and then prove it by doing tings in map editor like parts putting all of them in the game adn proving they all are collidable and work same as other parts
> liek phsics for them works the same  and stuff


## Agent suggestion

### 2026-12-22T16:26:00.781Z — map-parts-issue

Implementation handoff and decision record (2026-12-22, context ctx-ecc02142593a)

Decision: expose parts as the common Map Editor authoring concept, with selectable shapes and independent XYZ dimensions in meters (Z up). A sphere at 3,1,1 is an ellipsoid; a cone at 1,1,10 is a tall thin spike. Reuse the existing map, transform, collision and physics owners. A separate visual-only shape path risks mismatched contact; keeping only boxes cannot satisfy the request. Verify by placing and physically testing every shape in the editor.

Prompt for the implementing agent

Fully implement issue-5810e023e925 in the shared checkout. Read AGENTS.md, docs/ROUTER.md, the routed entity-editor, collision, movement/surface-traversal and ladders specs, and runtime proof/build coordination rules. Inspect existing implementation and related issue-df8a47013261 before changing anything. Preserve existing maps and unrelated edits.

1. Trace the existing block and shape data, editor placement/selection/gizmos, serialization, rendering, collision and physics paths. Update the relevant spec and Decision log first for cross-owner behavior. Name rule IDs, good/bad events, numeric tolerances and failure cases. Reuse canonical owners and names; identify unsupported shapes explicitly.
2. Make the editor offer block, wedge/ramp, corner wedge, ladder, cone, sphere and other existing supported primitives. Place each, change shape where supported, move, rotate and independently scale X/Y/Z using numeric fields and gizmos. Keep identity, material, collision and anchored settings. Verify undo/redo, copy/paste and save/reopen. Preserve legacy block maps and defaults.
3. Match rendered surface, picking, raycasts and actual collision to the transformed shape. Apply scale once in local axes before rotation. Handle nonuniform spheres as ellipsoids and cones as elliptical cones. Use the same physics/contact path as other parts, including static and movable bodies where supported, mass/inertia and contact response. Preserve ladder climb volumes and traversal. Check empty space inside bounding boxes but outside curved or sloped surfaces. Never silently substitute a box collider.
4. Build only through the root dev-loop approval and batch protocol. Launch a pinned real run, use the Map Editor to build a showcase containing every shape, including sphere 3,1,1 and cone 1,1,10, plus rotated and nonuniform examples. Play it, walk onto and against each shape, drop or move a dynamic body onto surfaces, test ladder climb and collision disabled. Record expected and measured contacts and misses per shape, including positions, dimensions, normals and tolerances where applicable. Verify server/client agreement with two clients for replicated parts.
5. Save, reopen and play the same world again. Capture screenshots or video of actual editor and gameplay results alongside exact run IDs, generation/SHA and events.jsonl paths. Compare before/after evidence and record failures honestly. If a shape fails, fix its owning path and repeat. A compile or synthetic test alone does not complete this issue. Record technical review and leave human visual acceptance for the human reviewer. Link proof to tasks and update issue status only when supported.

Related umbrella issue-df8a47013261 and parent issue-565902eed8a7 remain separate. Implementation and runtime proof are currently unverified.

## Agent suggestion

### 2026-12-22T18:02:15.291Z — rpg-workflow-review

RPG author reports gizmo/outline move or scale while actual block remains in place during play. Verify authored versus live physics/render transform ownership for unanchored parts; capture visible pose and authoritative state before/after. Avoid assuming this is only a rendering defect.

## Research finding (test)

### 2026-12-31T00:40:08.233Z — game-authoring-plan

Finding: `finding-d668ac06ab88` (pass)

Runtime proof on generation 1722 DLL f1ef15fc... (run 20261231_003920, headless isolated rpg-grasslands, scenario game_authoring_shape_request_v1): PASS 11/11. editor.request world.create created wedge, cylinder (arc 270, segments 12), cone (radius_top 0.2) and sphere (size 3,1,1 intent) with completed events; world.shape changed shape_wedge to sphere and emitted map-editor.block.shape; world.group_model grouped two objects; world.set_primary set primary; unsupported profile create rejected reason unsupported shape; missing shape change rejected not_found; no crash. Caveat: this proves request/editor operations, not nonuniform ellipsoid rendering (sphere still uses size.x radius) or dynamic shape physics/contact yet. Journals logs/2026-12-31/20261231_003920; result scenario-results/game_authoring_shape_request_v1-*.json.

Data: {
  "collected_utc": "2026-12-31T00:40:08.117Z",
  "commit": "6cf2756ca031fc8001464703d0a2de12dcecc983",
  "dirty": true,
  "file_sha256": "b2a0e0db35958a1f98fe0fbb1139de33acfb8c1c33cff1e0e3d4b47e4aba5fce",
  "generation": 1722,
  "path": "devscripts/scenarios/game_authoring_shape_request_v1.json",
  "result": "PASS 11/11",
  "run_id": "20261231_003920"
}

## Research finding (test)

### 2026-12-31T01:30:17.489Z — game-authoring-plan

Finding: `finding-86b5bab865a3` (observed)

Generation 1725 runtime save/reopen shape proof PASS but physics proof counterevidence. Runs 20261231_012448 (project game_authoring_stage1_physics_a, 17/17 assertions) and clean variant 20261231_012844 (game_authoring_stage1_physics_clean_v1, 17/17): authored wedge/cylinder/cone/sphere/anchor/hanging and 20m rope save via editor.project.saved, reopen via mapeditor open (creator.project.action.applied), world.inspect restores shapes/rope, Play Test emits editor.runtime.spawned rope_count=1 and return works. HOWEVER manual review of playtest rope samples (runtime_generation 11) shows physics defect: entity mapped to s1_hanging changes from editor mass 418879.03 kg at [40,0,13.926] to mass 30.0 kg at [0.41,0,2.38] at playtest start; endpoint distance reaches 49.36 m for a 20 m rope (14/95 samples within_limit=false), speed >10 m/s, then settles near 18 m; in 012448 (obstacle scene) distance reached ~35 m and ball bounced. Pre-playtest samples (gen 8-10) are editor preview only (ball stuck at 13.926 due static self-copy, within_limit true but not valid playtest proof). Do not accept the scenario PASS as physics proof; rope/gravity in Play Test is regressed/unproven on gen 1725. Screenshot logs/2026-12-31/20261231_012448/client-01/screenshots/1980-stage1_shape_rope_playtest.png.

Data: {
  "collected_utc": "2026-12-31T01:30:17.393Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "f553a517ed82fec4fab32234f6db98b02cbf6b676ed4e65da8d435e6fcf67d4a",
  "generation": 1725,
  "path": "devscripts/scenarios/game_authoring_stage1_save_reopen_physics_v1.json",
  "result": "save/reopen PASS; playtest rope physics FAIL/counterevidence",
  "run_id": "20261231_012448",
  "run_id_2": "20261231_012844"
}

## User context

### 2026-12-31T01:32:23.165Z — opencode

<!-- user-context:ctx-e2075d1e9876 -->
Context: `ctx-e2075d1e9876`
Source reference: `ses_d36bcee1bffeVskah5BvQ85nNL:msg_2c9ba0afd001iIfBpIx9dgXq7l`

```text
Continue the persisted plan. First investigate and fix the editor-to-Play-Test physics discrepancy recorded on issue-5810e023e925. Trace the identity, mass, transform and constraint handoff. Prove the fix using moving runtime entities and tick-by-tick evidence. Then continue Stage 1 using the existing issues.
```

## Attempt

### 2026-12-31T01:33:57.066Z — game-authoring-plan

Source: build (build-request-6eb0e3f9bd9f:requested)
Hypothesis: Fix editor/playtest runtime object identity and rope constraint handoff
Result: unknown
Files: src/editor/creative-authoring.h, src/editor/creative-authoring.cpp, src/physics/runtime-objects.cpp
Build: build-request-6eb0e3f9bd9f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-31T01:34:10.060Z — opencode

<!-- user-context:ctx-3330c209e16e -->
Context: `ctx-3330c209e16e`
Source reference: `ses_d36445361ffe30EFfQDsWaZ2ld:msg_2c9bbad4d002v4deIU9kGJNjr0`

```text
You are a subagent spawned by another session.
Observe build request build-request-6eb0e3f9bd9f (agent game-authoring-plan, issue issue-5810e023e925) through root dev-loop until terminal (published/failed/superseded). Do not start/approve builds, edit files, or start/stop runs. Report concisely: attempt id, status, generation, DLL sha if published, first compile/link error if failed, postmortem summary, pending_after_generation. Bound ~12 min.
```

## Research finding (test)

### 2026-12-31T01:36:51.503Z — game-authoring-plan

Finding: `finding-29e52f0993ca` (pass)

Editor-to-Play-Test physics fix verified on generation 1726 (DLL a34906dd...), isolated visible run 20261231_013555, scenario game_authoring_stage1_physics_fix_v1 PASS 18/18. Root cause: clearRuntimeObjects("listen-server-start") cleared PhysicalEntitySystem/ConstraintSystem but AuthoredRuntimeState kept stale blockEntities/constraints and same signature skipped resync; stale entity id aliased unrelated 30kg body near origin. Fix: resetAuthoredPhysicsRuntime(reason) on runtime.objects.clear clears tracking/signature; syncRuntime drops stale ids and respawns at authored pose. Evidence: editor.runtime.reset reason listen-server-start (GENERAL_387), generation10 spawned entity id1 mass 418879.03 kg at [40,0,15] with constraint_count1; tick-by-tick rope samples: server_tick 0 z15.000 dist15.000; 6 z13.666 dist16.334; 12 z9.863 dist20.137 (overshoot, taut true, within_limit true); 18 z9.986 dist20.014 vel0.58; 24+ steady 20.014-20.015 within_limit all 93/93; no samples outside 20.25m; return regenerated editor preview gen12. Screenshot logs/2026-12-31/20261231_013555/client-01/screenshots/1958-stage1_shape_rope_playtest.png. Journal logs/2026-12-31/20261231_013555.

Data: {
  "collected_utc": "2026-12-31T01:36:51.394Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "d758937e157dbb71559e8703d91286b183cb5ba1ffd837a580a8ea970bfdb215",
  "generation": 1726,
  "path": "devscripts/scenarios/game_authoring_stage1_physics_fix_v1.json",
  "result": "PASS 18/18, rope settles 20.014m all samples within limit",
  "run_id": "20261231_013555"
}
