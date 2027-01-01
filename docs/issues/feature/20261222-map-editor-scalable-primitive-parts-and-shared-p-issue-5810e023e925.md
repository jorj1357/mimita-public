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

## Agent suggestion

### 2026-12-31T19:29:08.455Z — sphere-ragdoll-investigation

User context ctx-a4aab4881431 reports: ragdolling on the sphres i can put arms thru it and theres a hole too in spheres but good and collides pertt good. Source inspection found buildSphere in src/map/map-authored-geometry.cpp loops r+1 < rings, omitting the final south-pole band. This is a likely geometry hole; reproduce and verify render/collision in a pinned Play Test. Ragdoll arm penetration needs separate contact tracing under RAG-011/RAG-017; the user observation is not yet a runtime diagnosis. Preserve current live run.

## User context

### 2027-01-01T00:39:10.708Z — opencode

<!-- user-context:ctx-3a2bab94e75a -->
Context: `ctx-3a2bab94e75a`
Source reference: `ses_d315055e4ffewh4M29vessV7ju:msg_2ceafaa16001KjO18OGkncoZc9`

```text
MISSION — Live editable Parts and physical unanchoring

Repository
C:\mimita-v9

I want Parts in Map Editor to behave like real editable objects.

When I change position, rotation or size, I want the selected
object to update immediately.

When I unanchor an object, the actual existing object should
become physically simulated. Investigate the current behavior
where it appears to create or use an old object_spawn path.

The goal is one coherent object system that works in the editor,
Play Test, Luau and multiplayer.

1. READ AND COORDINATE

Read AGENTS.md, docs/ROUTER.md and relevant routed specs.

Follow shared-checkout coordination, edit leases, build approval,
root dev-loop and runtime-proof requirements.

Inspect active agents before editing shared files.

Search existing issues first, especially:
- issue-5810e023e925 — primitive parts and physics
- issue-0ab11baa2e13 — shared object operations
- issue-e449b56a4e8b — authored actors
- Related Map Editor transform and physical entity issues

Extend existing issues when they already own the problem.
Create focused issues only for genuinely separate gaps.

Preserve the user's live game and unrelated edits.

2. CREATE OR UPDATE THE ISSUE

Record my exact report and link its context.

Include:
- Expected and observed behavior
- Reproduction steps
- Relevant code owners
- Existing implementations to reuse
- Root-cause hypotheses
- Evidence and unknowns
- Acceptance conditions
- Runtime proof procedure
- Time tracking
- Risks and dependencies

Do not assume object_spawn is the cause. Trace it.

3. RESEARCH BEFORE IMPLEMENTATION

Trace these paths end to end:

A. Position
- Viewport gizmo
- Inspector X/Y/Z fields
- MapConfigRegistry
- Render transform
- Collision transform
- Physical entity transform
- Save/reopen
- Network replication

B. Rotation
- Inspector and viewport rotation
- Local versus world coordinates
- Parent transform composition
- Collision orientation
- Physical angular state

C. Size
- Independent X/Y/Z editing
- Shape geometry
- Collision geometry
- Dynamic body dimensions
- Mass/inertia updates where appropriate
- Save/reopen

D. Anchoring
Find the exact code path for:
- Anchored → unanchored
- Unanchored → anchored
- object_spawn or equivalent conversion paths
- Runtime entity creation and destruction
- Stable object IDs and runtime entity mappings
- Constraints, scripts and child references

Identify the first incorrect step from the actual evidence.

Check whether the editor is rendering a stale static copy
beside a simulated body.

4. DEFINE THE SHARED CONTRACT

Update the relevant spec before cross-subsystem changes.

Desired behavior

- One stable authored object identity.
- Position, rotation and size update visibly while editing.
- Inspector, gizmo and Luau use shared object operations.
- Collision follows the effective transform and shape.
- Anchoring changes physical behavior of the same logical object.
- If a runtime body must be created internally, preserve the
  authored identity and explicitly map the runtime body to it.
- No duplicate visible or collidable copy.
- No orphaned physics body.
- Children, scripts and constraints retain correct references.
- Invalid edits leave the previous valid state intact.
- Undo/redo and save/reopen preserve the correct properties.

Define ownership during dragging and during physics simulation.
Avoid competing editor and physics transform writers.

5. IMPLEMENT IN SMALL COMPLETE SLICES

Start with position/rotation/size live updates.

Then implement the anchoring transition using the existing
physical entity and constraint systems.

Reuse existing owners. Avoid parallel transform stores,
duplicate collision systems or a second object registry.

6. PROVE THROUGH THE REAL GAME

Use the existing autonomous operator, evidence packets,
screenshots, clips and dev-loop viewer.

Create a fresh isolated test project.

Required interaction

1. Open Map Editor through the game.
2. Create a Part using real UI input.
3. Select it in Explorer.
4. Drag its position gizmo.
5. Edit position fields while observing the viewport.
6. Rotate it using gizmo and inspector.
7. Resize it independently on all three axes.
8. Verify rendered and collision geometry agree.
9. Unanchor the selected object.
10. Enter Play Test and observe gravity and collisions.
11. Verify the original object identity still resolves correctly.
12. Re-anchor it and verify it stops simulating.
13. Save, reopen and repeat.
14. Verify both clients see the same authoritative object.

Use real UI interactions for UI proof. Named commands may
prepare fixtures but cannot replace proof of a visible control.

7. COLLECT EXACT EVIDENCE

For each operation record:
- Run/build identity
- Object ID
- Runtime body ID where applicable
- Tick and frame timestamps
- Old and new position/rotation/size
- Anchored state
- Collision state
- Render and physics ownership
- Relevant event IDs
- Before/after screenshots
- Short clip of the transition

Check negative cases
- Invalid dimensions
- Non-finite transforms
- Deleted object during editing
- Parent moved or rotated
- Constraint attached to object
- Repeated anchor/unanchor
- No duplicate body or stale collision
- Undo/redo

Where numeric events cannot prove visual correctness,
capture a frame sequence and explicitly leave human
visual acceptance open.

8. FIX FAILURES AND REPEAT

If the test fails, use the evidence to find the first
incorrect owner.

Fix within the approved scope, rebuild through the root
dev-loop and rerun the real scenario.

Do not weaken assertions to obtain a pass.

If the existing operator cannot perform a required interaction,
extend the shared input/observation path where appropriate.

9. DELIVER

Update existing issues and the continuation handoff.

Provide:
- What was actually broken
- Exact root cause
- Code and spec changes
- Build identity
- Run IDs and journal paths
- Screenshots and clips
- Before/after measurements
- Two-client results
- Remaining limitations

I should be able to open dev-loop Client windows and
watch the AI manipulate the Part and test its physics.

Continue until the scoped acceptance conditions pass.
Ask me only when a genuine product decision is required.
```

## User context

### 2027-01-01T00:42:12.552Z — opencode

<!-- user-context:ctx-153a07aa65df -->
Context: `ctx-153a07aa65df`
Source reference: `ses_d315055e4ffewh4M29vessV7ju:msg_2ceb275e4001W8CbawMhyZc6xk`

```text
MISSION — Make Map Editor Parts real, editable physical objects

Repository
C:\mimita-v9

GOAL

I want to create Parts inside MiMITA, move and resize them live,
connect them using ropes and other constraints, unanchor them,
and watch them behave naturally in Play Test.

Every object should retain its identity across editing, physics,
scripts, selection, save/reopen and multiplayer.

I also want AI agents to operate the editor like a human, discover
problems independently, fix confirmed defects, and prove the results
through real gameplay, screenshots, clips and structured events.

Research thoroughly before implementing. Find and reuse existing
systems wherever possible.

1. READ AND COORDINATE

Read AGENTS.md, docs/ROUTER.md and all relevant routed specs.

Follow the repository's shared-checkout, build approval, dev-loop,
issue, time-tracking, changelog and runtime-proof requirements.

Inspect active agents and leases before editing.

Search existing issues, especially

- issue-5810e023e925 — primitive Parts and physics
- issue-eb696e143a41 — authored physical constraints
- issue-0ab11baa2e13 — shared object operations
- issue-d021422a7e40 — Explorer interactions
- issue-e449b56a4e8b — authored actors
- issue-82831e7535e5 — AI game operation
- issue-d5ea6b6b7baf — bounded autonomous operator
- issue-e69e3db5d882 — evidence packets

Find other relevant existing issues for picking, transforms,
physical entities, collision, constraints and replication.

Reuse existing issues where appropriate.
Create focused issues for genuinely uncovered problems.

Preserve unrelated work and live user-owned sessions.

2. CREATE OR UPDATE COMPLETE ISSUES

Record my report verbatim through the existing context workflow.

For each confirmed problem include

- User goal
- Exact observed behavior
- Reproduction steps
- Expected behavior
- Existing code owners
- Existing implementations to reuse
- Confirmed findings versus hypotheses
- First incorrect step in the data path
- Acceptance conditions
- Expected and forbidden events
- Runtime proof procedure
- Dependencies and risks
- Time tracking

Do not assume every reported symptom has the same root cause.

3. RESEARCH LIVE TRANSFORMS

Trace position, rotation and size through

- Viewport gizmo
- Inspector fields
- Explorer selection
- Shared object operations
- Authored object storage
- Render geometry
- Collision geometry
- Physics body
- Luau access
- Save/reopen
- Network replication

Expected behavior

- Dragging a gizmo updates the actual object continuously.
- Editing position fields updates the viewport immediately.
- Rotation works in the appropriate local/world coordinate space.
- Size can change independently on X/Y/Z.
- Rendering and collision follow the same effective transform.
- Parent transforms are composed correctly.
- Undo/redo restores the previous complete state.
- Invalid values leave the previous valid state intact.

Investigate whether any visible object is using a stale transform
or whether render, collision and physics have competing owners.

Define the transform owner while dragging and while simulation runs.

4. RESEARCH ANCHORING AND UNANCHORING

When I unanchor a Part, I expect the same logical object to become
physically simulated.

Trace the current path, including any object_spawn or equivalent
conversion behavior.

Investigate

- Anchored to unanchored
- Unanchored to anchored
- Runtime body creation and destruction
- Stable authored object IDs
- Runtime body IDs
- Collision registration
- Duplicate static geometry
- Orphaned bodies
- Constraints and endpoints
- Child Parts and scripts
- Network state

Expected behavior

- Unanchoring preserves the object's logical identity.
- The object falls under gravity when Play Test is running.
- It collides with the world and other physical objects.
- Re-anchoring stops simulation at its current valid pose.
- Explorer still selects the same object.
- Scripts and constraints retain valid references.
- There is exactly one effective visible/collidable representation.
- Repeated anchor toggles do not create duplicate bodies.
- Save/reopen preserves the intended authored state.

Internal physics-body creation is acceptable when necessary,
provided the existing authored identity remains stable and the
mapping is explicit.

5. RESEARCH EXACT SHAPE PICKING

I want selection and picking to respect the actual shape.

Current reported example

A cone-shaped Part still selects like a box.

Investigate the complete picking path for

- Block
- Sphere and stretched ellipsoid
- Cylinder
- Cone
- Wedge
- Corner wedge
- Custom mesh/profile
- Boolean geometry with holes, where supported

Expected behavior

- A ray hitting the visible cone surface selects the cone.
- A ray passing through empty space inside its bounding box
  does not select it.
- A stretched sphere is selected according to its actual shape.
- Rotation and non-uniform size are respected.
- Holes and concave spaces remain open to picking where the
  authored geometry contains them.
- Occluded objects are not selected through another solid object.
- The selected object ID matches the actual surface hit.
- Gizmos remain usable after selection.

Bounding boxes may be used for broad-phase acceleration.
Final picking must use the actual shape or an accurate equivalent
that matches the visible surface within a documented tolerance.

Inspect existing raycast and authored geometry owners before
adding another picking implementation.

Clarify separately how selection outlines and gizmo handles appear.
A shape may have a bounding-box manipulation gizmo while its
actual surface hit test follows the shape.

6. VERIFY SHAPE GEOMETRY AND COLLISION

Inspect the existing shared authored geometry and physics paths.

Check for

- Missing sphere pole triangles
- Open or incorrectly wound surfaces
- Incorrect normals
- Render/collision dimension mismatches
- Non-uniform scaling errors
- Incorrect dynamic collision shapes
- Invisible bounding-box collision
- Stale geometry after editing

Verify each supported shape using meaningful rays and contacts.

Examples

- A ray through empty space beside a cone misses.
- A ray through its actual surface hits.
- A sphere has no unintended holes.
- A falling body lands on the curved surface.
- A wedge supports sliding and resting on its slope.
- A rotated cylinder collides in its rotated orientation.
- Changing size updates collision and relevant mass/inertia.
- collision=false removes physical collision as specified.

Check static and dynamic versions.

Use the same geometry and physics owners where possible.

7. PROVE CONSTRAINTS AS A CONNECTED PHYSICS SYSTEM

Reuse the existing ConstraintSystem and authored constraint model.

Cover the supported constraint kinds

- Rope
- Point
- Rod
- Spring
- Hinge
- Motor
- Weld

Create an actual test scene with an anchored support and multiple
unanchored Parts hanging from it.

Include several different constraint types and moving bodies.

The scene should exercise

- Hanging ropes under gravity
- A rigid welded assembly
- A swinging hinge
- A spring compressing and extending
- A rod maintaining its distance
- A motor driving a hinge
- Bodies swinging into each other
- Bodies hitting the floor and nearby geometry
- Multiple constraints interacting in one scene

Use randomized reproducible seeds for additional arrangements.
Respect currently supported constraint topology and validation.
Record the seed for every generated scene.

Check

- Rope length stays within its defined tolerance.
- Rod distance remains stable.
- Hinge anchors and axes remain aligned.
- Motor behavior respects its configured limits.
- Welded Parts preserve relative transforms.
- Springs remain finite and behave consistently with their settings.
- Bodies cannot pass through solid geometry without a valid reason.
- Contacts produce plausible movement.
- Bodies settle without persistent excessive jitter.
- No NaN, infinite velocity or exploding transforms.
- No duplicate bodies or lost constraint references.
- Editing an endpoint updates the correct connection.
- Removing a Part cleans up or rejects affected constraints
  according to the spec.

Define numeric tolerances in the relevant spec.

Measure transient motion separately from settled behavior.
Include penetration depth, constraint error, velocity and
orientation drift where applicable.

Do not declare physics correct merely because a constraint exists
or a single frame looks right.

8. AUTONOMOUS REAL-GAME PROOF

Use the existing

- devscripts/agent-operator.py
- devscripts/agent-evidence.py
- devscripts/agent-clip.py
- dev-loop Client windows viewer
- Existing input and editor command paths
- Existing events.jsonl journals

Create a fresh isolated project.

Have the AI

1. Open Map Editor.
2. Create Parts through real UI controls.
3. Select Parts in Explorer.
4. Select a cone by its actual surface.
5. Click empty space inside its bounding box and verify a miss.
6. Drag position gizmos.
7. Edit position, rotation and size fields.
8. Observe updates immediately.
9. Unanchor a Part.
10. Start Play Test.
11. Observe gravity and collisions.
12. Return to editing.
13. Create an anchored support.
14. Add hanging Parts and connect constraints.
15. Save and reopen.
16. Run Play Test.
17. Observe the connected assembly moving and colliding.
18. Apply an allowed perturbation or initial motion.
19. Measure constraint error, contact behavior and jitter.
20. Re-anchor and unanchor a selected Part.
21. Verify stable object identity.
22. Join with a second client.
23. Compare authoritative and replicated movement.
24. Capture screenshots and short clips.
25. Return to the editor and inspect the same objects.

Use real pointer interactions for claims about visible UI controls.

Commands may prepare fixtures and exercise shared APIs.
Label command-driven actions honestly.

If a click or drag fails, identify the first missing stage.

Do not count a command returning success as proof that the
visible or physical result happened.

9. COLLECT EVIDENCE

For every relevant action record

- Run ID and build identity
- Client/server identity
- Object ID and runtime body ID
- Tick and frame timestamp
- Input requested and delivered
- Intended owner consumed input
- Before/after transform
- Shape dimensions
- Anchored and collision state
- Selected surface and ray hit
- Constraint IDs and endpoints
- Physics measurements
- Visible result
- Save/reopen or replication result
- Raw journal references

Capture screenshots from useful angles.

For sphere and cone tests, inspect multiple directions,
including underneath.

For physics, capture frame sequences showing movement over time.

For multiplayer, capture both clients and server evidence.

Use bounded evidence extraction so the AI can inspect the
failure window without reading entire journals.

Mark human visual acceptance separately.

10. NEGATIVE AND REGRESSION CASES

Verify

- Invalid dimensions
- Non-finite transforms
- Click outside actual shape
- Click behind an occluding object
- Rotated and stretched shapes
- Parent transform changes
- Deleted object during editing
- Repeated anchor/unanchor
- Constraint endpoint deleted
- Invalid constraint parameters
- Undo/redo
- Save/reopen
- Client disconnect/reconnect where applicable
- No stale render or collision copies
- No orphaned physics entities

Preserve existing working rope, actor, ladder and editor behavior.

11. IMPLEMENT IN SMALL COMPLETE SLICES

Suggested order

A. Accurate shape picking and geometry
B. Live transform and size editing
C. Stable identity through anchor/unanchor
D. Connected constraint physics and collision
E. Multiplayer and save/reopen
F. Autonomous integrated proof

Adjust ordering if source investigation shows a real dependency.

For cross-subsystem changes, update the relevant spec first.

Use the existing root dev-loop and approved build requests.
Follow build notes, coordination and postmortem requirements.

Do not create a second physics engine, object registry,
transform store or input system.

12. AUTONOMOUS FAILURE RECOVERY

When a check fails

- Capture the relevant event window and frames.
- Identify the first incorrect owner.
- Explain the observed failure in the issue.
- Fix the confirmed cause within scope.
- Build through the canonical dev-loop.
- Rerun the actual failing interaction.
- Compare before/after measurements.

Use bounded retries.

Do not weaken assertions to make tests pass.
Do not claim completion from compilation alone.

13. FINAL DELIVERABLE

Update the existing issues, specs, proof records and handoff.

Provide

- What was broken
- Confirmed root causes
- Code and spec changes
- What the AI actually did in the game
- Build generation and identity
- Run IDs and journal paths
- Before/after measurements
- Screenshots and short playable clips
- Two-client results
- Remaining limitations
- Human visual review status

Keep the dev-loop viewer available for watching the agent's
owned test session where supported.

The final demonstration should let me watch the AI create a
hanging physical assembly, edit its Parts, connect constraints,
enter Play Test, observe collisions, and verify the result.

Continue through routine implementation and testing autonomously.
Ask me only when a genuine product decision is needed.
```

## Attempt

### 2027-01-01T00:57:49.479Z — plan-parts-live

Source: build (build-request-fc1879da1f53:requested)
Hypothesis: Exact authored shape picking, stable authored dynamic Part identity/gating, exact shape dynamic render/collision
Result: unknown
Files: src/map/map-authored-geometry.h, src/map/map-authored-geometry.cpp, src/mapeditor/map-editor.cpp, src/physics/physical-entity.h, src/physics/physical-entity.cpp, src/editor/creative-authoring.cpp, docs/specs/entity-editor/entity-editor.md
Build: build-request-fc1879da1f53 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T00:58:33.424Z — plan-parts-live

Confirmed 2027-01-01: authored block pick used rayOBB for every shape; fixed to AABB broadphase + shared buildAuthoredBlockWorldTriangles/mapBooleanTriangles exact raycast. Confirmed dynamic path converted every non-sphere block to PhysicalEntityShape::Box and ran during editor preview, creating a duplicate generated crate body; fixed to gate on active simulation, TriangleMesh with shared local triangles, stable persistenceId authored-block:<id>, same runtime body id updated on authored transform/size edits, and mesh rendering. Spec R-MAP-EDITOR-LIVE-PART-01 added. Build request build-request-fc1879da1f53 waiting behind active creator-authoring build.

## User context

### 2027-01-01T00:58:49.717Z — plan-parts-live

<!-- user-context:ctx-c1add7e4095c -->
Context: `ctx-c1add7e4095c`
Source reference: `ses_d315055e4ffewh4M29vessV7ju:msg_2cebb18d10015lOFgkNWyiypN2`

```text
Proceed with implementation using the proposed plan. Start with exact-shape picking, then live transforms and stable unanchoring. Coordinate shared files with active agents. Prove connected physics using a real hanging assembly, screenshots, clips, tick measurements and two-client evidence. Fix confirmed failures and rerun through the existing dev-loop.
```

## Attempt

### 2027-01-01T01:03:09.335Z — plan-parts-live

Source: build (build-request-bd369d02c78e:requested)
Hypothesis: Exact authored shape picking, stable authored dynamic Part identity/gating, exact shape dynamic render/collision, mirrored shape identity
Result: unknown
Files: src/map/map-authored-geometry.h, src/map/map-authored-geometry.cpp, src/mapeditor/map-editor.cpp, src/physics/physical-entity.h, src/physics/physical-entity.cpp, src/editor/creative-authoring.cpp, src/network/multiplayer-physical-entities.cpp, docs/specs/entity-editor/entity-editor.md
Build: build-request-bd369d02c78e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T01:23:50.161Z — plan-parts-live

Source: build (build-request-3b0ca8e14f7d:requested)
Hypothesis: Fix listen-host duplicate authored mirror, return-transition stray spawn, shared inspector rotation/scale events
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/editor/creative-authoring.cpp, src/network/multiplayer-physical-entities.cpp
Build: build-request-3b0ca8e14f7d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T01:56:11.280Z — plan-parts-live

Source: build (build-request-9aed61949782:requested)
Hypothesis: Replicate authored Part compact shape descriptor so late-joining clients build exact mirrors before map snapshot
Result: unknown
Files: src/editor/creative-authoring.cpp, src/network/multiplayer-physical-entities.cpp
Build: build-request-9aed61949782 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T02:17:35.089Z — plan-parts-live

Source: build (build-request-e0e6c983f26d:requested)
Hypothesis: Replicate authored id/shape for box/sphere, skip listen-host duplicates for all shapes
Result: unknown
Files: src/editor/creative-authoring.cpp, src/network/multiplayer-physical-entities.cpp, src/network/physical-entity-replication.cpp
Build: build-request-e0e6c983f26d generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T02:26:47.802Z — plan-parts-live

2027-01-01 proof: generation 1787 two-client run 20270101_022303: host exactly 4 authored bodies (cone/cylinder/sphere/box) no duplicates, client-02 4 authored mirrors persistence authored-block:<id> triangles 64/60/0/12, position diffs 0.00056/0.00056/0.02836/0.00000 m; clips docs/evidence/live-parts/20270101-022303-two-client-*.mp4. Single-client gen 1784 run 20270101_014004: real UI cone edits pos [0,0,8] rot30 scale[1.5,2.5,4], non-finite rejected, Play Test cone TriangleMesh fell from [0,0,8] to settled [0.804,-1.023,2.732], probe re-anchor wrote_back_pose=true then re-unanchor respawned same authored id; hanging rope/rod/spring/point finite (rope 8.014-8.019, rod max err .0202, point settled .00486). Picking run 20270101_014739: click (472,333) inside AABB corner miss, (515,380) surface hit pick_cone dist 6.493. Evidence docs/evidence/live-parts/20270101-live-parts-physics-proof.md. Human visual review open; spring heavy-load settled range 0.17 m not claimed; Boolean/profile late-join mirrors need map config.

## Agent suggestion

### 2027-01-01T02:26:59.363Z — plan-parts-live

Build postmortem action (gate 6): gen 1784 attempt game-dll-20270101T012909419917Z-dbd295 compiled 53 TUs with slowest map-editor.cpp 119.2s, creative-authoring.cpp 77.4s, physical-entity.cpp 76.0s; max per-TU queue wait 534s under concurrent creator-authoring build; peak CPU 100%, min free RAM 427MB. Gen 1787 attempt game-dll-20270101T021856174641Z-665511 took 601s against 45s expectation, compile 516.6s under host contention. Suggestion: avoid parallel whole-game builds, reduce map-editor/creative-authoring include cost in a separate slice; no source fix in this task because compile timing is not the functional defect.

## Context

### 2027-01-01T02:27:10.319Z — plan-parts-live

paths: ['src/map/map-authored-geometry.h', 'src/map/map-authored-geometry.cpp', 'src/mapeditor/map-editor.cpp', 'src/editor/creative-authoring.cpp', 'src/physics/physical-entity.h', 'src/physics/physical-entity.cpp', 'src/network/multiplayer-physical-entities.cpp', 'src/network/physical-entity-replication.cpp', 'docs/specs/entity-editor/entity-editor.md']
related_build: generation 1787 final; 1784 single-client/picking
related_run: 20270101_022303
evidence: {'text': 'docs/evidence/live-parts/20270101-live-parts-physics-proof.md'}
proof_expectation: Single-client real UI cone edits, non-finite rejection, Play Test gravity/rest, probe re-anchor writeback and re-unanchor stable id; real-click cone corner miss and surface hit; hanging rope/rod/spring/point finite and within rope/rod/point tolerances; two-client four authored mirrors matching within 0.03m. Human visual review open.

## Attempt

### 2027-01-01T02:35:29.287Z — plan-parts-live

Source: build (build-request-5bed5166efc2:requested)
Hypothesis: Defer late-join authored spawns until map config and clear authored preview before playtest shutdown
Result: unknown
Files: src/network/multiplayer-context.h, src/network/multiplayer-context.cpp, src/network/multiplayer-physical-entities.cpp, src/mapeditor/map-editor.cpp
Build: build-request-5bed5166efc2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T02:55:44.643Z — plan-parts-live

Source: build (build-request-5e7646a649b1:requested)
Hypothesis: Defer late-join authored spawns until map config, clear authored preview before shutdown; refreshed stale packet ledger
Result: unknown
Files: src/network/multiplayer-context.h, src/network/multiplayer-context.cpp, src/network/multiplayer-physical-entities.cpp, src/mapeditor/map-editor.cpp, config/hot-reload/packet-ledger.json
Build: build-request-5e7646a649b1 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T04:03:26.723Z — plan-parts-live

2027-01-01 gap closure: gen 1787 run 20270101_023641 dynamic world.transform during Play Test updated same runtime body id dyn_part=2 in place (mass 320->1080, updated event, no duplicate); tuned spring 216 samples 73 reversals settled range 0.0321m <=0.05; gen 1788 run 20270101_033423 shutdown race fixed (no spawn between network-shutdown and listen-server-stop resets) and late-join Boolean block boolean_d303... deferred then mirrors after map config with local_triangles=28 and authored persistence id. Evidence docs/evidence/live-parts/20270101-033423-*.json and 20270101-023641-targeted-measure.json.
