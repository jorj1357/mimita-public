# NPC Luau navigation slice — Gate 1 evidence summary (2026-12-19)

Issue `issue-b3d7a9a0efb8`; checklist
`docs/handoffs/2026-12-19-npc-luau-execution-plan.md`; rule
`R-NPC-GOAL-01` in `docs/specs/npc-behavior/npc-behavior.md`.

Scope proven: **one server Luau navigation policy for one living NPC**
(`actor 200000`, TDM `atdm`, project `npc-luau-nav-proof`, script
`npc-nav-policy`). Gate 1 is passed for this slice only. Phases 4-5 (migrating
perception/targeting/combat/team policy and the full Luau TDM game package)
remain open; Gate 2 (human feel review) is pending.

## Pinned candidate

| Item | Value |
|---|---|
| EXE artifact | `2026-12-19T19:36:28.782358Z` (`devscripts/dev-profiles/npc-luau-proof.json`) |
| Game DLL generation | `1407`, code hash `eb5e20d81ad71be649030f0af75f8a984b316d8b9ae4683eaf1e4432346dfe3e` (`build/game/generation-1407/game-g1407.dll`) |
| Profile / launch mode | `npc-luau-proof` / 31 (`team_deathmatch`, map `atdm`, `npc_count 1`, `weapon_set 15`) |
| Project | `%LOCALAPPDATA%/Mimita/WorldProjects/npc-luau-nav-proof` server script `npc-nav-policy` |
| Driver | `python devscripts/scenarios/npc_luau_gate1_driver.py --phase {positive,mutation} --build-id 2026-12-19T19:36:28.782358Z --game-generation 1407` |
| Positive run | `20261219_212802` — `docs/measurements/20261219_212802-npc-luau-gate1-positive.json` (`verdict PASS`) |
| Mutation run | `20261219_212845` — `docs/measurements/20261219_212845-npc-luau-gate1-mutation.json` (`verdict PASS`: deliberate assertion fails, restore passes) |
| Measurements | `docs/measurements/20261219_212802-server-tick.json`, `docs/measurements/20261219_212802-goal-events.json` |

Journals: `logs/2026-12-19/20261219_212802/server-01/events.jsonl`,
`logs/2026-12-19/20261219_212845/server-01/events.jsonl` (and `client-01`,
`dev-loop` journals in the same run directories).

## Positive run assertion results (all PASS)

| Assertion | Evidence |
|---|---|
| `NPCLUAU-LOAD-01` | `luau.script.loaded` `npc-nav-policy` hash `5ee4287a…` at tick 0 |
| `NPCLUAU-DECISION-01` | `luau.world.npc_goal` actor 200000 decision 6 goal A `(-5.55,-97.77,282.8)` at tick 605, `accepted=true` |
| `NPCLUAU-ACTION-01` | `npc.goal-changed` `goal_source=script`, `goal_decision=6`, `goal_script_hash=5ee4287a…` at tick 773 |
| `NPCLUAU-OUTCOME-01` | `npc.goal.outcome` reached decision 6 at tick 812, pos `(-5.28,-99.63,284.35)`, distance 2.44 units, tolerance 2.0 |
| `NPCLUAU-EDIT-01` | live external save at 21:28:28.377Z → `luau.script.reloaded` `from_hash 5ee4287a… → to_hash 5be47dec…` at tick 821, host `reload_latency_ms=9.0`, measured save-to-activation **63.7 ms** |
| `NPCLUAU-EDIT-DECISION-02` | `luau.world.npc_goal` actor 200000 decision 7 goal B `(8.45,-111.77,282.8)` hash `5be47dec…` |
| `NPCLUAU-EDIT-ACTION-02` | `npc.goal-changed` `goal_decision=7`, `goal_script_hash=5be47dec…` |
| `NPCLUAU-EDIT-OUTCOME-02` | `npc.goal.outcome` reached decision 7 at tick 932, pos `(6.69,-112.31,282.33)` |
| `NPCLUAU-ROLLBACK-01` | invalid syntax save at 21:28:30.578Z → `code_editor.live_reload.rejected` reason `external_compile_error` at tick 946, `active_hash=5be47dec…`, error `scripts/npc-nav-policy.luau:7:19: Expected identifier when parsing expression, got '='`; zero `luau.world.npc_goal` rows use the bad hash |
| `NPCLUAU-ROLLBACK-02` | `luau.api.call` under `source_hash=5be47dec…` after rejection at tick 1001 (old revision kept running) |
| `NPCLUAU-REPAIR-01` | repaired save at 21:28:31.657Z → `luau.script.reloaded` `5be47dec… → 39604ae2…` at tick 1011, `reload_latency_ms=10.0` |
| `NPCLUAU-REPAIR-02` | decision 8 goal A accepted under `39604ae2…`, `npc.goal.changed goal_decision=8`, reached at tick 1371, pos `(-5.09,-95.93,282.55)` |

Bounded experiment trace in the positive journal: `luau.world.npc_goal` 3,
`npc.goal.outcome` 3, `luau.script.reloaded` 2, `code_editor.live_reload.rejected`
1, `luau.world.npc_goal.rejected` 5 (the policy's retry while actor 200000 was
listed by `world.find_actors` but not yet adopted into `NpcSystem`;
`unknown_actor` at ticks 600-604, then accepted at 605). No per-tick goal event
flood: `npc.goal-changed` total 15 rows for the run.

## Mutation run (deliberate wrong policy)

Policy revision `9fcee201…` targets `(-5.55,-111.77,340.0)` (57 units above the
spawn lane; unreachable) with recovery disabled. The authored goal is accepted
(decision 6) and **does not reach**; `NPCLUAU-MUTATION-REACH-01` fails as
intended after 10 s. Restoring the valid policy `39604ae2…` reloads (tick
~2295) and decision 9 reaches goal A at tick 2305, pos `(-4.17,-98.84,282.59)`;
restore assertions pass.

## Measurements

- Host `luau.script.reloaded.reload_latency_ms`: n=2, 9 and 10 ms; measured
  save-to-activation (wall-clock from atomic file write to reload event): 63.7 ms.
- `performance.server-tick-window` (n=25 windows, whole run including startup):
  `total_avg_ms` p50 4.03 ms, p95 11.32 ms, max 133.75 ms; `total_p95_ms` p50
  8.20 ms, p95 33.43 ms; `total_max_ms` max 5379.8 ms. The max is a startup
  map/navmesh tick (stalls at ticks 40, 41); one later stall at tick 818
  coincides with the first external reload compile. Do not read the max as
  steady-state script cost.
- Two `luau.tick.budget_exceeded` events: tick 931 (ms=9.0, budget_ms=4.0) and
  tick 1393 (ms=5.0, budget_ms=4.0); the server did not stall on those ticks.
  The 4 ms script-tick budget is measured against a script phase that includes
  reload compile in the same tick; track as a follow-up, not a silent pass.

## Known gaps / follow-ups

- `world.find_actors` includes actors from the snapshot map before
  `NpcSystem` adopts them, so `npc.request_goal` reports `unknown_actor` for a
  short window (5 retries here). Either expose adoption state or document the
  retry contract in the owning spec.
- Server tick p95/max and the 4 ms Lua budget misses need a clean in-experiment
  measurement window separate from startup prewarm before claiming a
  performance pass.
- Phase 2's full interface (mode objective visible to script, route candidate
  observations, stale-route rejection with navigation revision) is not
  implemented; only script-goal decision identity, rejection, preemption
  reporting, arrival hold and outcome events are proven.
- Phase 4 (perception/targeting/weapon/team policy migration and removal of
  competing native branches) and phase 5 (Luau-authored game package) remain
  open. Gate 2 human review of the pinned run above is pending.

## Earlier failed attempts (kept for the attempt ledger)

- `20261219_202930`, `20261219_203218`, `20261219_203428`, `20261219_203810`,
  `20261219_203829`, `20261219_204353`, `20261219_204401`, `20261219_204704`:
  startup crash in `NpcSystem::updateOneNpc` (`npc.cycleWeapon.clear()` /
  string move on a null pointer). Root cause: object-cache ABI mix after an
  intermediate `npc.h` edit was reverted while three dependent TUs
  (`player-ai.cpp`, `death-system.cpp`, `melee-client.cpp`) were compiling
  (objects newer than header). Quarantined the three stale objects to
  `build/game/objects/efd78c1734aaf4da.bak-20261219T2033Z-stale-npc-h/`;
  generation 1405 recompiled all 96 `npc.h`-dependent TUs after a header
  refresh and startup was clean.
- `20261219_205912` (driver hash mismatch from CRLF write), `20261219_210146`
  (recovery superseded main goal), `20261219_210511` (first goal request
  rejected before adoption), `20261219_211130` (actor fell a level after
  recovery waypoint), `20261219_211532` / `211801` / `212306` (native TDM
  chase/down-dash took the actor away after the script goal cleared). Fixed by
  keeping the authored goal committed after the one-shot reached outcome
  (generation 1407) and by choosing the final spawn-lane goals.
