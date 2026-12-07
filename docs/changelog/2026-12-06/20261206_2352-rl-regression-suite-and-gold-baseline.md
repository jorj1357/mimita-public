// 2026-12-06 23:52 UTC
/* purpose
* turn the existing rocket_* scenarios into one runnable, recordable, comparable regression suite
* record the first single-generation candidate baseline and its honest verdicts
* keep objective scenario evidence separate from human feel acceptance
* this file DOES NOT claim the Rocket League behaviour is accepted or finished
*/

# Rocket League regression suite and generation-1092 candidate baseline

# Task

- Task ID: work-39e00fa0eb44
- Session ID: session-42cd3c289afb
- Owner: jason-mode-spec
- Focus: Review today's Rocket League gains, add regression protection, and record a baseline for issue-52c98d955e08 (context ctx-7156ae6260ee).
- Status: Complete for the suite and baseline; nine FAIL causes and human acceptance remain open.
- Evidence time: 2026-12-06T23:50Z

## Direct evidence

- 17 authored `rocket_*` scenarios already existed, but no single command ran them together and only a few had verdicts on recent generations. Today's earlier runs were fragmented across generations 1067-1092.
- Command delivery was proven at generation 1071 (`dev-loop.command.delivered`), which is what makes the 11 command-driven scenarios meaningful; before that they were INCONCLUSIVE by contract.
- Full-suite run on generation 1092, build `2026-12-06T19:03:00.569282Z:932e6f5d...`, map `rl_arena`, isolated runs `20261206_234536` through `20261206_234945`: 8 PASS, 9 FAIL, 0 INCONCLUSIVE.
  - PASS: input_rotation, dodge_cancel, landing_flat, no_underground, ball_hit, ballcam, goal_curve.
  - FAIL: airroll_dir, jump_airroll, dodge_360, boost_smooth, ground_tilt, landing_tilted, wall_ceiling, settle_fuzz.
- Same-build nondeterminism is recorded: `rocket_settle_fuzz_v1` FAILed in run `20261206_232117` and PASSed in `20261206_232346` on the identical build, seed 7, and identical configured initial state. The baseline therefore stores UNSTABLE, not PASS, for scenarios whose history on one build contains both verdicts (goal_curve, rigidbody_settle, rigidbody_settle_perturbed, settle_fuzz).
- Air-roll first divergence triaged read-only: `yaw_meaningful` was emitted 514 times and was never true, while at `yaw_input` 0.9 `yaw_rate_local` was 0.34 rad/s with `yaw_agrees=true` and `roll_rate_local` 2.53 rad/s at 62.7 deg tilt. Yaw is produced; residual roll dominates the classifier.
- The user's accepted run loaded generation 1091, not 1092. No human acceptance is claimed for this baseline.

## Decision record

- Problem: the user reports the best Rocket League feel so far and asks for regression protection, but there was no aggregate suite, no baseline artifact, and no comparison command. A PASS/FAIL flip on the same build made a naive baseline unsafe.
- Options considered:
  1. Author new scenarios first. Rejected: 17 existing scenarios already cover the behaviors and the real gap is execution, triage, and determinism.
  2. Extend `dev-loop.py` with a suite mode. Rejected: `dev-loop.py` is the shared orchestration entry and is currently modified by another agent; a standalone read-only driver avoids a shared-file conflict and reuses the proven `--scenario-file` path.
  3. Record every latest verdict as-is. Rejected: it would store PASS for a scenario that also FAILed on the same build and would turn a flaky probe into a false gate.
  4. Add a suite manifest, a standalone runner/comparator that marks same-build PASS+FAIL as UNSTABLE, and a focused test, then run it once on one generation (chosen).
- Chosen option: `devscripts/scenarios/suites/rl_gold_baseline_v1.json`, `devscripts/rl-regression.py`, `devscripts/quality/test_rl_regression_suite.py`, and `devscripts/scenarios/baselines/rl_gold_baseline_v1.json`. `--compare` returns nonzero only when a baseline PASS becomes FAIL or INCONCLUSIVE (or is missing), so known FAILs do not block while proven behavior is protected.
- Falsifiable check: re-run `python devscripts/rl-regression.py --compare devscripts/scenarios/baselines/rl_gold_baseline_v1.json` after a change. A regression must appear as REGRESSION with a nonzero exit; an unchanged build must report no REGRESSION. The 15 focused tests must fail if classification, latest-result selection, or UNSTABLE detection is inverted.

## Scope

- Added three files and one baseline under `devscripts/`. No game source, config, build, or shared runtime was changed. The suite run used isolated test runs only; the user's server PID 13052 was not touched.
- Not done: triaging the nine FAILs, stabilizing the fuzz scenario, pinning the generation-1091 accepted route, or naming the remaining feel gaps.
