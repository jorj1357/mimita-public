# issue-eb696e143a41: Authored physical constraints Weld, Rod, Spring, Motor, Point and Hinge

## Human report (verbatim, immutable)

> attachment = parent like any other object; rope = parent; rod = parent even though i never tested it


## Agent suggestion

### 2026-12-31T01:44:24.246Z — plan-constraints

Plan-mode review on generation 1726 (read-only; no code/build/run claimed):

Current first missing steps:
1. MapConfigRegistry/AuthoredRope and creative-authoring syncRuntime only wire rope. Add Object Rod/Spring/Weld/Motor creates an inert MapAttachment child with no endpoint refs or runtime params.
2. ConstraintSystem has Point, Hinge (without motor), Slider, Spring and Rope. It has no Fixed/Weld solver, no rigid two-sided distance/Rod solver, and Motor exists only as a Hinge flag.
3. The creative-authoring endpoint helper resolves only local translation and ignores block/attachment rotations; hinge/motor axis and proper endpoint frames need one shared transform owner with MapEditor.

Proposed slices (each ends with build through root dev-loop, current-generation save/reopen and Play Test multi-tick evidence plus negative rejection evidence):
A. Add rule R-MAP-EDITOR-CONSTRAINT-01 and one canonical authored constraint record (kind, two stable endpoint ids, enabled, params; legacy ropes read/migrated). Share endpoint frame resolution with MapEditor and include constraints in undo/save/load. Regression: existing rope proof remains green.
B. Wire Point end-to-end through MapEditor, inspector, Add Object, terminal and editor.request; save/reopen/Play Test sample event; reject missing/self/cycle/invalid/no-dynamic-endpoint unchanged.
C. Add Rod (rigid two-sided distance) to ConstraintSystem and authoring/UI; prove fixed distance while allowing free rotation.
D. Expose Spring authoring (stiffness, damping, rest length, optional force cap) and prove oscillation then settling.
E. Add Hinge + Motor (motorized hinge axis, target speed, max torque) using endpoint frames; prove axis/anchor constraints and target angular speed.
F. Add Fixed to ConstraintSystem and Weld authoring; prove a welded pair stays rigid under gravity/collision.
G. Extend Explorer/overlay/inspector endpoint picker and real-pointer UI scenario, two-client agreement, all-kinds scene save/reopen/Play Test, and existing rope regression.

Scope note: break limits are not exposed for impulse constraints until the solver owns reaction-force/torque reporting; Spring may keep its existing breakForce. Constraint-graph cycles are rejected in the initial two-body set per acceptance (object-parent cycles also rejected). Ropes are the same record kind, not a second system.

Coordination note: src/editor/creative-authoring.cpp currently has an active lease held by game-authoring-plan; implementation must message/coordinate before editing it and start in unleased files if needed.

## User context

### 2026-12-31T02:03:23.864Z — opencode

<!-- user-context:ctx-9080ddf343ed -->
Context: `ctx-9080ddf343ed`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2c9d66feb001IBFHQ599b3OJt4`

```text
Proceed in implementation mode with the proposed Point end-to-end slice under issue-eb696e143a41. Follow the repository's build and coordination rules. Create the connection through real editor controls and Luau, save and reopen, enter Play Test, and verify the actual physical motion using screenshots and tick measurements. Fix failures and repeat. Continue through the remaining constraint slices once each is proven.
```

## Assignment

### 2026-12-31T02:04:42.004Z — game-constraints

Owner: game-constraints

## Attempt

### 2026-12-31T02:16:29.484Z — game-constraints

Source: build (build-request-f44b5bf85001:requested)
Hypothesis: issue-eb696e143a41 authored constraints Point end-to-end and remaining kinds
Result: unknown
Files: src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/physics/constraints/constraint.h, src/physics/constraints/constraint-system.cpp, src/physics/constraints/constraint-debug.cpp, src/physics/constraints/constraint-commands.cpp, src/editor/creative-authoring.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp
Build: build-request-f44b5bf85001 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:25:12.381Z — game-constraints

Source: build (build-request-2737c40c2860:requested)
Hypothesis: generation 1727 pending creative-authoring delta; rebuild for coherent runtime proof
Result: unknown
Files: src/editor/creative-authoring.cpp
Build: build-request-2737c40c2860 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:29:43.366Z — game-constraints

Source: build (build-request-881b99690910:requested)
Hypothesis: constraint solver iteration fix after run 20261231_022649 anchor tolerance failure
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-881b99690910 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:35:18.006Z — game-constraints

Source: build (build-request-f5ea3c6f1faf:requested)
Hypothesis: constraint position-beta fix after run 20261231_023334 anchor tolerance
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-f5ea3c6f1faf generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:38:48.071Z — game-constraints

Source: build (build-request-6b49761b695d:requested)
Hypothesis: constraint projection tightening after run 20261231_023704 settled anchor error
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-6b49761b695d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:45:44.186Z — game-constraints

Source: build (build-request-4ff4280e8e7e:requested)
Hypothesis: split point/hinge projection after run 20261231_024251 velocity jitter
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-4ff4280e8e7e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T02:55:01.223Z — game-constraints

Source: run
Hypothesis: Unified authored constraint record + shared endpoint frames + Point/Hinge split projection and Rod/Fixed solvers produce save/reopen Play Test physics
Result: pass
Files: src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/physics/constraints/constraint.h, src/physics/constraints/constraint-system.cpp, src/editor/creative-authoring.cpp, src/mapeditor/map-editor.cpp, docs/specs/entity-editor/entity-editor.md
Build: build-request-4ff4280e8e7e generation=1732
Run: 20261231_025100
Evidence: docs/evidence/authored-constraints/20261231_025100-authored-constraints-proof.md
Next: Remote two-client constrained-body agreement and real UI inspector edit/delete proof; then ladders issue-85972a461f00
Lesson: Baumgarte velocity bias on hanging offset joints leaves gravity-step anchor error and velocity jitter; zero-bias velocity plus direct translational projection fixes Point/Hinge. Test rig geometry and mass must be clear of anchors and within motor torque.

## Research finding (test)

### 2026-12-31T02:55:12.515Z — game-constraints

Finding: `finding-65f27a091b30` (verified)

Run 20261231_025100, generation 1732, scenario authored_constraints_playtest_v1 PASS 40/40. Real Map Editor clicks created point1; Luau editor.request created rod/spring/hinge/motor/weld/rope; update/delete and negative cases rejected; save/reopen v7; Play Test 148 samples per constraint, ticks 0-882. All settled criteria passed; evidence docs/evidence/authored-constraints/20261231_025100-authored-constraints-proof.md and -measure.json. Remote two-client agreement remains unproven.

Data: {
  "assertions": "40/40",
  "collected_utc": "2026-12-31T02:55:12.426Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "39efe7426ee607016c94c1a12f0def8d14a5cc158fd7373526d3feaf34c6f5c9",
  "generation": 1732,
  "path": "docs/evidence/authored-constraints/20261231_025100-authored-constraints-proof.md",
  "run_id": "20261231_025100"
}

## User context

### 2026-12-31T03:02:35.572Z — opencode

<!-- user-context:ctx-d94390a08a44 -->
Context: `ctx-d94390a08a44`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2ca0ca1d30014fKXERFehFaGNd`

```text
Finish the remaining constraint acceptance gaps using two clients, real inspector edits/deletion, and a user-authored Luau script. Record runtime proof on issue-eb696e143a41. Then continue to ladders under the existing plan.
```

## Assignment

### 2026-12-31T03:03:05.521Z — game-constraints

Owner: game-constraints v2

## Attempt

### 2026-12-31T03:10:07.958Z — game-constraints

Source: build (build-request-0ff046de1db6:requested)
Hypothesis: two-client constraint proof needs client physical entity state event
Result: unknown
Files: src/terminal/crate-commands.cpp
Build: build-request-0ff046de1db6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T03:25:18.364Z — game-constraints

Source: build (build-request-fee91c758a46:requested)
Hypothesis: point full rotational/translational position projection after run 20261231_032251 transient anchor error
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-fee91c758a46 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T03:29:30.864Z — game-constraints

Source: proof
Hypothesis: Constraint acceptance holds with two clients, real inspector edit/delete, and user-authored Luau editor.request
Result: pass
Files: src/physics/constraints/constraint-system.cpp, src/terminal/crate-commands.cpp, devscripts/scenarios/authored_constraints_playtest_v1.json, docs/evidence/authored-constraints/20261231_032715-final-constraint-proof.md
Build: build-request-fee91c758a46 generation=1734
Run: 20261231_032715
Evidence: docs/evidence/authored-constraints/20261231_032715-final-constraint-proof.md
Next: Continue to ladders issue-85972a461f00; two-client run 20261231_031205 and edits in final proof
Lesson: Point ball joints need full inverse-mass/inertia positional projection, not translation-only, to handle tumbling; two-client online mirror comparison requires structured physical_entity.list events and accounts for sampling offset on moving motors.

## Research finding (test)

### 2026-12-31T03:29:30.984Z — game-constraints

Finding: `finding-d6cabe5ad88a` (verified)

Acceptance gaps closed: final run 20261231_032715 gen1734 PASS 46/46 with real inspector endpoint swap/restore clicks, user-authored Luau script mimita.editor.request creating luau_temp (constraint.luau.created), real DELETE key deleting it, Point full projection max anchor 0.01853m, all 7 constraints passing thresholds. Two-client run 20261231_031205 gen1733 with server/client-01/client-02: remote_players=1 both, 8 non-motor mirrored bodies agree within 0.0081m, motor both radius 1.0 and angular velocity [0,-2,0] matching server target. Evidence docs/evidence/authored-constraints/20261231_032715-final-constraint-proof.md.

Data: {
  "assertions": "46/46",
  "collected_utc": "2026-12-31T03:29:30.880Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "4a8e04f765a1ecb8b799dc96cce5254a9f8d342fc8142071329b5ce769702193",
  "generation": 1734,
  "path": "docs/evidence/authored-constraints/20261231_032715-final-constraint-proof.md",
  "run_id": "20261231_032715",
  "two_client_generation": 1733,
  "two_client_run": "20261231_031205"
}

## Agent suggestion

### 2027-01-01T14:51:27.382Z — spawn-marker-fix

Live rpg2012 rope1 sphere mass 3658651.75 kg escapes 20m rope. Clone gen1794 reproduced 43.34m endpoint distance. Constraint solver compares inverse effective mass to geometric epsilon 1e-6, rejecting heavy bodies. Fix positive finite mass checks, verify cloned playtest.

## Attempt

### 2027-01-01T14:51:51.614Z — spawn-marker-fix

Source: build (build-request-77f27c9c5434:requested)
Hypothesis: Fix heavy-body rope solver threshold
Result: unknown
Files: src/physics/constraints/constraint-system.cpp
Build: build-request-77f27c9c5434 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T15:07:30.793Z — spawn-marker-fix

Heavy rope reproduction and fix: run 20270101_145240 gen 1795, 75 active samples max 20.2188625 m on 20 m rope, 3658651.75 kg body. Previous gen 1794 reached 43.34 m. Evidence docs/evidence/live-parts/20270101-heavy-rope-and-spawn-overlay.md. Build 77f27c9c5434 took 24.441s; finite positive inverse mass now solved.

## Agent suggestion

### 2027-01-01T15:07:48.262Z — spawn-marker-fix

Heavy rope reproduction and fix: run 20270101_145240 gen 1795, 75 active samples max 20.2188625 m on 20 m rope, 3658651.75 kg body. Gen 1794 reached 43.34 m. Evidence docs/evidence/live-parts/20270101-heavy-rope-and-spawn-overlay.md. Build request 77f27c9c5434 took 24.441s.
