# MiMITA automated runtime verification improvements

## Summary

Extended the canonical root dev-loop scenario path to run Rocket League scenarios in isolated runs, stream only relevant journal events, and persist compact identity-pinned results beside the original `events.jsonl` evidence. Added deterministic initial-state support to the existing settling fuzz scenario and an opt-in wheel-less shared-solver scenario with edge and flat-face bodies.

## Decision record

### Problem and evidence

The repository started with 15 Rocket League scenarios. All 15 passed `--scenario-explain`, which checks shape only. A seed-7 fuzz attempt (run `20261206_172523`) could not enter active mode after 2,434 server ticks; it is a startup `BLOCKED` result. A later isolated ground-tilt run (run `20261206_173050`, pinned EXE build `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`, DLL generation 1065) reached profile, seat, and settle setup. Its `vehicle_input` command was queued but no host-read/completion event appeared. The terminal journal result is `INCONCLUSIVE`; it also records pitch-rate max 0.2001 rad/s against 0.15, but the requested control input did not execute, so this is not a valid gameplay verdict. The runner then crashed while formatting an optional generation event with null fields; the isolated run and raw journals remain preserved.

Historical settling evidence in `issue-a4958b2df5e5` reports a 32% wheels result and median `up_dot=-0.04`; those old raw journals have been pruned. The existing fuzz seed controlled random velocities and air input but did not serialize or reset the full pose, so it could not reproduce a specific edge/corner start.

The 6.6-second host sample at 2026-12-06 17:36:33 UTC measured 89.1% machine CPU on 12 logical CPUs while user-owned run `20261206_170635` stayed active. A later one-second sample reached 99.8%. The only DLL build request for this change was auto-approved as `auto:peers_idle` despite resource pressure and was released before any build. No source generation was compiled or runtime-verified.

### Options considered

1. Run scenarios through the primary session. Rejected because it is user-owned and scenario relaunch could replace it.
2. Add a separate runner or journal. Rejected because the user explicitly required the root dev-loop and existing `events.jsonl`.
3. Extend the existing scenario runner and isolated test-run manager, pin each run to a published EXE and DLL generation, and record a compact sidecar result. Chosen because it preserves the primary run and raw journal while keeping ownership in the existing harness.

### Chosen option and falsifiable checks

The root dev-loop now supports `launch.run_scope=isolated`, JSON result sidecars for success/failure/block, exact byte-offset event references, streamed filtering and first-divergence references. Isolated startup failures retain the run/build/DLL identity. Deterministic fuzz inputs serialize position, orientation, linear velocity, angular velocity, and seed; `vehicle.drop.fuzz` records the resolved values. The new `rocket_rigidbody_settle_v1` scenario injects two server-only `PhysicalEntity` boxes through the existing shared integrator and records edge/flat support and settling.

Falsifiable checks: all 16 checked-in `rocket_*_v1.json` files pass `--scenario-explain`; Python syntax validation passes; a runtime rerun must persist all required result fields, capture command consumption, and preserve the primary PID/run ID. The controlled corner state is reproduced only when its exact recorded state and seed produce the same fixed-tick evidence on a pinned generation. The physics issue remains open until the original failing state passes after a fix. The wheel-less result remains unverified until built and run.

## Changed files

- `devscripts/dev-loop.py` — isolated scenario routing, streamed filtered cursors, sidecar results, and exact divergence references.
- `devscripts/dev_loop/parallel_test_runs.py` — deterministic scenario seed/state launch metadata and startup failure identity.
- `devscripts/dev-launch-modes.json` — mode 81 opt-in rigid-body probe.
- `devscripts/scenarios/rocket_*.json` — 15 existing scenarios now opt into isolated `vehicle-freeplay`; settling fuzz declares seed 7 and an exact initial state; added `rocket_rigidbody_settle_v1.json`.
- `src/vehicles/vehicle-system.cpp` — controlled fuzz pose injection and full state evidence in `vehicle.drop.fuzz`.
- `src/physics/physical-entity.cpp` — opt-in server-only edge/flat wheel-less settling probe through the existing entity solver.
- `docs/architecture/naming/canonical-names.md` — canonical `physics.rigidbody.settle` event.
- `docs/specs/dev-loop/dev-loop.md` and `docs/specs/vehicles/rocket-league-physics-and-glb.md` — result, execution, event, and regression contracts with Decision log entries.

## Validation and limits

- `python -m py_compile devscripts/dev-loop.py devscripts/dev_loop/parallel_test_runs.py` passed after the final cursor refinements.
- All 16 scenarios passed `python devscripts/dev-loop.py --scenario-explain --scenario-file ...` (scenario shape only).
- `python devscripts/events-query.py 20261206_173050 --event vehicle.attitude --event vehicle.state --event vehicle.physics.tick --event terminal.command.* --json --top 12` summarized 16,302 events / 79,992,414 bytes in 43.13 seconds with zero malformed lines. `python devscripts/rl-events.py ... --counts` summarized 13,044 physics ticks, 2,173 attitude samples, and 1,085 state samples. The compact query report is `logs/2026-12-06/20261206_173050/scenario-results/events-query.json`.
- The initial live command-input report is `INCONCLUSIVE`, not a gameplay failure or pass. A later full sidecar audit executed all 17 current Rocket League scenarios against EXE build `2026-12-06T14:16:35.666221Z` / SHA-256 `904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4` and DLL generation 1067; it found 5 `FAIL`, 12 `INCONCLUSIVE`, and 0 `PASS`.
- The settling hooks were present in and executed from DLL generation 1067; both wheel-less runs and the deterministic vehicle run failed their intended behavior. No physics fix is verified. A later game-DLL build attempt generation 1070 failed compilation; generation 1071 is now building. Do not treat either build status as gameplay proof.


## Follow-up evidence (2026-12-06 18:05 UTC)

- Scenario run `20261206_173050` queued `vehicle_input local 1 0 0 1 0` to `.dev/agent-command-20261206_173050-client-01.jsonl` at 17:31:08.190Z. The manifest records the exact `--agent-command-file` path. Across its client, server, and dev-loop journals, only `dev-loop.command.request` appears for request `parallel-79fa334a4d924220` (event id `DEV_RUNTIME_887b42aa144d453bb9b7962c9af80297`); no host-read, host-dispatched, delivered, or terminal completion exists. The scenario remains `INCONCLUSIVE`. Evidence was appended to existing queue issue `issue-f8446e81cf00`; this run does not determine which command consumer missed the row.
- A direct 3.09-second host sample at 18:05:11.739–18:05:14.826Z measured 12 logical CPUs, 100% host CPU, 1,945.6 MB available RAM, and user-owned MiMITA server PID 24780 at 170.8% of one core (14.23% whole-machine capacity). A journal observation 39 seconds later reported actual mode `payload` on `mimita-pipes`, 24 NPCs, 0 players, 51–52 active projectiles, and tick-cost samples up to 50.9426 ms. This is adjacent, not time-aligned causal evidence; the frame/tick rate during the CPU sample is unknown. The sample and limits were appended to `issue-ca5eb16d9e21`.
- Because the host remained saturated, no additional runtime or build was started. The C++ scenario hooks remain uncompiled and gameplay behavior remains unverified.
- Current inventory has 17 `rocket_*_v1.json` scenarios. Runtime sidecars classify 5 as `FAIL` (`rocket_ball_hit_v1`, `rocket_goal_curve_v1`, both rigid-body settling cases, and `rocket_settle_fuzz_v1`) and 12 as `INCONCLUSIVE`; all 12 inconclusive scenarios ended at an isolated command-delivery timeout. No scenario passed. The three settling probes ran; the vehicle case used seed 7 and a fully recorded pose/velocity state. The two wheel-less results show the flat control supported while the edge body failed to reach face support/sleep. These are behavior failures on generation 1067, not a verified fix.
- A shared DLL attempt `game-dll-20261206T180410055904Z-492d1a` (request `build-request-b3b169ac52d3`, agent `client-perf`) failed source coherence after `src/engine/whole-game-entry.cpp` changed during the build: expected SHA prefix `17dedf8b6749`, live prefix `5b4dae4c9325`; measured attempt duration 488.493 s. The RL command-reader request `build-request-79bd03282bbb` was still `proposed` at the latest coordinator check, so no scenario result is pinned to that change. Root dev-loop status also showed another active RL arena pair (`20261206_181335_01`, mode `vehicle_freeplay`, map `rl_arena`, server PID 16740/client PID 10596); I left it untouched.
- Static result-contract review: the runner source assembles required identity/state/verdict/reference/divergence fields and has separate pre-run and isolated-startup `BLOCKED` results. The existing focused contract test exercises numeric assertions and scenario validation, but not sidecar serialization, byte references, or first-divergence output. This gap is appended to the existing runtime-proof issue `issue-dad84e4e7c50`; no new runner or runtime-pass claim was added.
- Re-ran the existing proof tools on preserved run `20261206_173050` without launching a runtime: `event-proof-scan.json` reports 34 `PERFORMANCE_SPIKE`, 1 `spawn.authored-unvalidated`, and 2 `vehicle.config.validation` events; `invariant-watch.json` reports generation 1065 and four critical failures. The invariant registry is `config/invariants/network-lifecycle.json` and has no mode/scenario filter, so missing `network.mode.active`, empty room code, no attack attempt, and one activated life are not valid Vehicle Freeplay settling verdicts. Keep this generic report separate from the scenario sidecar, which remains `INCONCLUSIVE` because the queued `vehicle_input` request has no host-read/delivery/terminal event. Reports: `logs/2026-12-06/20261206_173050/scenario-results/event-proof-scan.json` and `logs/2026-12-06/20261206_173050/scenario-results/invariant-watch.json`. No new runtime or build was started; dev-loop still reports a build lifecycle active and DLL codegen failure.
- Current scenario-result defect: `physics.rigidbody.settle` emits `started`, `sample`, and `complete` with one event name, but both settling scenarios omitted an assertion `where` filter. The original sidecars therefore selected the `started` record as the first divergence (`observed=null`) even though the tick-1200 `complete` record says `verdict=FAIL`. Updated the assertion selection to `stage=complete` and changed `event_field_equals` failure reporting to retain the observed value. The rerun must show the tick-1200 result as the first divergence and preserve a nonzero exit.
- The user decision in context `ctx-cf662e722261` is recorded in the dev-loop specification: scenario execution stays explicit/opt-in until suite cost is measured as efficient enough for automatic full-suite execution, and every non-`PASS` result (including `INCONCLUSIVE`) returns nonzero. The current runner already has that return-code rule; the result assertion correction makes its failure evidence accurate.

## Follow-up decision and evidence (2026-12-06 18:54 UTC)

### Problem and evidence

The 17 sidecars share EXE build `2026-12-06T14:16:35.666221Z` and DLL generation 1067: five valid behavior failures and twelve command-delivery inconclusives. `rocket_settle_fuzz_v1` run `20261206_175919` records seed 7, position `[0,0,3]`, orientation `[0,0.38268343,0,0.92387953]`, zero initial linear/angular velocity, 19 unsupported timeouts, and side/tilted rests. Wheel-less runs `20261206_174951` and `20261206_180156` both reach `physics.rigidbody.settle` stage `complete` at tick 1200: the flat control is face-supported, but the edge case is not, and neither pair sleeps. The old assertion first matched stage `started`, so its first-divergence reference was wrong and its observed value was null. Exact completed events are server `PHYSICS_3883` at bytes 14259445–14261142 and `PHYSICS_3886` at bytes 14309786–14311476. `rocket_goal_curve_v1` run `20261206_175534` has two `vehicle.out_of_world` events; `rocket_ball_hit_v1` run `20261206_175235` completes its command steps and spawns a ball but records no contact or extra impulse.

### Options considered

1. Treat the startup `physics.rigidbody.settle` event as the verdict. Rejected because it has no completed metrics and produced a false first-divergence reference.
2. Weaken the settling check to event presence. Rejected because that would hide the observed edge-body failure.
3. Filter assertions to the completed stage and preserve the selected observed field value. Chosen because it keeps the live event contract and makes the result identify the actual terminal failure.

### Chosen option and falsifiable check

The two rigid-body scenarios now filter all `physics.rigidbody.settle` field assertions with `where: {"stage":"complete"}`. A failed `event_field_equals` assertion now records the first selected value, even when it differs from the expected value. Rerun both cases through the root dev-loop: each must remain nonzero/`FAIL`, with `first_detected_divergence` referencing the tick-1200 completed event and the first failed selected field reporting `observed.value=false` for `both_sleeping`; the result also retains `verdict=FAIL`. The seed-7 vehicle scenario remains a permanent reproduction; its original failure is not marked fixed. Related spec decision: `docs/specs/vehicles/rocket-league-physics-and-glb.md` §16 and `docs/specs/dev-loop/dev-loop.md` Decision log; issues `issue-a4958b2df5e5` and `issue-dad84e4e7c50`.
