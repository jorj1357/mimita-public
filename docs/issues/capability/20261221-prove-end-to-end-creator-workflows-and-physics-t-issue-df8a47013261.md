# issue-df8a47013261: Prove end-to-end creator workflows and Physics Test V2 usability

## Human report (verbatim, immutable)

> how close is all of this to being real and how do we make it so the map edidtor is proven to be able to do all fhtese things


## Agent suggestion

### 2026-12-21T19:47:18.256Z — creator-audit

Physics/editor walkthrough: Create Physics Test V2 in My Creations. Recent project name and template dropdowns; improve new project background. Console must display above menu. Edit and Play launch same world, Edit additionally enables mapeditor 1; provide easy editor toggle. Starter floor has texture. Move, scale in one direction, rotate update continuously while dragging; rotation gizmos visible. Entity visibility indicator and toggle with per-category editor options. UV sliders, property frames/tables, general reusable hit testing, live editable Luau GUI rather than hardcoded pixel layouts. Selectable skyboxes including better defaults. Attachment menu click reliably matches visible button. Object explorer readable Block 1/2/3 names with stable underlying IDs and drag reparenting. Hover glow; selection outline follows moving orientation with AABB option and oriented bounds default. Unanchored simulated part retains exact appearance, identity and selection, follows physical pose, is editable in play, and survives save/reopen; diagnose invisible floor separately. Rope connects two selectable attachment points and visibly constrains a body. Save while moving offers authored original state or exact current state choice; clarify whether exact state includes velocity. Admin Z plus click server-authoritative raycast teleport counts as movement. Distinguish reported symptoms from verified failures; session log logs/12-21-2026/Gameterminal_log_143329.txt shows 3 blocks, 2 applied, cause unknown. See issue-1fde7fee00b1 and issue-59e539d742ba.

## Agent suggestion

### 2026-12-21T19:47:31.850Z — creator-audit

Creation scenarios and acceptance: ffatest from My Creations has Edit or Play, eight actors total (one human plus seven NPCs), boy/girl avatars, in-editor map, grouped and welded creator-built rifle and sniper models, Luau-controlled weapons/damage and NPC decisions with configurable movement and aim error, custom editor or Luau animations. Infinite rounds: first to 20 kills before five minutes wins; if nobody reaches 20 at five minutes it is a draw and a new round begins. Related issue-66dded389b23. ropetest: anchored part and unanchored part each have an attachment; parent rope, choose its endpoints from scene or hierarchy, see rope and hanging moving part; edit and save as described in physics walkthrough. 2012rpgworld: create weapons and Luau VFX, monsters, drops, XP, inventory, own currency and persistent player progress; interactive 2D shop with 3D previews or 3D display and purchase pad. Check and subtract gold and add item atomically; dropped bought item leaves saved inventory and exists in world until picked up via proximity/interact/touch/click. Each creation has isolated data by default; cross-creation currency sharing requires explicit permission. Support real tested backups and restore over long periods; do not promise guaranteed decades. payloadv2: entire mode and NPC decision strategy in Luau, using native primitives for navigation and physics; NPCs navigate map and move payload. TDM in Luau: mode, weapon definitions and NPC decisions, editor-created actor parts, live behavior edits including rocket jumping. See issue-2b0780a4d20c. Parts support block, wedge, sphere, cone, ladder, corner wedge and GLB meshpart. For each scenario inventory existing working/partial/unverified capabilities and missing C++ primitives, design contracts and test authoring, actual visuals, multiplayer authority, save/reopen and rejoin. No completion claim from compile or spec alone.

## Agent suggestion

### 2026-12-21T19:49:21.854Z — creator-clarification

User decisions 2026-12-21: When selecting save current simulation state, restore position, rotation, speed and spin. Dropped purchased item on server shutdown: make save in world versus return to owner inventory configurable; choice/default and scope remain open. FFA round end: reset scores and respawn all eight actors, then start the next round. Priority 1: map editor consistent and working, every visible button works with no ghost controls; physics is first. Priority 2: creator-made weapons and combat against NPCs with configurable NPC behavior, delivering FFA test. Audit every visible control, prove its click hit area and actual action with positive and negative cases, hide or clearly disable unsupported controls rather than leaving active-looking nonfunctional controls; verify with actual UI and runtime. Run physics proof before FFA, reuse existing feature issues and record dependencies; implementation not yet proven.

## Agent suggestion

### 2026-12-21T19:49:46.112Z — creator-clarification

Further user decisions 2026-12-21: Default dropped-item restart policy keeps the item in the world; creator can configure return to owner instead. During simulation, gizmo dragging moves a moving part immediately and physics continues afterward. First FFA test: both rifle and sniper usable by all eight actors. Exact release velocity and selection controls remain implementation/design questions; preserve authority and prevent duplication.

## Agent suggestion

### 2026-12-25T05:04:48.119Z — creator-parts-spawner

User context ctx-947c979091b7 reports falling physical objects change texture and disagree with their editor gizmo, possibly related to unanchored cloud blocks. Existing creator workflow contract calls for appearance and selection to follow the simulated pose. Exact affected object and run are unverified; trace authored material/shape/anchor state into physical rendering and selection.

## User context

### 2026-12-30T23:16:55.744Z — game-authoring-gaps

<!-- user-context:ctx-8ba787e2cf16 -->
Context: `ctx-8ba787e2cf16`
Source reference: `codex-game-authoring-gaps-20261230`

```text
how do we find all the things that  we dont have  to make a game 
and then put taht into an issue so a strong agent can put them all in
```

## Agent suggestion

### 2026-12-30T23:17:53.908Z — game-authoring-gaps

Game authoring capability inventory and delivery plan

The user wants an agent to find the missing capabilities for creating a complete game in MiMITA and implement the confirmed gaps. Use the playable TDM as the first end-to-end target, a physics scene for shared foundations, and the RPG shop/persistence workflow for reuse. The detailed starting matrix and audit method are in docs/handoffs/2026-12-30-game-authoring-capability-inventory.md.

Reuse issue-495b31431059 for Lua-first architecture, issue-734b62c71cd1 for TDM, issue-e449b56a4e8b for actor authoring, issue-0ab11baa2e13 for shared object operations, issue-5810e023e925 for primitive parts and issue-f671d8d149fd for the RPG vertical. Check current ownership and evidence before claiming work.

The matrix contains source leads and historical scenarios. Current runtime status is unknown. Complete the audit from blank project through create, edit, run, observe, save, reopen and multiplayer join. For each operation trace GUI/terminal/Luau to the shared owner, persistence, runtime, replication and visible result. Record exact code locations, spec rules, current run identity, expected and observed values, first missing step, and a negative check. Search related issues and existing APIs before adding anything. Compare external approaches where a concrete gap warrants it and record why the chosen option wins.

Turn confirmed gaps into dependency-ordered tasks or link existing focused issues. Build and prove shared object and physics operations first, then actor/animation and Luau authoring, then TDM rounds, maps, UI and game content. Verify reuse in the RPG workflow. Update the inventory as new gaps appear. Follow root dev-loop build gates and preserve unrelated work. Record active/wait time, builds, runs, proof and failed attempts in the existing ledger. A source lead or build is insufficient for runtime proof. Keep unverified features open and report the next discriminating check.

## User context

### 2026-12-30T23:47:06.622Z — opencode

<!-- user-context:ctx-8f8725f5c1c4 -->
Context: `ctx-8f8725f5c1c4`
Source reference: `ses_d36bcee1bffeVskah5BvQ85nNL:msg_2c959a8e4001oNGaVpKud7Km1I`

```text
Persist the ordered plan into issue-df8a47013261 and link the existing focused issues. Start with Stage 0, verifying the current runtime baseline and agent-addressable UI. Continue through the dependent stages using the existing issues wherever possible. Require live in-game evidence for every completed behavior. Finish with a single playable, two-client TDM demonstration.
```

## Research finding (implementation)

### 2026-12-30T23:49:02.702Z — game-authoring-plan

Finding: `finding-19bf275d89e4` (observed)

Ordered implementation plan (persisted): docs/handoffs/2026-12-30-game-authoring-implementation-plan.md

Status: source/read-only investigation completed on generation 1720; no current-generation runtime proof yet. Re-verify baseline before claiming any historical proof.

Stages (dependency ordered, each requires live in-game evidence):
Stage 0: 0.1 baseline replay audit on pinned gen 1720; 0.2 agent-addressable UI registry (Map Editor + Luau GUI widgets through agent.gui_scan/gui_button with real pointer).
Stage 1: 1.1 shape authoring parity/nonuniform curved shapes/corner wedge/dynamic shape physics (5810); 1.2 authored constraints Weld/Rod/Spring/Motor/Point/Hinge wired to ConstraintSystem; 1.3 ladders; 1.4 shared object ops/Models/Explorer/editor.request parity (0ab11, d021422a7e40, 1fde7fee00b1); 1.5 runtime authored-object property API and block-bound triggers (71388, 90346).
Stage 2: 2.1 primitive-part Actor + runtime limbs + arbitrary named-part Luau pose (e449, 95ed, 168abca); 2.2 Luau authority/reload cleanup/persistence semantics (495b, 3eb6, new N4); 2.3 Luau GUI migration/button proof/action binding (abf78, 551d13).
Stage 3: 3.1 TDM Luau lifecycle cleanup/durability (734b, new N5); 3.2 live Luau mode catalog/template/remote creation mode (495b); 3.3 TDM player weapons and visual proof (734b, 63df); 3.4 single pinned low-contention two-client TDM end-to-end acceptance; 3.5 RPG reuse verification (f671, 711d, c665); 3.6 deferred distribution and follow-ups.

Existing issues reused: df8a47013261, 495b31431059, 734b62c71cd1, 0ab11baa2e13, 5810e023e925, e449b56a4e8b, 95ed539d592d, d021422a7e40, abf78ac324d9, f671d8d149fd, 168abca67284, 187589fea113, 584a0c67d3b3, fda17e0de6a2, d5ecfe5fe7ec, 90346cebf5f2, 71388a825c56, 3eb6fc359e3d, d130ab3e3277, 551d13c0da34, 1fde7fee00b1, da1892ae15d6, 515f95e451e1, 711d17bff3bd, c665496f3fec, 63df20a5137b.
New focused issues only for uncovered gaps: N1 agent-addressable UI registry; N2 authored ladders; N3 authored physical constraints; N4 Luau capability authority/reload cleanup; N5 TDM lifecycle cleanup.

Every task must state acceptance, expected/forbidden events, negative cases, and an in-game demonstration on a pinned generation. No task is complete from source inspection or compilation.

Data: {
  "baseline_generation": 1720,
  "latest_tdm_generation": 1718,
  "plan_path": "docs/handoffs/2026-12-30-game-authoring-implementation-plan.md",
  "stages": [
    "0 baseline+agent UI",
    "1 shared object/physics foundations",
    "2 actor/Luau/GUI",
    "3 TDM end-to-end",
    "3.5 RPG reuse"
  ]
}

## Research finding (related_issue)

### 2026-12-30T23:50:16.084Z — game-authoring-plan

Finding: `finding-75b0bebb6009` (observed)

Linked focused issues for the ordered game-authoring plan (see implementation finding and docs/handoffs/2026-12-30-game-authoring-implementation-plan.md): existing TDM/Luau/editor/actor/part/GUI/RPG issues plus new focused issues for uncovered gaps: issue-a73b9cba3000 (agent-addressable UI), issue-85972a461f00 (ladders), issue-eb696e143a41 (authored constraints), issue-e81cbdbe36ed (Luau authority/reload cleanup), issue-001bcfd0a0e5 (TDM Luau lifecycle cleanup).

Data: {
  "existing": [
    "issue-495b31431059",
    "issue-734b62c71cd1",
    "issue-0ab11baa2e13",
    "issue-5810e023e925",
    "issue-e449b56a4e8b",
    "issue-95ed539d592d",
    "issue-d021422a7e40",
    "issue-abf78ac324d9",
    "issue-f671d8d149fd",
    "issue-168abca67284",
    "issue-187589fea113",
    "issue-584a0c67d3b3",
    "issue-fda17e0de6a2",
    "issue-d5ecfe5fe7ec",
    "issue-90346cebf5f2",
    "issue-71388a825c56",
    "issue-3eb6fc359e3d",
    "issue-d130ab3e3277",
    "issue-551d13c0da34",
    "issue-1fde7fee00b1",
    "issue-da1892ae15d6",
    "issue-515f95e451e1",
    "issue-711d17bff3bd",
    "issue-c665496f3fec",
    "issue-63df20a5137b",
    "issue-61d8a9f0c427",
    "issue-f7861e3563d0",
    "issue-aba1be512746"
  ],
  "new": [
    "issue-a73b9cba3000",
    "issue-85972a461f00",
    "issue-eb696e143a41",
    "issue-e81cbdbe36ed",
    "issue-001bcfd0a0e5"
  ]
}

## Research finding (test)

### 2026-12-31T00:02:58.851Z — game-authoring-plan

Finding: `finding-9f4534c155ad` (observed)

Stage 0.1 baseline replay on generation 1720 (run 20261230_235218): FAIL 11/15 stale scenario project id reuse. Editor request discover/create sphere/create rope/bad length/undo/redo passed; template/buffer/project-save failed because project creative_agent_bridge_proof_g1416 already existed so editor stayed inactive; endpoint reason text changed. Journal logs/2026-12-30/20261230_235218/client-01/events.jsonl.

Data: {
  "collected_utc": "2026-12-31T00:02:58.616Z",
  "commit": "6cf2756ca031fc8001464703d0a2de12dcecc983",
  "dirty": false,
  "file_sha256": "6c733fceec5d055a47a49f2f747bce7fc61eeb1110b3bae80ebf4028da5055fa",
  "generation": 1720,
  "path": "devscripts/scenarios/creative_agent_bridge_v1.json",
  "run_id": "20261230_235218"
}

## Research finding (test)

### 2026-12-31T01:01:06.428Z — game-authoring-plan

Finding: `finding-8e24dc9669b8` (pass)

Stage 0.2 passed on gen 1724 run 20261231_010028 (agent_ui_addressability_v1 10/10): real pointer clicks on Luau button/checkbox/slider/text focus and Map Editor Add Object->Block + shape cycle; missing widget id fails closed. Stage 1.1/1.4 partial shape/group request scenario passed gen 1722 run 20261231_003920 11/11. Full plan remains open: ladders, constraints, primitive actor, dynamic shapes, TDM lifecycle cleanup, mode catalog, GUI migration, two-client final acceptance.

Data: {
  "collected_utc": "2026-12-31T01:01:06.337Z",
  "commit": "7ecf340763961c2d243b4c212a4245b58a666372",
  "dirty": true,
  "file_sha256": "92b6d5c98345f4ec34f26724ce9ce4e433eea88b65af2fe26af5a351ce0f0ce0",
  "generation": 1724,
  "path": "devscripts/scenarios/agent_ui_addressability_v1.json",
  "run_id": "20261231_010028"
}

## Research finding (test)

### 2026-12-31T01:08:23.475Z — game-authoring-plan

Finding: `finding-def3773ab17c` (pass)

Two-client TDM demo gen 1724 run 20261231_010152 (tdm-validation isolated, map atdm): Luau phases intermission->countdown->go->active; round1 results 29-30 winner_team=1; next intermission/countdown/go/active round2; roster [5,5] humans [1,1] 8 NPCs; map vote opened candidates; both clients active map atdm with pose/weapon definition receipts; 0 crash/script failure. Not full Stage 3 acceptance (no live edit/map switch/human visual).

Data: {
  "collected_utc": "2026-12-31T01:08:23.344Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": false,
  "file_sha256": "20a87f19412da8de058454d97c11140cda106390a24df08b55a6366181f42163",
  "generation": 1724,
  "path": "devscripts/scenarios/client_ai_tdm_dust2_actions_v1.json",
  "run_id": "20261231_010152"
}

## Research finding (test)

### 2026-12-31T01:08:31.034Z — game-authoring-plan

Finding: `finding-05a100fca0a7` (pass)

Two-client TDM demo gen 1724 run 20261231_010152 (tdm-validation isolated, map atdm): Luau phases intermission->countdown->go->active; round1 results 29-30 winner_team=1; next intermission/countdown/go/active round2; roster [5,5] humans [1,1] 8 NPCs; map vote opened candidates; both clients active map atdm with pose/weapon definition receipts; 0 crash/script failure. Not full Stage 3 acceptance (no live edit/map switch/human visual).

Data: {
  "collected_utc": "2026-12-31T01:08:30.920Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": false,
  "file_sha256": "20a87f19412da8de058454d97c11140cda106390a24df08b55a6366181f42163",
  "generation": 1724,
  "path": "devscripts/scenarios/client_ai_tdm_dust2_actions_v1.json",
  "run_id": "20261231_010152"
}

## Research finding (test)

### 2026-12-31T01:30:18.021Z — game-authoring-plan

Finding: `finding-d2ebce2fb62e` (observed)

Continuation on gen 1725: real text typing automation proven (run 20261231_012402, ui_proof.text a->ab). Shape save/reopen proven (runs 20261231_012448/012844 17/17) but Play Test rope/gravity physics counterevidence found: dynamic entity identity/mass resets at playtest start and rope distance exceeds 20m limit; physics proof NOT completed. Remaining Stage 1 items (physical constraints, ladders, dynamic curved shapes, runtime authored-object properties/triggers, Explorer model rows/arrow runtime proof) stay open.

Data: {
  "collected_utc": "2026-12-31T01:30:17.923Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "f553a517ed82fec4fab32234f6db98b02cbf6b676ed4e65da8d435e6fcf67d4a",
  "generation": 1725,
  "path": "devscripts/scenarios/game_authoring_stage1_save_reopen_physics_v1.json",
  "run_id": "20261231_012844"
}

## Research finding (test)

### 2026-12-31T01:36:52.109Z — game-authoring-plan

Finding: `finding-99d1d29a690d` (pass)

Generation 1726 run 20261231_013555: editor-to-playtest physics discrepancy fixed and proven. editor.runtime.reset reason listen-server-start; respawned rope ball mass418879 at authored [40,0,15]; tick samples 0/6/12/18 settle z9.986 dist20.014 within 20.25 tolerance all 93 samples; screenshot path logs/2026-12-31/20261231_013555/client-01/screenshots/1958-stage1_shape_rope_playtest.png. Stage 1 still open for constraints/ladders/dynamic curved shapes/runtime authored-object ops.

Data: {
  "collected_utc": "2026-12-31T01:36:52.013Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": true,
  "file_sha256": "d758937e157dbb71559e8703d91286b183cb5ba1ffd837a580a8ea970bfdb215",
  "generation": 1726,
  "path": "devscripts/scenarios/game_authoring_stage1_physics_fix_v1.json",
  "run_id": "20261231_013555"
}

## User context

### 2026-12-31T01:40:12.336Z — opencode

<!-- user-context:ctx-5915ac4469a8 -->
Context: `ctx-5915ac4469a8`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2c9c1331e0019wGPWSMedZjFHA`

```text
You are continuing MiMITA game-authoring work from zero conversation context.

Repository
C:\mimita-v9

MISSION

Make MiMITA a reusable Luau game-authoring platform. TDM is our first complete demonstration.

Eventually, I want to be able to describe a game and have an AI independently:
- Open the game and editor.
- Click real buttons, type, move the cursor and camera.
- Create and edit parts, models, actors and scripts.
- Build gameplay using reusable Luau libraries.
- Launch a server and multiple clients.
- Play through the actual experience.
- Observe screenshots, state and events.
- Detect incorrect behavior, investigate, fix and retest.
- Present convincing runtime proof without requiring me to supervise routine work.

C++ should provide reusable engine capabilities. Game-specific behavior, weapons, NPC policies, round flow and GUI should be authored through Luau wherever practical.

FIRST READ

Read and follow AGENTS.md and docs/ROUTER.md.

Read the relevant routed specs and workflows, especially:
- docs/handoffs/2026-12-30-game-authoring-implementation-plan.md
- Agent coordination and build authority specs
- Runtime proof and measurement specs
- Physics, constraints, editor and Luau specs selected by the router

Inspect issue-df8a47013261 and its linked focused issues.

Follow the repository's coordination, user-context, build approval, dev-loop, proof and changelog requirements.

Do not create a new checkout, branch, worktree, compiler invocation or second dev-loop.

CURRENT STATE

The ordered plan is persisted.

Reported proven work:

1. Agent UI
   - issue-a73b9cba3000
   - Run 20261231_012402
   - Generation 1725
   - PASS 11/11
   - Real pointer clicks, Luau buttons, checkboxes, sliders,
     Map Editor controls and actual text input worked.

2. Parts and editor persistence
   - issue-5810e023e925
   - Shape creation, grouping and primary-part assignment worked.
   - Shape save/reopen worked.
   - Sphere supports independent X/Y/Z radii.
   - Dynamic curved-shape collision remains unproven.

3. Editor-to-Play-Test physics
   - Run 20261231_013555
   - Generation 1726
   - PASS 18/18
   - Fixed stale physical entity and constraint IDs after runtime reset.
   - Authored mass preserved.
   - A 20 m rope settled around 20.014–20.015 m.
   - All 93 runtime samples were within the specified 20.25 m limit.

4. Existing TDM
   - Run 20261231_010152
   - Generation 1724
   - Two clients, eight NPCs, two rounds, scoring and map voting.
   - This was a partial demonstration.
   - Live editing, actual map switching, player weapon acceptance
     and full visual acceptance remain open.

These are historical reports. Check the current repository,
issue records, build generation and relevant journals before relying
on them. Do not claim old proof automatically applies to new code.

NEXT WORK

Start with authored constraints:
issue-eb696e143a41

Inspect the existing implementation and spec first.

Goal
A creator can connect parts using the editor or Luau, save the
project, reopen it, enter Play Test, and observe the intended
physical constraint behavior.

Investigate existing reusable ConstraintSystem capabilities.
Avoid duplicating physics systems.

Cover the authored constraint types specified by the issue,
including Weld, Rod, Spring, Motor, Point and Hinge where applicable.

Work in small complete slices.

For each slice:

1. Read the issue and existing spec.
2. Identify the behavior rule and its proof contract.
3. Trace the current implementation and find the first missing
   or incorrect step.
4. Implement the smallest appropriate change.
5. Build through the approved root dev-loop workflow.
6. Launch an isolated runtime through the dev-loop.
7. Use real editor input where the behavior involves UI.
8. Create the parts and constraint.
9. Save and reopen the project.
10. Enter actual Play Test.
11. Measure the running physical behavior over multiple ticks.
12. Capture relevant screenshots and events.
13. Verify failure cases such as invalid endpoints.
14. Fix discrepancies and repeat until acceptance passes.
15. Record durable evidence in the existing issue and changelog.

Do not count editor-preview state as Play Test physics evidence.
Do not count a successful build as gameplay proof.

REMAINING ROADMAP

Follow the persisted plan after constraints:

- Ladders
  issue-85972a461f00

- Runtime authored-object properties and bound triggers
  issue-71388a825c56
  issue-90346cebf5f2

- Explorer hierarchy and shared object operations
  issue-0ab11baa2e13
  issue-d021422a7e40

- Primitive-part actors and Luau animation
  Find the linked actor issues in the persisted plan.

- Luau authority, reload cleanup and persistence
  issue-e81cbdbe36ed

- Luau GUI and live mode catalog
  Use the existing linked issues.

- TDM lifecycle cleanup
  issue-001bcfd0a0e5

- Final integrated TDM acceptance
  Two clients, NPCs, movement, weapons, round flow, map rotation,
  GUI, live edits, save/reopen and reconnect.

Respect actual dependencies. Reuse existing issues and evidence.

AUTONOMOUS OBSERVATION

Use the available agent input and UI inspection capabilities.

Prefer real user interactions for proving interaction behavior.
Use named controls when appropriate for efficient setup.

Observe:
- Screenshots for visible behavior.
- State samples for exact transforms and physics.
- Events for action outcomes.
- Server and client journals for replication.
- Frame/tick timing for continuity and snapping.

Use scripts to filter large journals around failures.

When behavior looks wrong, collect the relevant before/after
samples and trace the owning system.

For animation, check actual rendered limb continuity alongside
structured pose data.

For multiplayer, verify both clients and the authoritative server.

PROOF STANDARD

Every completed behavior needs:
- Exact run ID.
- Build generation and identity.
- Relevant journal paths.
- Expected versus observed behavior.
- Numeric measurements where meaningful.
- Screenshots or video for visible behavior.
- Failure-case evidence.
- Remaining limitations.

Keep source inspection, compilation, runtime proof and human
visual acceptance separate.

WORK AUTONOMOUSLY

Continue through routine implementation and testing without asking
me to supervise each step.

Use the repository's build approval and coordination protocol.
Preserve unrelated edits and user-owned processes.

If a test fails, investigate and fix the actual cause where within
scope. Do not weaken assertions simply to get a pass.

If a materially new product decision is required, explain the
specific decision and continue independent work where possible.

Maintain the existing handoff and issue records so another fresh
agent can continue without this chat.

Track time through the repository's established issue workflow.

At the end, summarize in plain language:
1. What now works.
2. What the AI actually did in the game.
3. What failed and was fixed.
4. What evidence proves the result.
5. What remains open.
6. The next specific task.

The goal is for the human to decide what should exist and whether
it feels good to play. The agent should handle routine building,
interaction, observation, debugging and verification.
```
