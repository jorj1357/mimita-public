# NPC Luau migration execution plan

Status: execution checklist. Implementation and live acceptance remain open.

## Status 2026-12-20 (agent `npc-luau-migration`)

Movement-input slice `R-NPC-MOVE-01` is proven on generation 1410:
`npc.set_move_input`/`npc.clear_move_input` attach raw server-Luau movement
input to living NPC 200000 without behavior presets; live external edit changes
the actual net displacement direction while the same actor stays alive; invalid
syntax is rejected and the old revision keeps moving; repaired revision
reloads; wrong-direction mutation fails the displacement assertion and restore
passes. Evidence: `docs/measurements/20261220-npc-luau-move-gate1-summary.md`,
runs `20261220_065441` (positive) and `20261220_065639` (mutation). Known gaps:
one `luau.tick.budget_exceeded` at tick 960 (8 ms vs 4 ms during reload),
native pre-boundary policy evaluation still runs until phase-4 removal,
adoption visibility, clean in-experiment tick measurement.

## Status 2026-12-19 (agent `npc-luau-migration`)

Gate 1 for the first **navigation slice** (`R-NPC-GOAL-01`) is proven on
generation 1407: live external script edit changes actor 200000's accepted
destination and outcome while it stays alive; invalid edit is rejected and the
old revision keeps running; repaired revision reloads and reaches the target;
the deliberate wrong-policy mutation fails the reached assertion and restoring
passes. Evidence: `docs/measurements/20261219-npc-luau-gate1-summary.md`,
`docs/measurements/20261219_212802-npc-luau-gate1-positive.json`,
`docs/measurements/20261219_212845-npc-luau-gate1-mutation.json`. Gate 2
(human feel review) and phases 4-5 (migrating remaining policy domains and the
Luau game package) remain open; do not treat the checkboxes below as a full
migration claim.

## Start here

Parent tracker: `issue-b3d7a9a0efb8`. Use
[NPC behavior](../specs/npc-behavior/npc-behavior.md) for the behavior contract and
[Luau scripting](../specs/mods/luau-scripting.md) for capability and reload rules.
The [earlier handoff](2026-12-14-luau-npc-cold-agent-handoff.md) and
[source audit](2026-12-15-npc-luau-audit-findings.md) supply historical evidence.
Recheck them against the current checkout before implementing. The audit's
4,306 lexical candidates are a review queue, not 4,306 confirmed decisions.

Goal: server Luau chooses NPC behavior. C++ provides bounded observations,
validates requests and executes shared simulation. Saving a valid script changes
the next eligible decision of the same living NPC without an EXE rebuild or
respawn. Invalid edits keep the last valid revision active.

## How to use the tracker

The spec defines behavior and evidence. The issue records ownership, defects,
decisions and progress. This checklist orders implementation. Update the
parent issue with each phase's evidence and remaining blockers. Reuse linked
issues for independent map, physics and mode problems. Do not close a phase
because a build passed.

Before each phase, sync coordination, inspect current source and live runs,
record the owner and claim the relevant task. Follow the root dev-loop build
authority. Preserve other agents' edits. Record build/run IDs, generation,
script hash, journal paths and first failed assertion. Keep the next unchecked
phase explicit in the issue.

## Ordered work

### 1. Recheck ownership and baseline

- [ ] Review the audit against current source. Map each decision to its native
  function, existing Luau API, missing capability and proof event. Mark each
  row implemented, partial, missing or unverified.
- [ ] Trace goal precedence in `src/npc/npc.cpp`, navigation in
  `src/npc/npc-navigator.cpp`, server simulation in
  `src/network/server-npcs.cpp`, and bindings in
  `src/luau/luau-script-host.cpp`. Verify the registry in
  `config/luau/capabilities.json`.
- [ ] Pin one real NPC run with a wall and reachable destination. Record goal,
  route, requested movement, actual progress and blocking. If no run is live,
  launch an isolated run through the root dev-loop when needed.

### 2. Complete the generic interface

- [ ] Reuse existing actor/world observations and goal requests. Add only
  missing bounded route, movement-state, action-request and per-actor memory
  capabilities required by the first navigation slice. Specify authority,
  units, limits, rejection reasons and ownership in the existing specs first.
- [ ] Give each actor one policy owner and one action arbitration point.
  Define how mode objectives reach the script. Ensure native goal overrides
  cannot silently replace an accepted script choice.
- [ ] Link script revision, actor ID, decision ID, requested action, native
  acceptance and actual movement outcome. Sample bounded summaries and log
  changes/failures without per-tick log floods.
- [ ] Prove invalid requests are rejected and stale routes are reported.

### 3. Prove one live navigation edit

- [ ] Add a server Luau policy for one NPC. It chooses a destination and
  recovery based on observed progress and route availability.
- [ ] In a pinned live map, verify the NPC reaches a reachable destination
  around a wall. Record waypoint progress and oscillation, not just distance
  traveled. Report unreachable goals explicitly.
- [ ] Save a changed policy while the same NPC remains alive. Join the reload
  event's old/new hashes to its next decision, accepted request and movement.
- [ ] Try an invalid script and verify the previous revision continues.
  Deliberately disable recovery in a controlled test and verify the progress
  assertion fails. Restore it and rerun.

### 4. Expand policy ownership

- [ ] Migrate perception, goal selection, navigation, recovery, action
  sequencing and team coordination in independently proven slices. Keep
  physics and collision in the shared native owners.
- [ ] Remove each competing native decision only after its script path passes.
  Define an explicit safe inactive state when the policy is unavailable.
- [ ] Verify actor identity and state survive reload. Compare matched runs
  with the same map, seed, starting state and physical configuration.

### 5. Prove a complete Luau game

- [ ] Audit base TDM separately from the existing variant
  `issue-2b0780a4d20c`. Track base TDM migration in a linked issue if no
  canonical record exists.
- [ ] Move team assignment, roster rules, match phases, scoring, respawn policy
  and game presentation requests to a registered server Luau game package.
  Keep authoritative validation and transport native.
- [ ] Launch it from the game selector. Verify human and NPC participation,
  team scoring, round transitions, respawns and navigation in a pinned run.
- [ ] Compare against the native reference, record first divergence and remove
  competing native TDM policy only after parity is proven.

### 6. Review quality and close

- [ ] Capture bounded progress, blocked time, recovery success, script cost
  and server tick timing across the tested roster. Set thresholds from the
  baseline and record them in the owning spec before claiming a pass.
- [ ] Exercise different starts, doorways, corners and unreachable goals.
  A policy must adapt to changed geometry and goals.
- [ ] Gate 1 requires linked runtime evidence and a failing deliberate
  mutation. Gate 2 requires the user's visible play review for responsiveness,
  variety and smoothness. Record rejected observations in the issue.
- [ ] Update the spec and issue with exact proof artifacts, unresolved gaps
  and the next owner. Mark completion only for the scope actually proven.

## Recording guidance

A human scenario is optional for the first navigation proof. A short labelled
recording can later provide a reference for movement feel. Check what the
recorder captures, retain inputs and actual state with tick and map identity,
and test a changed starting position. A recorded path alone cannot prove
general navigation or live script ownership.
