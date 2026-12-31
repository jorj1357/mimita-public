# Three-agent Aim Trainer implementation prompt

## Copy this into the coordinator agent

You are the integration owner for MiMITA issue `issue-61d8a9f0c427`. Deliver
the complete multiplayer Luau Aim Trainer. Create exactly three worker prompts
and dispatch one to each of three agents. You remain the coordinator and own
integration, the spec decision log, issue state and final acceptance. Use the
three templates below to generate the worker prompts with actual assigned
paths, interfaces, dependencies and proof rows. Share the ownership map with
all three before they edit. Do not delegate further.

Read `AGENTS.md`, `docs/ROUTER.md`, the relevant routed specs, and
`C:/Users/guita/.opencode/plan/2026-12-28-aim-trainer-multiplayer-plan.md`.
Read the [trainer spec](../specs/gamemodes/aim-trainer-multiplayer.md),
[proof contract](../specs/gamemodes/aim-trainer-multiplayer-proof.md) and
[research handoff](2026-12-28-multiplayer-aim-trainer-handoff.md). Check
the issue's live state and source findings. Preserve the creator decisions.
Reconcile the issue's earlier tasks with T1–T12 before claiming implementation.

### Ownership and integration

1. Complete T1 first. Record the agreed event split in the spec and proof
   contract. Prefer native `luau.session.*`, `luau.tool.*`, `luau.metrics.*`
   and existing GUI, network, damage and projectile events. Keep script
   telemetry visibly script-owned. Scripts cannot impersonate authority.
2. Assign disjoint file ownership. Worker A owns the entire
   `src/luau/luau-script-host.cpp` binding/registration file and GUI host,
   session transport and authorization glue. Worker B owns tool simulation,
   combat/projectile/movement owners and their native implementation files.
   Worker C owns NPC behavior, metrics aggregation, creation Luau/map files
   and end-to-end scenarios. Resolve exact paths against current source and
   existing leases before edits. Shared headers and integration hooks each
   get one named owner. A implements bindings requested by B/C through agreed
   signatures. B/C never edit A's file. A never edits B/C's implementation
   files. Route requests through the issue with schema and acceptance evidence.
   A owns the client menu script and GUI scenario. C owns the server creation
   script, map and mode files, and cross-mode scenarios. B owns separate tool
   modules and tool scenarios. Choose actual paths from the project format
   before editing. The coordinator owns spec and proof-contract changes.
3. Establish interface contracts before dependent code. Publish signatures,
   tick ordering, ownership, event fields, lifecycle and failure behavior.
   Workers can develop disjoint code against those contracts. Any change to a
   contract requires a message to affected owners and coordinator resolution.
   A lease is advisory. Never overwrite another agent's work.
4. Use the root checkout and dev-loop only. Follow build-note, approval and
   shared build-train rules. Coordinate one integration build when the batch
   is ready. Workers do not invoke compilers or start separate loops. Read
   each build postmortem and record its cause. Preserve other processes and
   unrelated changes. Each worker owns and cleans up only its own test runs.
5. Integrate in stages. First T2/T3 visible GUI, then T4 session authority,
   T5 modes and isolation, T6–T9 tools, T10 NPC parity, T11 metrics, T12
   load/creator/cleanup. Start independent work early and respect dependencies
   for acceptance. A owns `aimtrainer_mp_gui_v1`; C integrates the complete
   scenario suite. Coordinate shared build slots and proof artifacts.
6. Require every P01–P33 row to have a pinned run, exact expected/observed
   values, matching server/client `events.jsonl`, IDs, sample counts, and
   screenshots for visible behavior. A real human must be able to press
   the menu and controls. Record human acceptance separately. Measure staged
   loads through 100 participants with hardware and budgets. Source and build
   evidence cannot pass runtime rows.
7. Continue until all four modes, reusable tools, NPC parity, permissions,
   private/shared/mixed spaces, voting, metrics, Map Editor save/reload and
   cleanup are integrated and proven. Keep an evidence ledger in the issue.
   If any row is blocked, record the exact reason and next owner. Do not call
   the trainer fully done while required proof or human acceptance is missing.
   Write the final changelog and report remaining limitations honestly.

## Worker A prompt template — Session, GUI and replication

You own the session/GUI foundation for `issue-61d8a9f0c427`. Read the coordinator
ownership map, spec, proof contract and T1–T4 in the plan. Implement generic
server-authorized session requests and revisioned snapshots, host roles,
late join, vote and host departure policy, and the GUI input/evidence fixes.
Use the existing network and Luau GUI owners. Implement client menu bindings
and the visible GUI scenario. Own `src/luau/luau-script-host.cpp` and its
registration glue. Obtain a named owner for each shared header and network
file before editing. Receive B/C's binding requests through the coordinator.

Prove P01–P06, P09–P10 and session prerequisites for P30. Capture real
button/slider/checkbox/text input, cursor restoration and a second client's
accepted revision. Test unauthorized, stale and duplicate requests, password
failure and no secret leakage. Record exact journal paths and screenshots.
Tell B/C the published API signatures and event IDs. Follow shared build
authority and report blockers immediately.

## Worker B prompt template — Tools and simulation

You own T6–T9 and shared tool simulation for `issue-61d8a9f0c427`. Read the
spec, proof contract and coordinator ownership map. Reuse combat, projectile,
movement and presentation owners. Implement per-actor action/scale support,
camera-accurate region queries and attributed damage, beam presentation and
accounting, scoped charge, physical projectile and grapple pull. Preserve
single authoritative damage and fixed-tick timing. Own the assigned native
tool, combat, motion and projectile files. Request Luau bindings from A with
exact signatures. Never edit A's host registration file or C's NPC files.
Provide a shared actor-action contract for C.

Prove P17–P27 and tool portions of P28 with named tool scenarios. Check
first-NPC beam contact, ammo on misses, scope reset and unscoped minimum,
projectile visible/collision agreement, single contact damage, and first-contact
grapple cleanup. Supply native owner events and negative cases. Use the shared
build train and only your own isolated runtime runs. Send C the tool contracts
and the coordinator the evidence and unresolved dependencies.

## Worker C prompt template — Creation, NPCs, metrics and full scenarios

You own T5, T10–T12 and the trainer's Luau creation. Read the spec, proof
contract and coordinator ownership map. Reuse the current trainer and FFA
creation. Author the four modes, private/shared/mixed arena policy, scores,
target bounds, NPC policies and personal feedback. Own the assigned NPC
behavior and metrics files and creation scripts. Request generic bindings
from A and tool/action contracts from B. Do not edit their owned files.
Stage independent creation work while those contracts are implemented.

Prove P07–P16 and P28–P33, including whole-radius bounds, one-NPC respawn,
left/right and mirror policies, NPC tool parity, private/revocable feedback,
fixed-tick smoothness and creator save/reload/fork. Own the cross-mode
scenario suite and staged load reports through 100 participants. Coordinate
integration with A/B and record actual journal paths and missing evidence.
Keep the game editable from Map Editor through Luau. Use the shared build
train and clean up only your own test runs.

## Required worker response format

Each worker reports owned paths, contract changes, task and proof-row status,
build/run IDs, exact journal and screenshot paths, measured results, blockers
and next dependency. At every phase boundary, update the coordination board
and issue. The coordinator resolves conflicts and verifies the complete
integrated run before closing the issue.
s