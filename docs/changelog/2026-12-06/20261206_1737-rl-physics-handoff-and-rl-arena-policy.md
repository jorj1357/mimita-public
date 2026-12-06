# RL physics handoff and canonical `rl_arena` test policy

## Task and session

- Agent: `rl-physics-handoff`
- Session: `session-7fb8afeb0bc4`
- Date/time: 2026-12-06T17:37Z
- Branch: `codex/creative-studio`
- Base commit: `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Final commit: not committed by this activation
- Issue: `issue-9a83c12db29a`

## Request and changes

The creator asked for the full evidence-driven Rocket League physics plan to be written as a handoff, and explicitly required `rl_arena` instead of `arena1`/`arena2` for RL proof. The same request asked where the canonical map rule should live so future agents do not drift back to `arena2`.

- Added `docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md` with the audit, first-divergence plan, test-gap list, box/vehicle/wheel/wall/powerslide/ball/camera phases, result contract, build protocol, and known limits.
- Added the normative canonical-map rule to `docs/specs/vehicles/rl-freeplay-1to1.md`.
- Added the same rule to the first-read recovery plan and the route-level warning to `docs/ROUTER.md`.
- Changed the RL freeplay profile map to `rl_arena` in `devscripts/dev-profiles/vehicle-freeplay.json`.
- Changed launch mode 65 (settling fuzz) to `rl_arena` in `devscripts/dev-launch-modes.json`.
- Changed the four RL scenarios that explicitly used `arena2` to `rl_arena`: `rocket_settle_fuzz_v1`, `rocket_wall_ceiling_v1`, `rocket_goal_curve_v1`, `rocket_boost_smooth_v1`.
- Added a `rocket_*` scenario guard to `dev-loop.py`: reject a non-`rl_arena` requested map and force `desired_map=rl_arena` before isolated-run startup.

Other concurrent edits existed in `dev-loop.py`, the scenario files, `dev_loop/parallel_test_runs.py`, `src/vehicles/vehicle-system.cpp`, and several issue/spec files. This session did not author those changes and did not revert them.

## Decision record

- **Problem/evidence:** The audit found `vehicle-freeplay.json` and launch mode 65 using `arena2`, the settling fuzz scenario inheriting `arena2`, and three other RL scenarios explicitly launching `arena2`. The live run also wrote 3.2 GB of journals in 2056 s, with `vehicle.physics.tick` at 543k events / 2.5 GB / 77.3%. All 15 Rocket scenarios parsed, but none ran on `rl_arena` in the observed run and the result schema did not pin map/generation/seed.
- **Options considered:**
  1. Only document the map rule in the handoff; rejected because a future scenario edit could silently reintroduce `arena2`.
  2. Change the scenarios only; rejected because the RL freeplay profile and launch mode would still default to `arena2` for any scenario without an explicit map.
  3. Put a normative rule in the RL spec, a route warning in `docs/ROUTER.md`, change the profile/mode/scenarios, and enforce `rocket_*` maps in the scenario runner; chosen because it keeps one author-facing rule and one machine gate.
- **Chosen option:** `rl_arena` is the canonical RL proof map; `arena1`/`arena2` remain only for explicitly non-RL generic vehicle-arena probes. The runner rejects a `rocket_*` scenario whose requested map is not `rl_arena`.
- **Why this option:** It directly matches the creator's requirement and prevents a stale `arena2` scenario from producing a false RL proof. It does not change physics behavior or claim a fix.
- **Falsifiable check:** `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_settle_fuzz_v1.json --scenario-explain` reports `launch map=rl_arena`; a `rocket_*` scenario with `launch.map=arena2` exits 2 with the guard message; no `rocket_*.json` contains an `arena1`/`arena2` map; every accepted RL result records the actual `run.json` map as `rl_arena`.

## Decision record — R-RL-SCENARIO-01 RL scenario contract and command path

- **Problem/evidence:** The ambiguous `event_field_at_most`/`at_least` modes
  allowed a single good sample to hide a failing sample; `vehicle.rest.tilted`
  is not emitted; and the 2026-12-06 baseline showed 11 of 15 command-driven
  scenarios `INCONCLUSIVE` because the isolated client never consumed its
  `--agent-command-file`.
- **Options considered:**
  1. Reinterpret all legacy assertions globally as all-samples; rejected
     because other scenarios intentionally use any-sample assertions and would
     regress.
  2. Change only the scenarios; rejected because a future `rocket_*` scenario
     could reintroduce the ambiguity.
  3. Add explicit modes, reject legacy modes for `rocket_*`, validate emitted
     event names/maps, extend the result contract, and add a game-tick command
     reader; chosen.
- **Chosen option:** explicit any/all/last/between modes, a `rocket_*` validation
  gate, and a game-owned-frame command-file reader. The host command path stays
  intact for host-owned frames. Rule: `R-RL-SCENARIO-01` in
  `docs/specs/vehicles/rl-freeplay-1to1.md`.
- **Why:** It makes every RL assertion unambiguous, catches nonexistent events
  before a run, and unblocks the real isolated test path without changing
  physics behavior.
- **Falsifiable check:** a scenario with `event_field_at_most` is rejected; a
  scenario naming `vehicle.rest.tilted` is rejected; all 16 `rocket_*` scenarios
  explain; a 47° box with roll spin still fails the face-support verdict; after
  the command build, `rocket_ball_hit_v1` emits `dev-loop.command.delivered` and
  `arena.ball.contact`.

## Validation

- JSON parse: `devscripts/dev-profiles/vehicle-freeplay.json`, `devscripts/dev-launch-modes.json`, and all 15 `devscripts/scenarios/rocket_*.json` parsed successfully.
- Python syntax: `python -m py_compile devscripts/dev-loop.py` and `devscripts/dev_loop/parallel_test_runs.py` passed.
- Scenario explain: all 16 `rocket_*` scenarios exited 0. `rocket_settle_fuzz_v1` reports `launch map=rl_arena mode=65`; `rocket_boost_smooth_v1`, `rocket_goal_curve_v1`, and `rocket_wall_ceiling_v1` report `launch map=rl_arena`.
- Contract tests: `python -m unittest devscripts.quality.test_dev_loop_scenario_contract -v` → 9/9 pass.
- Baseline: 16 scenarios on generation 1067, `rl_arena`; results recorded under `logs/2026-12-06/20261206_1749*` through `20261206_180156`. Box first divergence is in `20261206_180156`.
- Map scan: no `rocket_*.json` contains an `arena1`/`arena2` map.
- No physics behavior change was made. The command-path game DLL build is not yet published; `build-request-79bd03282bbb` is awaiting peer approval.
- `changelog.py --validate` recorded after creation.

## Follow-up 2026-12-06 18:05Z — RL scenario contract and box first divergence

- Added explicit `event_field_any_*`, `event_field_all_*`,
  `event_field_last_*`, and `event_field_*_between` assertion modes in
  `devscripts/dev-loop.py`; `rocket_*` scenarios reject the legacy ambiguous
  `event_field_at_least`/`event_field_at_most` aliases.
- Added `rocket_*` scenario validation for emitted event names, non-`rl_arena`
  maps, unknown assertion types, and missing assertions. The compact result now
  includes `build_id`, `game_generation`, `source_revision`, `result`,
  `expected`, `observed`, `first_divergence`, `evidence`, `reproduction`, and
  `map_requirement` aliases alongside the existing schema.
- Added `devscripts/quality/test_dev_loop_scenario_contract.py`; 9/9 tests pass.
- Migrated all `rocket_*` numeric assertions to explicit modes and replaced the
  nonexistent `vehicle.rest.tilted` check with `vehicle.rest.edge`.
- Strengthened `rocket_settle_fuzz_v1` (`last_*` counts, zero partial rests,
  zero timeout kicks) and added `rocket_landing_tilted_v1` edge-landing/tilt
  evidence.
- Pinned a 16-scenario baseline on `rl_arena`, generation 1067:
  `rocket_settle_fuzz_v1` FAIL (33 kicks, 14 reports, side/tilted rests,
  19 timeouts); `rocket_rigidbody_settle_v1` FAIL; `rocket_ball_hit_v1` FAIL;
  `rocket_goal_curve_v1` FAIL on two `vehicle.out_of_world`; 11 command-driven
  scenarios INCONCLUSIVE because isolated command delivery timed out.
- Added `rocket_rigidbody_settle_perturbed_v1.json` (47.3° edge +0.2 rad/s roll)
  and ran it: it falls back to a ~44.6° edge at tick 60 and remains there at
  tick 1200; the flat control is face-supported but never sleeps. This is the
  first box-harness divergence. Run `20261206_180156`, result
  `logs/2026-12-06/20261206_180156/scenario-results/rocket_rigidbody_settle_perturbed_v1-scenario-rocket_rigidbody_settle_perturbed_v1-80c587d7.json`.
- Diagnosed the command-scenario blocker: the current client is game-frame
  owned, while the resident host command-file loop is not reached. Added a
  bounded game-tick command reader in `src/engine/whole-game-entry.cpp` using
  `MIMITA_GAME_AGENT_COMMAND_FILE` and changed
  `devscripts/dev_loop/parallel_test_runs.py` to set that env for isolated
  clients. Build request `build-request-79bd03282bbb` is proposed/asking for
  peer approval; no command scenario is claimed as passing until it publishes
  and the delivery event is observed.
- Validation: `python -m unittest
  devscripts.quality.test_dev_loop_scenario_contract -v` → 9/9; all 16
  `rocket_*` scenarios parse with `--scenario-explain`; `py_compile` for
  `dev-loop.py` and `parallel_test_runs.py` passes; no physics behavior was
  changed.

## Limits and next step

This is a test-policy, evidence, and test-harness change, not a physics fix. The
next agent still must:

1. resolve whether `vehicle.physics.tick` trace is intentionally left on (the existing 2026-12-06 decision log says it is) before reducing journal volume;
2. fix the scenario assertion and result-contract gaps;
3. run the baseline suite on `rl_arena` in an isolated pinned run;
4. start with the generic box settling harness, then the no-recovery vehicle settling matrix.

Do not claim that retargeting to `rl_arena` makes the existing scenarios pass. They must be re-baselined and revalidated.
